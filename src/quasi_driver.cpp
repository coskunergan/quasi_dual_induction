/*
    Quasi Driver Project Cpp file

    Created on: Jan 11, 2023

    Author: Coskun ERGAN
*/

#include "quasi_driver.hpp"

/*************************************/
/*************************************/
/*************************************/

quasi_driver::quasi_driver()
{
    flags.value = 0;
    pulse_dedect_with = 400;
    ch_disable_count = POWER_ON_DISABLE_PERIOD;
    zero_cross_timer = 0;
    m_igbt_temp = 0;
    m_sensor_check_flag = false;
    ntc_check_timer = NTC_CHECK_PERIOD / 10;
    system_lock = false;
    rms_igbt_temp = 3900;
    rms_plate_temp = 200;
    rms_frequency = 50;
    rms_sum_frequency = 50 * 50 * FREQ_RMS_SAMPLE_NUM;
    fan_speed = 0;
    stop();
}

/*************************************/
uint16_t quasi_driver::convert_low_voltage_to_power(uint16_t &v)
{
    if(v >= 225)
    {
        return 3000;
    }
    else if(v <= 185)
    {
        return 1200;
    }
    return ((v - 186) * 37) + 1200;
}

/*************************************/
uint16_t quasi_driver::convert_igbt_temp_to_power(uint16_t &t)
{
    uint32_t temp = 0;
    info.bits.igbt_high_temp = false;
    if(t > 2360) //~100°C
    {
        temp = t - 2360;
        temp *= temp;
        temp /= 800;
        //---- fan speed calc.---
        info.value &= 0xFFF0;
        if(fan_speed == 0)
        {
            if((3720 > t) || (set_power > 1))
            {
                fan_speed = 800;
            }
        }
        else if(3700 > t) // 3740 dan aşağıda fan çalışır!
        {
            //----- INT pwm fan pin -----
            uint32_t calc = ((uint32_t)(3700 - t) << 6) + 800;
            fan_speed = (calc > 30000) ? 30000 : calc;
            //---------------------------
            uint8_t fan = (3740 - t) >> 4; // /16
            if(fan > 15)
            {
                fan = 15;
            }
            info.value |= fan;
        }
        else if((3800 > t) || (set_power > 1))
        {
            fan_speed = 800;
        }
        else
        {
            fan_speed =  0;
        }
        //-----------------------
        temp += 1200;
    }
    else if(t > 99)
    {
        fan_speed = 30000;
        info.bits.igbt_high_temp = true;
        ch_disable_count = IGBT_TEMP_DISABLE_PERIOD;
    }
    if(t > 4050 || t < 100)
    {
        info.bits.igbt_ntc_error = true;
        ch_disable_count = TEMP_SENSOR_CHECK_PERIOD;
    }
    return temp;
}

/*************************************/

uint16_t quasi_driver::convert_plate_temp_to_power(uint16_t &t)
{
    uint32_t temp = 0;
    info.bits.plate_high_temp = false;
    if(t < 3750)
    {
        temp = 3750 - t;
        temp *= temp;
        temp /= 16;
        temp += 100;
        if(temp > 3700)
        {
            temp = 3700;
        }
        info.bits.plate_hot_warn = (t > 400) ? true : false; //~60°C
    }
    else
    {
        ch_disable_count = PLATE_TEMP_DISABLE_PERIOD;
    }

    if(t > 3950 || t < 50)
    {
        info.bits.plate_ntc_error = true;
        ch_disable_count = TEMP_SENSOR_CHECK_PERIOD;
    }
    else if(t > 3850)
    {
        info.bits.plate_high_temp = true;
    }
    return temp;
}

/*************************************/

