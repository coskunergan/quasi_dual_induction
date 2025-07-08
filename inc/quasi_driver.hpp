/*
    Quasi Driver Project HEADER file

    Created on: Jan 11, 2023

    Author: Coskun ERGAN
*/

#ifndef __QUASI_DRIVER_H
#define __QUASI_DRIVER_H

#include "at32f421_board.h"
#include "pi_controller.h"

#define DRIVER_VERSION 125

#define PWM_PERIOD_MAX 6650 // ~18KHz
#define PWM_PERIOD_MIN 2800 // ~40KHz
#define PWM_OVERFLOW_LIMIT  0xFFFF
#define TIMER_GUARD_DELTA 600

#define PWM_START_DUTY      225
#define DUTY_RAMP_VALUE     20
#define PULSE_STABLE_COUNT  128

#define POWER_SEPERATE_PERIOD 400 //(Hz)8sn

#define MIN_OPERATING_VOLTAGE 185  // AC
#define MAX_OPERATING_VOLTAGE 260  // AC

#define GAP_OPERATING_VOLTAGE 5  // AC

#define MIN_OPERATING_FREQUENCY 45  // Hz
#define MAX_OPERATING_FREQUENCY 65  // Hz

#define SET_PWM_MAX 3000 //~2600W
#define SET_PWM_MIN (PWM_START_DUTY + DUTY_RAMP_VALUE)

#define PULSE_DEDECT_LONG_PERIOD 250 // x20mSn -> 5sn
#define PULSE_DEDECT_FAST_PERIOD 50 // x20mSn -> 1sn
#define SURGE_LOCK_TIMEOUT 10000 // 10sn
#define POWER_ON_DISABLE_PERIOD 1000 // 1sn
#define STOP_DISABLE_PERIOD  1000 // 1sn
#define IGBT_TEMP_DISABLE_PERIOD 10000 // 10sn
#define PLATE_TEMP_DISABLE_PERIOD 20000 // 20sn
#define OUT_OF_LIMIT_INPUT_VALUE_PERIOD 10000 // 10sn
#define TEMP_SENSOR_CHECK_PERIOD 3000 // 3sn
// #define SMOOT_DUTY_RAMP_LIMIT   1250 // ~1000W

#define DUTY_AND_POWER_RANGE_LIMIT  1600

#define PI_CALC_PERIOD 10 // 10mSn

#define NTC_CHECK_PERIOD  2250 // 45sn (50hz)

#define CURRENT_RMS_SAMPLE_NUM      256
#define VOLTAGE_RMS_SAMPLE_NUM      256
#define IGBT_TEMP_RMS_SAMPLE_NUM    256
#define PLATE_TEMP_RMS_SAMPLE_NUM   256
#define FREQ_RMS_SAMPLE_NUM         64
#define PERIOD_RMS_SAMPLE_NUM       512
#define CONVERT_POWER(u,i)    ((u * i) / 2190) //ok
#define CONVERT_VOLTAGE(u)    ((u * 10) / 134) //ok

typedef enum
{
    IDLE = 0,
    START,
    TRIGGER
} Dedect_t;

typedef union
{
    uint32_t value;
    struct
    {
        uint32_t pan_state      : 1;
        uint32_t stable_state   : 1;
        uint32_t burn_state     : 1;
        uint32_t zero_cross     : 1;
        uint32_t ppg_limit_flag : 1;
        uint32_t ppg_max_flag   : 1;
    } bits;
} System_Flags_t;

typedef union
{
    uint16_t value;
    struct
    {
        uint16_t fan_speed_b0       : 1;
        uint16_t fan_speed_b1       : 1;
        uint16_t fan_speed_b2       : 1;
        uint16_t fan_speed_b3       : 1;
        uint16_t plate_hot_warn     : 1;
        uint16_t plate_high_temp    : 1;
        uint16_t surge_error        : 1;
        uint16_t igbt_high_temp     : 1;
        uint16_t pan_fb_b0          : 1;
        uint16_t pan_fb_b1          : 1;
        uint16_t pan_fb_b2          : 1;
        uint16_t pan_fb_b3          : 1;
        uint16_t plate_ntc_error    : 1;
        uint16_t igbt_ntc_error     : 1;
        uint16_t low_volt_frk_error : 1;
        uint16_t high_volt_frk_error: 1;
    } bits;
} Info_Flags_t;

class quasi_driver
{
public:
    quasi_driver();
    void tick_ms();
    void adc_done();
    void zero_cross();
    void surge_burst();
    void int_ppg_limit();
    void int_ppg_max();
    bool tmr_overflow(volatile uint32_t *);
    void tmr_capture(uint32_t);
    volatile uint16_t duty;
    volatile uint16_t period;
    uint16_t adc_current;
    uint16_t adc_voltage;
    uint16_t adc_igbt_temp;
    uint16_t adc_plate_temp;
    uint16_t rms_current;
    uint16_t rms_voltage;
    uint16_t rms_igbt_temp;
    uint16_t rms_plate_temp;
    uint16_t rms_period;
    uint16_t rms_frequency;
    uint16_t set_duty;
    uint16_t set_power;
    uint16_t available_power;
    uint16_t output_power;
    uint16_t voltage;
    uint16_t pulse_dedect_with;
    uint16_t fan_speed;
    uint16_t captured_period;
    uint16_t pulse_count;
    Info_Flags_t info;
    System_Flags_t flags;
private:
    void stop();
    uint16_t convert_low_voltage_to_power(uint16_t &);
    uint16_t convert_igbt_temp_to_power(uint16_t &);
    uint16_t convert_plate_temp_to_power(uint16_t &);
    void check_ntc_healt();
    bool m_sensor_check_flag;
    bool system_lock;
    uint32_t m_energy_consuption_ntc_check;
    uint32_t m_energy_consuption_sec;
    uint32_t m_energy_consuption_seperate;
    uint16_t m_igbt_temp;
    uint16_t m_plate_temp;
    uint16_t reduce_power;
    uint16_t ch_disable_count;
    Dedect_t dedect_state;
    uint16_t dedect_period;
    uint16_t stable_count;
    uint32_t rms_sum_current;
    uint32_t rms_sum_voltage;
    uint32_t rms_sum_igbt_temp;
    uint32_t rms_sum_plate_temp;
    uint32_t rms_sum_frequency;
    uint64_t rms_sum_period;
    uint16_t zero_cross_timer;
    uint16_t ntc_check_timer;
    uint16_t power_seperate_timer;
    uint16_t power_consuption_timer;
    uint16_t second_timer;
    pi_controller pi_pwm{16, 128, SET_PWM_MIN, SET_PWM_MAX};
};

#endif //__QUASI_DRIVER_H