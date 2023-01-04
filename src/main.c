/**
  **************************************************************************
  * @file     main.c
  * @version  v2.0.8
  * @date     2022-08-16
  * @brief    main program
  **************************************************************************
  *                       Copyright notice & Disclaimer
  *
  * The software Board Support Package (BSP) that is made available to
  * download from Artery official website is the copyrighted work of Artery.
  * Artery authorizes customers to use, copy, and distribute the BSP
  * software and its related documentation for the purpose of design and
  * development in conjunction with Artery microcontrollers. Use of the
  * software is governed by this copyright notice and the following disclaimer.
  *
  * THIS SOFTWARE IS PROVIDED ON "AS IS" BASIS WITHOUT WARRANTIES,
  * GUARANTEES OR REPRESENTATIONS OF ANY KIND. ARTERY EXPRESSLY DISCLAIMS,
  * TO THE FULLEST EXTENT PERMITTED BY LAW, ALL EXPRESS, IMPLIED OR
  * STATUTORY OR OTHER WARRANTIES, GUARANTEES OR REPRESENTATIONS,
  * INCLUDING BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY,
  * FITNESS FOR A PARTICULAR PURPOSE, OR NON-INFRINGEMENT.
  *
  **************************************************************************
  */

#include "at32f421_board.h"
#include "at32f421_clock.h"
#include "stdbool.h"
#include "FreeRTOS.h"
#include "task.h"

/** @addtogroup UTILITIES_examples
  * @{
  */

/** @addtogroup FreeRTOS_demo
  * @{
  */
TaskHandle_t led2_handler;
TaskHandle_t led3_handler;
TaskHandle_t modbus_handler;

/* led2 task */
void led2_task_function(void *pvParameters);
/* led3 task */
void led3_task_function(void *pvParameters);
/* modbus task */
void modbus_task_function(void *pvParameters);
/**
  * @brief  main function.
  * @param  none
  * @retval none
  */

crm_clocks_freq_type crm_clocks_freq_struct = {0};
gpio_init_type gpio_init_struct = {0};
tmr_output_config_type A_tmr_output_struct;
tmr_input_config_type A_tmr_input_config_struct;

tmr_output_config_type B_tmr_output_struct;
tmr_input_config_type B_tmr_input_config_struct;

void TMR3_GLOBAL_IRQHandler(void);
void TMR1_BRK_OVF_TRG_HALL_IRQHandler(void);

#define PWM_PERIOD_MAX 6650 // ~18KHz
#define PWM_PERIOD_MIN 2800 // ~40KHz
#define TIMER_GUARD_DELTA 600

#define PWM_START_DUTY    225
#define DUTY_RAMP_VALUE   10

#define SET_PWM_MAX 2000
#define SET_PWM_MIN 0

static uint16_t rom_check_crc = 0xAA55;
static uint16_t sw_version = 100;
static uint16_t A_pwm_period = PWM_PERIOD_MAX;
static uint16_t A_pwm_duty = 0;
static uint16_t A_set_pwm_period = 0;

static uint16_t B_pwm_period = PWM_PERIOD_MAX;
static uint16_t B_pwm_duty = 0;
static uint16_t B_set_pwm_period = 0;

static uint16_t start_period = 3300;

static uint16_t A_stabil_count = 0;
static uint16_t B_stabil_count = 0;

static uint16_t A_mag_fb;
static uint16_t B_mag_fb;

static uint16_t pulse_dedect_with = 400;
static uint16_t pulse_dedect_period = 0;
static uint8_t pulse_state = 0;