void quasi_driver::check_ntc_healt()
{
    if(m_sensor_check_flag == false)
    {
        if(ntc_check_timer == 0)
        {
            ntc_check_timer = NTC_CHECK_PERIOD / 10;
            if(m_igbt_temp == 0)
            {
                if(rms_igbt_temp > 3800 && rms_plate_temp < 300) // must be cold!
                {
                    m_igbt_temp = rms_igbt_temp;
                    m_plate_temp = rms_plate_temp;
                    ntc_check_timer = NTC_CHECK_PERIOD;
                }
            }
            else
            {
                if(m_energy_consuption_ntc_check > (1200UL * NTC_CHECK_PERIOD)) //1200W/45sn
                {
                    if((rms_igbt_temp > m_igbt_temp - 5) && (rms_igbt_temp < m_igbt_temp + 5))
                    {
                        info.bits.igbt_ntc_error = true;
                        system_lock = true;
                    }
                    else
                    {
                        if((rms_plate_temp < m_plate_temp + 5) && (rms_plate_temp > m_plate_temp - 5))
                        {
                            info.bits.plate_ntc_error = true;
                            system_lock = true;
                        }
                        else
                        {
                            m_sensor_check_flag = true;
                        }
                    }
                }
                else
                {
                    m_igbt_temp = 0;// test again
                }
            }
            m_energy_consuption_ntc_check = 0;
        }
        else
        {
            ntc_check_timer--;
        }
    }
}

/*************************************/

