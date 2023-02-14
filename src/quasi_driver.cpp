/*
    Quasi Driver Project Cpp file

    Created on: Jan 11, 2023

    Author: Coskun ERGAN
*/

#include "quasi_driver.h"

/*************************************/
/*************************************/
/*************************************/

quasi_driver::quasi_driver()
{
    flags.value = 0;
    pulse_dedect_with = 500;
    ch_disable_count = POWER_ON_DISABLE_PERIOD;
    zero_cross_timer = 0;
    power_seperate_timer = 0;
    stop();
}

/*************************************/

uint16_t quasi_driver::convert_igbt_temp_to_power(uint16_t &t)
{
    uint32_t temp;
    if(t > 2360) //~100°C
    {
        temp = t - 2360;
        temp *= temp;
        temp /= 1500;
        temp += 1000;
    }
    else
    {
        temp = 0;
    }
    return temp;
}

/*************************************/

uint16_t quasi_driver::convert_plate_temp_to_power(uint16_t &t)
{
    uint32_t temp;
    if(t < 300)
    {
        temp = 300 - t;
        temp *= temp;
        temp /= 4;
        temp += 1000;
    }
    else
    {
        temp = 0;
    }
    //return temp;
    return 3600; // test
}

/*************************************/

void quasi_driver::tick_ms()
{
    //------------------------------------
    zero_cross_timer++;
    if(flags.bits.zero_cross == true)// per. 20mSn
    {
        rms_period = (rms_period == 0) ? 1 : rms_period;
        rms_period = (rms_period + ((rms_sum_period / PERIOD_RMS_SAMPLE_NUM) / rms_period)) / 2;
        rms_current = (rms_current == 0) ? 1 : rms_current;
        rms_current = (rms_current + ((rms_sum_current / CURRENT_RMS_SAMPLE_NUM) / rms_current)) / 2;
        rms_voltage = (rms_voltage == 0) ? 1 : rms_voltage;
        rms_voltage = (rms_voltage + ((rms_sum_voltage / VOLTAGE_RMS_SAMPLE_NUM) / rms_voltage)) / 2;
        rms_igbt_temp = (rms_igbt_temp == 0) ? 1 : rms_igbt_temp;
        rms_igbt_temp = (rms_igbt_temp + ((rms_sum_igbt_temp / IGBT_TEMP_RMS_SAMPLE_NUM) / rms_igbt_temp)) / 2;
        rms_plate_temp = (rms_plate_temp == 0) ? 1 : rms_plate_temp;
        rms_plate_temp = (rms_plate_temp + ((rms_sum_plate_temp / PLATE_TEMP_RMS_SAMPLE_NUM) / rms_plate_temp)) / 2;
        output_power = CONVERT_POWER(rms_voltage, rms_current);
        voltage = CONVERT_VOLTAGE(rms_voltage);
        ++power_seperate_timer;
        if(set_power < 100)
        {
            available_power = set_power = 0;
        }
        else if(set_power < 1000)
        {
            if(power_seperate_timer > POWER_SEPERATE_PERIOD)
            {
                power_seperate_timer = 0;
                power_seperate_compare = (POWER_SEPERATE_PERIOD * 10) / (10000 / set_power);
                available_power = 1000;
            }
            if(power_seperate_timer == power_seperate_compare)
            {
                available_power = 0;
            }
        }
        else
        {
            available_power = set_power;
        }
        if(flags.bits.burn_state == true)
        {
            if((voltage < MIN_OPERATING_VOLTAGE) ||
                    (voltage > MAX_OPERATING_VOLTAGE) ||
                    (frequency < MIN_OPERATING_FREQUENCY) ||
                    (frequency > MAX_OPERATING_FREQUENCY))
            {
                ch_disable_count += OUT_OF_LIMIT_INPUT_VALUE_PERIOD;
            }
            if(flags.bits.ppg_max_flag == true)
            {
                flags.bits.ppg_max_flag = false;
                ch_disable_count += STOP_DISABLE_PERIOD;
            }
            if(flags.bits.ppg_limit_flag == true)
            {
                flags.bits.ppg_limit_flag = false;
                reduce_power += 10;
            }
            else if(reduce_power)
            {
                --reduce_power;
            }
            if(available_power > reduce_power)
            {
                available_power -= reduce_power;
            }
            else
            {
                available_power = 0;
            }
            uint16_t temp = convert_igbt_temp_to_power(rms_igbt_temp);
            if(temp == 0)
            {
                ch_disable_count += IGBT_TEMP_DISABLE_PERIOD;
            }
            else if(temp < available_power)
            {
                available_power = temp;
            }
            temp = convert_plate_temp_to_power(rms_plate_temp);
            if(temp == 0)
            {
                ch_disable_count += PLATE_TEMP_DISABLE_PERIOD;
            }
            else if(temp < available_power)
            {
                available_power = temp;
            }
            set_duty = (uint16_t)pi_pwm.update(available_power, output_power);
            if((available_power == 0) ||
                    ((set_duty > output_power) && ((set_duty - output_power) > DUTY_AND_POWER_RANGE_LIMIT)) ||
                    (power_seperate_timer > 190 && output_power < 300) // güç 3sn sonra hala 300W dan düşük ise
              )
            {
                ch_disable_count += STOP_DISABLE_PERIOD;
            }
        }
        else
        {
            if(available_power)
            {
                if(flags.bits.pan_state == false)
                {
                    if(dedect_period == 0)
                    {
                        dedect_period = PULSE_DEDECT_PERIOD;
                        if((voltage > (MIN_OPERATING_VOLTAGE + GAP_OPERATING_VOLTAGE)) &&
                                (voltage < (MAX_OPERATING_VOLTAGE - GAP_OPERATING_VOLTAGE)) &&
                                (frequency > (MIN_OPERATING_FREQUENCY + 1)) &&
                                (frequency < (MAX_OPERATING_FREQUENCY - 1)))
                        {
                            dedect_state = START;
                        }
                    }
                    else
                    {
                        --dedect_period;
                    }
                    if(dedect_period == (PULSE_DEDECT_PERIOD - 1))
                    {
                        if(pulse_count > 1 && pulse_count < 8)
                        {
                            if(captured_period > PWM_PERIOD_MAX)
                            {
                                captured_period = PWM_PERIOD_MAX;
                            }
                            else if(captured_period < PWM_PERIOD_MIN)
                            {
                                captured_period = PWM_PERIOD_MIN;
                            }
                            else
                            {
                                flags.bits.pan_state = true;
                            }
                        }
                    }
                }
            }
        }
        flags.bits.zero_cross = false;
    }
    //------------------------------------
    if(ch_disable_count)
    {
        ch_disable_count--;
        if(flags.bits.burn_state == true)
        {
            stop();
        }
    }
    else
    {
        if(flags.bits.pan_state == true)
        {
            if(flags.bits.burn_state == false)
            {
                flags.bits.burn_state = true;
                duty = PWM_START_DUTY;
                period = captured_period;
                stable_count = PULSE_STABLE_COUNT;
                power_seperate_timer = 0;
            }
            else
            {
                if(flags.bits.stable_state == true)
                {
                    //-------------- Duty Control Area ------------
                    if(duty > set_duty)
                    {
                        --duty;
                    }
                    else if(duty < set_duty)
                    {
                        ++duty;
                    }
                }
            }
        }
    }
}