int main(void)
{
    for(volatile uint32_t t = 0; t < 1000000; t++) //~3sec
    {
        __NOP();
    }

    nvic_priority_group_config(NVIC_PRIORITY_GROUP_4);

    system_clock_config();

    /* init led2 and led3 */
    at32_led_init(LED2);
    at32_led_init(LED3);

    /******** timer pwm init *********/

    /* get system clock */
    crm_clocks_freq_get(&crm_clocks_freq_struct);

    /* enable tmr1/gpioa clock */
    crm_periph_clock_enable(CRM_TMR1_PERIPH_CLOCK, TRUE);
    crm_periph_clock_enable(CRM_GPIOA_PERIPH_CLOCK, TRUE);

    /* TMR-1 output pin configuration */
    gpio_init_struct.gpio_pins = GPIO_PINS_8;
    gpio_init_struct.gpio_mode = GPIO_MODE_MUX;
    gpio_init_struct.gpio_out_type = GPIO_OUTPUT_PUSH_PULL;
    gpio_init_struct.gpio_pull = GPIO_PULL_NONE;
    gpio_init_struct.gpio_drive_strength = GPIO_DRIVE_STRENGTH_STRONGER;
    gpio_init(GPIOA, &gpio_init_struct);

    gpio_init_struct.gpio_pins = GPIO_PINS_9;
    gpio_init_struct.gpio_mode = GPIO_MODE_MUX;
    gpio_init_struct.gpio_out_type = GPIO_OUTPUT_PUSH_PULL;
    gpio_init_struct.gpio_pull = GPIO_PULL_NONE;
    gpio_init_struct.gpio_drive_strength = GPIO_DRIVE_STRENGTH_STRONGER;
    gpio_init(GPIOA, &gpio_init_struct);

    gpio_init_struct.gpio_pins = GPIO_PINS_10;
    gpio_init_struct.gpio_mode = GPIO_MODE_MUX;
    gpio_init_struct.gpio_out_type = GPIO_OUTPUT_PUSH_PULL;
    gpio_init_struct.gpio_pull = GPIO_PULL_NONE;
    gpio_init_struct.gpio_drive_strength = GPIO_DRIVE_STRENGTH_STRONGER;
    gpio_init(GPIOA, &gpio_init_struct);

    gpio_bits_set(GPIOA, GPIO_PINS_9 | GPIO_PINS_8 | GPIO_PINS_10);

    gpio_pin_mux_config(GPIOA, GPIO_PINS_SOURCE8, GPIO_MUX_2);
    gpio_pin_mux_config(GPIOA, GPIO_PINS_SOURCE9, GPIO_MUX_2);
    gpio_pin_mux_config(GPIOA, GPIO_PINS_SOURCE10, GPIO_MUX_2);

    tmr_base_init(TMR1, A_pwm_period, 0);
    tmr_cnt_dir_set(TMR1, TMR_COUNT_UP);
    tmr_clock_source_div_set(TMR1, TMR_CLOCK_DIV1);

    tmr_output_default_para_init(&A_tmr_output_struct);
    A_tmr_output_struct.oc_mode = TMR_OUTPUT_CONTROL_PWM_MODE_B;
    A_tmr_output_struct.oc_idle_state = TRUE;
    A_tmr_output_struct.oc_polarity = TMR_OUTPUT_ACTIVE_HIGH;
    A_tmr_output_struct.oc_output_state = TRUE;

    tmr_output_channel_config(TMR1, TMR_SELECT_CHANNEL_2, &A_tmr_output_struct); // guard sinyal kapatma farkı hep 600 olmalı ~5uS
    tmr_channel_value_set(TMR1, TMR_SELECT_CHANNEL_2, A_pwm_duty + TIMER_GUARD_DELTA); // guard duty

    tmr_output_channel_config(TMR1, TMR_SELECT_CHANNEL_3, &A_tmr_output_struct);
    tmr_channel_value_set(TMR1, TMR_SELECT_CHANNEL_3, A_pwm_duty); // pwm duty

    tmr_input_default_para_init(&A_tmr_input_config_struct);
    A_tmr_input_config_struct.input_channel_select = TMR_SELECT_CHANNEL_1;
    A_tmr_input_config_struct.input_mapped_select = TMR_CC_CHANNEL_MAPPED_DIRECT;
    A_tmr_input_config_struct.input_polarity_select = TMR_INPUT_FALLING_EDGE;
    tmr_input_channel_init(TMR1, &A_tmr_input_config_struct, TMR_CHANNEL_INPUT_DIV_1);

    tmr_trigger_input_select(TMR1, TMR_SUB_INPUT_SEL_C1DF1);

    tmr_sub_mode_select(TMR1, TMR_SUB_MODE_DIABLE);

    tmr_input_channel_filter_set(TMR1, TMR_SELECT_CHANNEL_1, 12); //12 => ~1uS digital filter 128 cycle

    tmr_interrupt_enable(TMR1, TMR_OVF_INT, TRUE);
    tmr_interrupt_enable(TMR1, TMR_C1_INT, TRUE);
    nvic_irq_enable(TMR1_BRK_OVF_TRG_HALL_IRQn, 2, 0);
    nvic_irq_enable(TMR1_CH_IRQn, 2, 0);

    tmr_output_enable(TMR1, TRUE);
    tmr_counter_enable(TMR1, TRUE);

    /*********************************/

    /* TMR-3 output pin configuration */
    crm_periph_clock_enable(CRM_TMR3_PERIPH_CLOCK, TRUE);
    crm_periph_clock_enable(CRM_GPIOB_PERIPH_CLOCK, TRUE);

    gpio_init_struct.gpio_pins = GPIO_PINS_1;
    gpio_init_struct.gpio_mode = GPIO_MODE_MUX;
    gpio_init_struct.gpio_out_type = GPIO_OUTPUT_PUSH_PULL;
    gpio_init_struct.gpio_pull = GPIO_PULL_NONE;
    gpio_init_struct.gpio_drive_strength = GPIO_DRIVE_STRENGTH_STRONGER;
    gpio_init(GPIOB, &gpio_init_struct);

    gpio_init_struct.gpio_pins = GPIO_PINS_4;
    gpio_init_struct.gpio_mode = GPIO_MODE_MUX;
    gpio_init_struct.gpio_out_type = GPIO_OUTPUT_PUSH_PULL;
    gpio_init_struct.gpio_pull = GPIO_PULL_NONE;
    gpio_init_struct.gpio_drive_strength = GPIO_DRIVE_STRENGTH_STRONGER;
    gpio_init(GPIOB, &gpio_init_struct);

    gpio_init_struct.gpio_pins = GPIO_PINS_5;
    gpio_init_struct.gpio_mode = GPIO_MODE_MUX;
    gpio_init_struct.gpio_out_type = GPIO_OUTPUT_PUSH_PULL;
    gpio_init_struct.gpio_pull = GPIO_PULL_NONE;
    gpio_init_struct.gpio_drive_strength = GPIO_DRIVE_STRENGTH_STRONGER;
    gpio_init(GPIOB, &gpio_init_struct);

    gpio_bits_set(GPIOB, GPIO_PINS_1 | GPIO_PINS_4 | GPIO_PINS_5);

    gpio_pin_mux_config(GPIOB, GPIO_PINS_SOURCE1, GPIO_MUX_1);
    gpio_pin_mux_config(GPIOB, GPIO_PINS_SOURCE4, GPIO_MUX_1);
    gpio_pin_mux_config(GPIOB, GPIO_PINS_SOURCE5, GPIO_MUX_1);

    tmr_base_init(TMR3, B_pwm_period, 0);
    tmr_cnt_dir_set(TMR3, TMR_COUNT_UP);
    tmr_clock_source_div_set(TMR3, TMR_CLOCK_DIV1);

    tmr_output_default_para_init(&B_tmr_output_struct);
    B_tmr_output_struct.oc_mode = TMR_OUTPUT_CONTROL_PWM_MODE_B;
    B_tmr_output_struct.oc_idle_state = TRUE;
    B_tmr_output_struct.oc_polarity = TMR_OUTPUT_ACTIVE_HIGH;
    B_tmr_output_struct.oc_output_state = TRUE;

    tmr_output_channel_config(TMR3, TMR_SELECT_CHANNEL_2, &B_tmr_output_struct); // guard sinyal kapatma farkı hep 600 olmalı ~5uS
    tmr_channel_value_set(TMR3, TMR_SELECT_CHANNEL_2, B_pwm_duty + TIMER_GUARD_DELTA);// guard duty

    tmr_output_channel_config(TMR3, TMR_SELECT_CHANNEL_4, &B_tmr_output_struct);
    tmr_channel_value_set(TMR3, TMR_SELECT_CHANNEL_4, B_pwm_duty);  // pwm duty

    tmr_input_default_para_init(&B_tmr_input_config_struct);
    B_tmr_input_config_struct.input_channel_select = TMR_SELECT_CHANNEL_1;
    B_tmr_input_config_struct.input_mapped_select = TMR_CC_CHANNEL_MAPPED_DIRECT;
    B_tmr_input_config_struct.input_polarity_select = TMR_INPUT_FALLING_EDGE;
    tmr_input_channel_init(TMR3, &B_tmr_input_config_struct, TMR_CHANNEL_INPUT_DIV_1);

    tmr_trigger_input_select(TMR3, TMR_SUB_INPUT_SEL_C1DF1);

    tmr_sub_mode_select(TMR3, TMR_SUB_MODE_DIABLE);

    tmr_input_channel_filter_set(TMR3, TMR_SELECT_CHANNEL_1, 12); //12 => ~1uS digital filter 128 cycle

    tmr_interrupt_enable(TMR3, TMR_OVF_INT, TRUE);
    nvic_irq_enable(TMR3_GLOBAL_IRQn, 2, 0);

    tmr_output_enable(TMR3, TRUE);
    tmr_counter_enable(TMR3, TRUE);

    /*********************************/

    Modbus_Init();

    eMB_AddReadOnlyReg(&rom_check_crc, 0, 1);
    eMB_AddReadOnlyReg(&sw_version, 1, 1);

    eMB_AddReadOnlyReg(&A_pwm_period, 15, 1);
    eMB_AddReadOnlyReg(&B_pwm_period, 16, 1);

    eMB_AddReadOnlyReg(&A_set_pwm_period, 20, 1);
    eMB_AddReadWriteReg(&A_set_pwm_period, 20, 1);
    eMB_AddReadOnlyReg(&B_set_pwm_period, 21, 1);
    eMB_AddReadWriteReg(&B_set_pwm_period, 21, 1);

    eMB_AddReadOnlyReg(&pulse_dedect_with, 45, 1);
    eMB_AddReadWriteReg(&pulse_dedect_with, 45, 1);

    eMB_AddReadOnlyReg(&pulse_dedect_period, 46, 1);
    eMB_AddReadWriteReg(&pulse_dedect_period, 46, 1);

    eMB_AddReadOnlyReg(&A_mag_fb, 47, 1);
    eMB_AddReadOnlyReg(&B_mag_fb, 48, 1);

    /* init usart1 */
    uart_print_init(9600);

    /* enter critical */
    taskENTER_CRITICAL();

    /* create led2 task */
    if(xTaskCreate((TaskFunction_t)led2_task_function,
                   (const char *)"LED2_task",
                   (uint16_t)512,
                   (void *)NULL,
                   (UBaseType_t)2,
                   (TaskHandle_t *)&led2_handler) != pdPASS)
    {
        printf("LED2 task could not be created as there was insufficient heap memory remaining.\r\n");
    }
    else
    {
        printf("LED2 task was created successfully.\r\n");
    }
    /* create led3 task */
    if(xTaskCreate((TaskFunction_t)led3_task_function,
                   (const char *)"LED3_task",
                   (uint16_t)512,
                   (void *)NULL,
                   (UBaseType_t)2,
                   (TaskHandle_t *)&led3_handler) != pdPASS)
    {
        printf("LED3 task could not be created as there was insufficient heap memory remaining.\r\n");
    }
    else
    {
        printf("LED3 task was created successfully.\r\n");
    }

    /* create modbus task */
    if(xTaskCreate((TaskFunction_t)modbus_task_function,
                   (const char *)"Modbus_task",
                   (uint16_t)512,
                   (void *)NULL,
                   (UBaseType_t)0,// yüksek olan öncelikli !!!
                   (TaskHandle_t *)&modbus_handler) != pdPASS)
    {
        printf("Modbus task could not be created as there was insufficient heap memory remaining.\r\n");
    }
    else
    {
        printf("Modbus task was created successfully.\r\n");
    }

    /* exit critical */
    taskEXIT_CRITICAL();

    /* start scheduler */
    vTaskStartScheduler();
}


