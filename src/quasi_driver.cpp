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
    set_duty = 0;
    duty = 0;
    stable_count = 0;
    pulse_count = 0;
    period = PWM_PERIOD_MAX;
    dedect_state = IDLE;
    dedect_period = PULSE_DEDECT_PERIOD;
    flags.value = 0;
    pulse_dedect_with = 500;
}

/*************************************/

void quasi_driver::tick_ms()
{
    if(surge_burst_count)
    {
        surge_burst_count--;
        return;
    }
    if(set_duty > SET_PWM_MAX)
    {
        set_duty = SET_PWM_MAX;
    }
    if(duty > set_duty)
    {
        duty--;
        if(set_duty == 0)
        {
            //     if(Ch->duty < PWM_START_DUTY)
            //     {
            stop();
            //     }
            //     else
            //     {
            //         Ch->duty -= PWM_START_DUTY / 4;
            //     }
        }
    }
    else if(duty < set_duty)
    {
        if(flags.bits.burn_state == false)
        {
            if(flags.bits.pan_state == true)
            {
                flags.bits.burn_state = true;
                dedect_state = IDLE;
                duty = PWM_START_DUTY;
                period = captured_period;
                stable_count = PULSE_STABLE_COUNT;
            }
        }
        else
        {
            this->duty++;
        }
    }
    if(--dedect_period == 0)
    {
        dedect_period = PULSE_DEDECT_PERIOD;
        if(set_duty && flags.bits.burn_state == false)
        {
            dedect_state = START;
        }
    }
    if(dedect_period == (PULSE_DEDECT_PERIOD - 50))
    {
        if(pulse_count > 1 && pulse_count < 4)
        {
            if(captured_period > PWM_PERIOD_MAX)
            {
                captured_period = PWM_PERIOD_MAX;
            }
            else if(captured_period < PWM_PERIOD_MIN)
            {
                captured_period = PWM_PERIOD_MIN;
            }
            flags.bits.pan_state = true;
        }
        else
        {
            flags.bits.pan_state = false;
        }
    }
}

/*************************************/

void quasi_driver::stop()
{
    duty = 0;
    period = PWM_PERIOD_MAX;
    stable_count = 0;
    pulse_count = 0;
    flags.bits.burn_state = false;
}

/*************************************/

void quasi_driver::adc_done()
{

}

/*************************************/

void quasi_driver::zero_cross()
{

}

/*************************************/

void quasi_driver::surge_burst()
{
    duty  = 0;
    period = PWM_PERIOD_MAX;
    stable_count = 0;
    pulse_count = 0;
    flags.bits.burn_state = false;
    surge_burst_count = SURGE_LOCK_TIMEOUT;
}

/*************************************/

bool quasi_driver::tmr_overflow(volatile uint32_t *cnt)
{
    if(stable_count)
    {
        if(--stable_count == 0)
        {
            period = PWM_PERIOD_MAX;
            duty += DUTY_RAMP_VALUE;
            return true; // trigger on
        }
    }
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
}

/*************************************/
/*************************************/
/*************************************/