/*************************************/

void quasi_driver::stop()
{
    duty = 0;
    set_duty = 0;
    period = PWM_PERIOD_MAX;
    stable_count = 0;
    pulse_count = 0;
    flags.value = 0;
    dedect_state = IDLE;
    dedect_period = 0;
    reduce_power = 0;
    pi_pwm.clear();
}

/*************************************/

void quasi_driver::adc_done()
{
    rms_sum_current -= rms_sum_current / CURRENT_RMS_SAMPLE_NUM;
    rms_sum_current += adc_current * adc_current;
    rms_sum_voltage -= rms_sum_voltage / VOLTAGE_RMS_SAMPLE_NUM;
    rms_sum_voltage += adc_voltage * adc_voltage;
    rms_sum_igbt_temp -= rms_sum_igbt_temp / IGBT_TEMP_RMS_SAMPLE_NUM;
    rms_sum_igbt_temp += adc_igbt_temp * adc_igbt_temp;
    rms_sum_plate_temp -= rms_sum_plate_temp / PLATE_TEMP_RMS_SAMPLE_NUM;
    rms_sum_plate_temp += adc_plate_temp * adc_plate_temp;
}

/*************************************/

void quasi_driver::zero_cross()
{
    if(zero_cross_timer > 12 && zero_cross_timer < 28)
    {
        frequency = 1000 / zero_cross_timer;
        zero_cross_timer = 0;
        flags.bits.zero_cross = true;
    }
    else if(zero_cross_timer > 50)
    {
        zero_cross_timer = 0;
    }
}

/*************************************/

void quasi_driver::surge_burst()
{
    duty = 0;
    ch_disable_count += SURGE_LOCK_TIMEOUT;
}

/*************************************/

void quasi_driver::int_ppg_limit()
{
    flags.bits.ppg_limit_flag = true;
}

/*************************************/

void quasi_driver::int_ppg_max()
{
    flags.bits.ppg_max_flag = true;
}

/*************************************/

bool quasi_driver::tmr_overflow(volatile uint32_t *cnt)
{
    if(flags.bits.stable_state == false)
    {
        if(stable_count)
        {
            if(--stable_count == 0)
            {
                period = PWM_PERIOD_MAX;
                duty += DUTY_RAMP_VALUE;
                flags.bits.stable_state = true;
                return true; // trigger on
            }
        }
        else
        {
            switch(dedect_state)
            {
                case IDLE:
                    break;
                case START:
                    dedect_state = TRIGGER;
                    duty = pulse_dedect_with;
                    *cnt = duty + 1;
                    period = PWM_PERIOD_MIN;
                    break;
                case TRIGGER:
                    dedect_state = IDLE;
                    period = PWM_OVERFLOW_LIMIT;
                    pulse_count = 0;
                    while(*cnt < duty);
                    duty = 0;
                    break;
                default:
                    break;
            }
        }
    }
    else
    {
        return true; // trigger on
    }
    return false; // trigger off
}

/*************************************/

void quasi_driver::tmr_capture(uint32_t x)
{
    pulse_count++;
    if(pulse_count == 1)
    {
        captured_period = x;
    }
    else if(pulse_count == 2)
    {
        captured_period = x - captured_period;
    }
    rms_sum_period -= rms_sum_period / PERIOD_RMS_SAMPLE_NUM;
    rms_sum_period += x * x;
}

/*************************************/
/*************************************/
/*************************************/