void TMR3_GLOBAL_IRQHandler(void)
{
    if(tmr_flag_get(TMR3, TMR_TRIGGER_FLAG) != RESET)
    {
        tmr_flag_clear(TMR3, TMR_TRIGGER_FLAG);
        tmr_flag_clear(TMR3, TMR_OVF_FLAG);
    }
    if(tmr_flag_get(TMR3, TMR_OVF_FLAG) != RESET)
    {
        tmr_flag_clear(TMR3, TMR_OVF_FLAG);
        if(B_stabil_count)
        {
            if(--B_stabil_count == 0)
            {
                B_pwm_period = PWM_PERIOD_MAX;
                B_pwm_duty += DUTY_RAMP_VALUE;
                tmr_sub_mode_select(TMR3, TMR_SUB_RESET_MODE);
            }
        }
    }
    tmr_channel_value_set(TMR3, TMR_SELECT_CHANNEL_2, B_pwm_duty + TIMER_GUARD_DELTA);
    tmr_channel_value_set(TMR3, TMR_SELECT_CHANNEL_4, B_pwm_duty);
    tmr_period_value_set(TMR3, B_pwm_period);
}

void TMR1_CH_IRQHandler(void)
{
    if(tmr_flag_get(TMR1, TMR_C1_FLAG) != RESET)
    {
        tmr_flag_clear(TMR1, TMR_C1_FLAG);
        A_mag_fb++;
        if(A_mag_fb == 1 || A_mag_fb == 2)
        {
            at32_led_toggle(LED3);
            if(pulse_dedect_period == 0)
            {
                pulse_dedect_period = tmr_channel_value_get(TMR1, TMR_SELECT_CHANNEL_1);
            }
            else
            {
                pulse_dedect_period = tmr_channel_value_get(TMR1, TMR_SELECT_CHANNEL_1) - pulse_dedect_period;
            }
        }
    }
}