void quasi_driver::tick_ms()
{
    //------------------------------------
    if(++second_timer > 1000)
    {
        second_timer = 0;
        rms_frequency = (rms_frequency == 0) ? 1 : rms_frequency;
        rms_frequency = (rms_frequency + ((rms_sum_frequency / FREQ_RMS_SAMPLE_NUM) / rms_frequency)) / 2;
    }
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
        available_power = set_power;
        uint16_t temp_power = convert_low_voltage_to_power(voltage);
        available_power = (temp_power < available_power) ? temp_power : available_power;
        uint16_t temp_igbt = convert_igbt_temp_to_power(rms_igbt_temp);
        available_power = (temp_igbt < available_power) ? temp_igbt : available_power;
        uint16_t temp_plate = convert_plate_temp_to_power(rms_plate_temp);
        available_power = (temp_plate < available_power) ? temp_plate : available_power;
        if(available_power < 100)
        {
            available_power = 0;
        }
        //------------------------
        check_ntc_healt();
        //------------------------
        if(flags.bits.burn_state == true)
        {
            //-------------------------------
            if(available_power < 1200)
            {
                ++power_seperate_timer;
                if(m_energy_consuption_seperate >= (POWER_SEPERATE_PERIOD * available_power))
                {
                    if(POWER_SEPERATE_PERIOD > power_seperate_timer)
                    {
                        dedect_period = POWER_SEPERATE_PERIOD - power_seperate_timer;
                        ch_disable_count += 50; // STOP!
                    }
                    else if((m_energy_consuption_seperate / power_seperate_timer) > available_power)
                    {
                        dedect_period = 1;
                        ch_disable_count += 50; // STOP!
                    }
                }
                available_power = 1200;
            }
            //-------------------------------
            if((voltage < MIN_OPERATING_VOLTAGE) ||
                    (voltage > MAX_OPERATING_VOLTAGE) ||
                    (rms_frequency < MIN_OPERATING_FREQUENCY) ||
                    (rms_frequency > MAX_OPERATING_FREQUENCY))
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
                if(set_duty > output_power)
                {
                    reduce_power += (set_duty - output_power) / 50;
                }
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
            set_duty = (uint16_t)pi_pwm.update(available_power, output_power);
            if((available_power == 0) || ((set_duty > output_power) && ((set_duty - output_power) > DUTY_AND_POWER_RANGE_LIMIT)))
            {
                ch_disable_count += STOP_DISABLE_PERIOD;
            }
            if(power_consuption_timer)
            {
                if(--power_consuption_timer == 0)
                {
                    power_consuption_timer = 10;// 200ms (50Hz)
                    if(m_energy_consuption_sec < (300 * 10)) // kümülatif güç 200ms sonra hala 300W dan düşük ise kapat!
                    {
                        ch_disable_count += STOP_DISABLE_PERIOD;
                    }
                    m_energy_consuption_sec = 0;
                }
            }
            m_energy_consuption_sec += output_power;
            m_energy_consuption_ntc_check += output_power;
            m_energy_consuption_seperate += output_power;
        }
        else if(set_power)
        {
            if(dedect_period == 0)
            {
                dedect_period = PULSE_DEDECT_FAST_PERIOD;
                flags.bits.pan_state = false;
                if(pulse_count > 1 && pulse_count < 8)
                {
                    if(captured_period > PWM_PERIOD_MAX)
                    {
                        pulse_count = 0;
                        captured_period = PWM_PERIOD_MAX;
                    }
                    else if(captured_period < PWM_PERIOD_MIN)
                    {
                        pulse_count = 0;
                        captured_period = PWM_PERIOD_MIN;
                    }
                    else
                    {
                        dedect_period = PULSE_DEDECT_LONG_PERIOD;
                        flags.bits.pan_state = true;
                    }
                }
                if(pulse_count < 2 || pulse_count > 17)
                {
                    info.value &= 0xF0FF;
                }
                else
                {
                    pulse_count = 17 - pulse_count;
                    info.bits.pan_fb_b0 = pulse_count & 1;
                    info.bits.pan_fb_b1 = (pulse_count >> 1) & 1;
                    info.bits.pan_fb_b2 = (pulse_count >> 2) & 1;
                    info.bits.pan_fb_b3 = (pulse_count >> 3) & 1;
                }
            }
            else if(dedect_period == 1)
            {
                if((voltage < MIN_OPERATING_VOLTAGE) || (rms_frequency < (MIN_OPERATING_FREQUENCY + 1)))
                {
                    info.bits.low_volt_frk_error = true;
                }
                else if((voltage > MAX_OPERATING_VOLTAGE) || (rms_frequency > (MAX_OPERATING_FREQUENCY - 1)))
                {
                    info.bits.high_volt_frk_error = true;
                }
                else
                {
                    if((voltage > (MIN_OPERATING_VOLTAGE + GAP_OPERATING_VOLTAGE)) &&
                            (voltage < (MAX_OPERATING_VOLTAGE - GAP_OPERATING_VOLTAGE)))
                    {
                        info.bits.low_volt_frk_error = false;
                        info.bits.high_volt_frk_error = false;
                        dedect_state = START;
                    }
                }
            }
            --dedect_period;
        }
        else
        {
            dedect_period = PULSE_DEDECT_LONG_PERIOD;
            flags.bits.pan_state = false;
            info.value &= 0xF0FF;
            if((voltage < MIN_OPERATING_VOLTAGE) || (rms_frequency < (MIN_OPERATING_FREQUENCY + 1)))
            {
                info.bits.low_volt_frk_error = true;
            }
            else if((voltage > MAX_OPERATING_VOLTAGE) || (rms_frequency > (MAX_OPERATING_FREQUENCY - 1)))
            {
                info.bits.high_volt_frk_error = true;
            }
            else
            {
                if(voltage > (MIN_OPERATING_VOLTAGE + GAP_OPERATING_VOLTAGE))
                {
                    info.bits.low_volt_frk_error = false;
                }
                if(voltage < (MAX_OPERATING_VOLTAGE - GAP_OPERATING_VOLTAGE))
                {
                    info.bits.high_volt_frk_error = false;
                }
            }
        }
        flags.bits.zero_cross = false;
    }
    //------------------------------------
    if(ch_disable_count || system_lock)
    {
        ch_disable_count--;
        if(flags.bits.burn_state == true)
        {
            stop();
        }
    }
    else
    {
        info.bits.surge_error = false;
        info.bits.plate_ntc_error = false;
        info.bits.igbt_ntc_error = false;
        if(available_power)
        {
            if(flags.bits.pan_state == true)
            {
                if(flags.bits.burn_state == false)
                {
                    flags.bits.burn_state = true;
                    duty = PWM_START_DUTY;
                    period = captured_period;
                    stable_count = PULSE_STABLE_COUNT;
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
    reduce_power = 0;
    power_consuption_timer = 0;
    m_energy_consuption_sec = 0;
    m_energy_consuption_seperate = 0;
    power_seperate_timer = 0;
    power_consuption_timer = 150; // ilk kontrol 3sn sonra başlar!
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
        rms_sum_frequency -= rms_sum_frequency / FREQ_RMS_SAMPLE_NUM;
        uint16_t frequency = 1000 / zero_cross_timer;
        rms_sum_frequency += frequency * frequency;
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
    info.bits.surge_error = true;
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