void TMR1_BRK_OVF_TRG_HALL_IRQHandler(void)
{
    if(tmr_flag_get(TMR1, TMR_TRIGGER_FLAG) != RESET)
    {
        tmr_flag_clear(TMR1, TMR_TRIGGER_FLAG);
        tmr_flag_clear(TMR1, TMR_OVF_FLAG);
    }
    if(tmr_flag_get(TMR1, TMR_OVF_FLAG) != RESET)
    {
        tmr_flag_clear(TMR1, TMR_OVF_FLAG);
        if(A_stabil_count)
        {
            if(--A_stabil_count == 0)
            {
                A_pwm_period = PWM_PERIOD_MAX;
                A_pwm_duty += DUTY_RAMP_VALUE;
                tmr_sub_mode_select(TMR1, TMR_SUB_RESET_MODE); // TRG ON
            }
        }
    }

    switch(pulse_state)
    {
        case 0:
            break;
        case 1:
            pulse_state++;
            A_pwm_duty = pulse_dedect_with;
            tmr_counter_value_set(TMR1, A_pwm_duty + 1);
            A_pwm_period = PWM_PERIOD_MIN;
            break;
        case 2:
            pulse_state++;
            while(tmr_counter_value_get(TMR1) < A_pwm_duty);
            A_pwm_duty = 0;
            A_pwm_period = 0xFFFF;
            pulse_dedect_period = 0;
            A_mag_fb = 0;
            break;
        case 3:
        default:
            pulse_state = 0;
            break;
    }

    tmr_channel_value_set(TMR1, TMR_SELECT_CHANNEL_2, A_pwm_duty + TIMER_GUARD_DELTA);
    tmr_channel_value_set(TMR1, TMR_SELECT_CHANNEL_3, A_pwm_duty);
    tmr_period_value_set(TMR1, A_pwm_period);
}

/* led2 task function */
void led2_task_function(void *pvParameters)
{
    printf("LEd_2 Task Start.\r\n");
    while(1)
    {
        at32_led_toggle(LED2);
        vTaskDelay(1);
        /*************************************/
        /*************************************/
        /*************************************/
        if(start_period > PWM_PERIOD_MAX)
        {
            start_period = PWM_PERIOD_MAX;
        }
        else if(start_period < PWM_PERIOD_MIN)
        {
            start_period = PWM_PERIOD_MIN;
        }
        /*************************************/
        /*************************************/
        /*************************************/

        if(A_set_pwm_period > SET_PWM_MAX)
        {
            A_set_pwm_period = SET_PWM_MAX;
        }
        if(A_pwm_duty > A_set_pwm_period)
        {
            A_pwm_duty--;
            if(A_set_pwm_period == 0)
            {
                A_pwm_duty = 0;
                A_pwm_period = PWM_PERIOD_MAX;
                A_stabil_count = 0;
                tmr_sub_mode_select(TMR1, TMR_SUB_MODE_DIABLE); // TRG OFF
            }
        }
        else if(A_pwm_duty < A_set_pwm_period)
        {
            if(A_pwm_duty == 0)
            {
                A_pwm_duty = PWM_START_DUTY;
                A_pwm_period = start_period;
                A_stabil_count = 128;
                tmr_sub_mode_select(TMR1, TMR_SUB_MODE_DIABLE); // TRG OFF ???? gerekli mi ?
            }
            A_pwm_duty++;
        }

        /*************************************/
        /*************************************/
        /*************************************/
        if(B_set_pwm_period > SET_PWM_MAX)
        {
            B_set_pwm_period = SET_PWM_MAX;
        }

        if(B_pwm_duty > B_set_pwm_period)
        {
            B_pwm_duty--;
            if(B_set_pwm_period == 0)
            {
                B_pwm_duty = 0;
                B_pwm_period = PWM_PERIOD_MAX;
                B_stabil_count = 0;
                tmr_sub_mode_select(TMR3, TMR_SUB_MODE_DIABLE);
            }
        }
        else if(B_pwm_duty < B_set_pwm_period)
        {
            if(B_pwm_duty == 0)
            {
                B_pwm_duty = PWM_START_DUTY;
                B_pwm_period = start_period;
                B_stabil_count = 128;
            }
            B_pwm_duty++;
        }
    }
}

/* led3 task function */
void led3_task_function(void *pvParameters)
{
    printf("LEd_3 Task Start.\r\n");
    while(1)
    {
        at32_led_toggle(LED3);
        vTaskDelay(1000);
        pulse_state = 1;
    }
}

/* modbus task function */
void modbus_task_function(void *pvParameters)
{
    printf("MODBUS Task Start.\r\n");
    while(1)
    {
        vTaskDelay(1);
        Ms_Tick_Modbus();
        Modbus_Procces();
    }
}

/**
  * @}
  */

/**
  * @}
  */
