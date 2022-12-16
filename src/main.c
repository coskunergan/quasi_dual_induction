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

#define TIMER_PERIOD_MAX 6650 // ~18KHz
#define TIMER_PERIOD_MIN 2800 // ~40KHz
#define TIMER_GUARD_DELTA 600

#define SET_PWM_MAX 2000
#define SET_PWM_MIN 0

static uint16_t A_timer_period = TIMER_PERIOD_MAX;
static uint16_t A_pwm_period = 0;
static uint16_t A_set_pwm_period = 0;
static uint16_t A_timer_sub_trigger = 0;
static uint16_t A_timer_sub_period = 0;

static uint16_t B_timer_period = TIMER_PERIOD_MAX;
static uint16_t B_pwm_period = 0;
static uint16_t B_set_pwm_period = 0;
static uint16_t B_timer_sub_trigger = 0;
static uint16_t B_timer_sub_period = 0;

static uint16_t start_duty = 0;
static uint16_t start_period = 0;

static uint16_t A_try_count = 0;
static uint16_t B_try_count = 0;

int main(void)
{
    for(volatile uint32_t t = 0; t < 500000; t++) //~1sec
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

    tmr_base_init(TMR1, A_timer_period, 0);
    tmr_cnt_dir_set(TMR1, TMR_COUNT_UP);
    tmr_clock_source_div_set(TMR1, TMR_CLOCK_DIV1);

    tmr_output_default_para_init(&A_tmr_output_struct);
    A_tmr_output_struct.oc_mode = TMR_OUTPUT_CONTROL_PWM_MODE_B;
    A_tmr_output_struct.oc_idle_state = TRUE;
    A_tmr_output_struct.oc_polarity = TMR_OUTPUT_ACTIVE_HIGH;
    A_tmr_output_struct.oc_output_state = TRUE;

    tmr_output_channel_config(TMR1, TMR_SELECT_CHANNEL_2, &A_tmr_output_struct); // guard sinyal kapatma farkı hep 600 olmalı ~5uS
    tmr_channel_value_set(TMR1, TMR_SELECT_CHANNEL_2, A_pwm_period + TIMER_GUARD_DELTA); // guard duty

    tmr_output_channel_config(TMR1, TMR_SELECT_CHANNEL_3, &A_tmr_output_struct);
    tmr_channel_value_set(TMR1, TMR_SELECT_CHANNEL_3, A_pwm_period); // pwm duty

    tmr_input_default_para_init(&A_tmr_input_config_struct);
    A_tmr_input_config_struct.input_channel_select = TMR_SELECT_CHANNEL_1;
    A_tmr_input_config_struct.input_mapped_select = TMR_CC_CHANNEL_MAPPED_DIRECT;
    A_tmr_input_config_struct.input_polarity_select = TMR_INPUT_FALLING_EDGE;
    tmr_input_channel_init(TMR1, &A_tmr_input_config_struct, TMR_CHANNEL_INPUT_DIV_1);

    tmr_trigger_input_select(TMR1, TMR_SUB_INPUT_SEL_C1DF1);

    tmr_sub_mode_select(TMR1, TMR_SUB_RESET_MODE);

    tmr_input_channel_filter_set(TMR1, TMR_SELECT_CHANNEL_1, 12); //12 => ~1uS digital filter 128 cycle

    tmr_interrupt_enable(TMR1, TMR_OVF_INT, TRUE);
    nvic_irq_enable(TMR1_BRK_OVF_TRG_HALL_IRQn, 2, 0);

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

    tmr_base_init(TMR3, B_timer_period, 0);
    tmr_cnt_dir_set(TMR3, TMR_COUNT_UP);
    tmr_clock_source_div_set(TMR3, TMR_CLOCK_DIV1);

    tmr_output_default_para_init(&B_tmr_output_struct);
    B_tmr_output_struct.oc_mode = TMR_OUTPUT_CONTROL_PWM_MODE_B;
    B_tmr_output_struct.oc_idle_state = TRUE;
    B_tmr_output_struct.oc_polarity = TMR_OUTPUT_ACTIVE_HIGH;
    B_tmr_output_struct.oc_output_state = TRUE;

    tmr_output_channel_config(TMR3, TMR_SELECT_CHANNEL_2, &B_tmr_output_struct); // guard sinyal kapatma farkı hep 600 olmalı ~5uS
    tmr_channel_value_set(TMR3, TMR_SELECT_CHANNEL_2, B_pwm_period + TIMER_GUARD_DELTA);// guard duty

    tmr_output_channel_config(TMR3, TMR_SELECT_CHANNEL_4, &B_tmr_output_struct);
    tmr_channel_value_set(TMR3, TMR_SELECT_CHANNEL_4, B_pwm_period);  // pwm duty

    tmr_input_default_para_init(&B_tmr_input_config_struct);
    B_tmr_input_config_struct.input_channel_select = TMR_SELECT_CHANNEL_1;
    B_tmr_input_config_struct.input_mapped_select = TMR_CC_CHANNEL_MAPPED_DIRECT;
    B_tmr_input_config_struct.input_polarity_select = TMR_INPUT_FALLING_EDGE;
    tmr_input_channel_init(TMR3, &B_tmr_input_config_struct, TMR_CHANNEL_INPUT_DIV_1);

    tmr_trigger_input_select(TMR3, TMR_SUB_INPUT_SEL_C1DF1);

    tmr_sub_mode_select(TMR3, TMR_SUB_RESET_MODE);

    tmr_input_channel_filter_set(TMR3, TMR_SELECT_CHANNEL_1, 12); //12 => ~1uS digital filter 128 cycle

    tmr_interrupt_enable(TMR3, TMR_OVF_INT, TRUE);
    nvic_irq_enable(TMR3_GLOBAL_IRQn, 2, 0);

    tmr_output_enable(TMR3, TRUE);
    tmr_counter_enable(TMR3, TRUE);

    /*********************************/

    Modbus_Init();

    eMB_AddReadWriteReg(&A_set_pwm_period, 1, 1);
    eMB_AddReadWriteReg(&A_pwm_period, 2, 1);
    eMB_AddReadWriteReg(&A_timer_period, 3, 1);

    eMB_AddReadWriteReg(&start_duty, 5, 1);
    eMB_AddReadWriteReg(&start_period, 6, 1);

    eMB_AddReadWriteReg(&B_set_pwm_period, 11, 1);
    eMB_AddReadWriteReg(&B_pwm_period, 12, 1);
    eMB_AddReadWriteReg(&B_timer_period, 13, 1);
    /* init usart1 */
    uart_print_init(115200);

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
        B_timer_sub_trigger++;
    }
    if(tmr_flag_get(TMR3, TMR_OVF_FLAG) != RESET)
    {
        tmr_flag_clear(TMR3, TMR_OVF_FLAG);
        B_timer_sub_period++;
    }
    tmr_channel_value_set(TMR3, TMR_SELECT_CHANNEL_2, B_pwm_period + TIMER_GUARD_DELTA);
    tmr_channel_value_set(TMR3, TMR_SELECT_CHANNEL_4, B_pwm_period);
    tmr_period_value_set(TMR3, B_timer_period);
}

void TMR1_BRK_OVF_TRG_HALL_IRQHandler(void)
{
    if(tmr_flag_get(TMR1, TMR_TRIGGER_FLAG) != RESET)
    {
        tmr_flag_clear(TMR1, TMR_TRIGGER_FLAG);
        tmr_flag_clear(TMR1, TMR_OVF_FLAG);
        A_timer_sub_trigger++;
    }
    if(tmr_flag_get(TMR1, TMR_OVF_FLAG) != RESET)
    {
        tmr_flag_clear(TMR1, TMR_OVF_FLAG);
        A_timer_sub_period++;
    }
    tmr_channel_value_set(TMR1, TMR_SELECT_CHANNEL_2, A_pwm_period + TIMER_GUARD_DELTA);
    tmr_channel_value_set(TMR1, TMR_SELECT_CHANNEL_3, A_pwm_period);
    tmr_period_value_set(TMR1, A_timer_period);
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
        if(A_timer_sub_trigger == 0)
        {
            if(A_try_count)
            {
                if(--A_try_count == 0)
                {
                    A_set_pwm_period = 0;
                }
            }
        }
        else
        {
            A_try_count = 100;
        }
        /*************************************/
        if(B_timer_sub_trigger == 0)
        {
            if(B_try_count)
            {
                if(--B_try_count == 0)
                {
                    B_set_pwm_period = 0;
                }
            }
        }
        else
        {
            B_try_count = 100;
        }
        /*************************************/
        if(A_timer_sub_trigger > A_timer_sub_period)
        {
            if(A_timer_period > TIMER_PERIOD_MIN)
            {
                A_timer_period--;
            }
        }
        else
        {
            if(A_timer_period < TIMER_PERIOD_MAX)
            {
                A_timer_period++;
            }
        }
        A_timer_sub_trigger = A_timer_sub_period = 0;
        /*************************************/
        if(B_timer_sub_trigger > B_timer_sub_period)
        {
            if(B_timer_period > TIMER_PERIOD_MIN)
            {
                B_timer_period--;
            }
        }
        else
        {
            if(B_timer_period < TIMER_PERIOD_MAX)
            {
                B_timer_period++;
            }
        }
        B_timer_sub_trigger = B_timer_sub_period = 0;
        /*************************************/
        /*************************************/
        /*************************************/
        if(start_duty > SET_PWM_MAX / 4)
        {
            start_duty = SET_PWM_MAX / 4;
        }
        /*************************************/
        if(start_period > TIMER_PERIOD_MAX)
        {
            start_period = TIMER_PERIOD_MAX;
        }
        else if(start_period < TIMER_PERIOD_MIN)
        {
            start_period = TIMER_PERIOD_MIN;
        }
        /*************************************/
        /*************************************/
        /*************************************/

        if(A_set_pwm_period > SET_PWM_MAX)
        {
            A_set_pwm_period = SET_PWM_MAX;
        }
        if(A_pwm_period > A_set_pwm_period)
        {
            A_pwm_period--;
            if(A_set_pwm_period == 0)
            {
                A_pwm_period = 0;
            }
        }
        else if(A_pwm_period < A_set_pwm_period)
        {
            if(A_pwm_period == 0)
            {
                A_pwm_period = start_duty;
                A_timer_period = start_period;
                A_try_count = 100; // 100mSn
            }
            A_pwm_period++;
        }

        /*************************************/
        /*************************************/
        /*************************************/

        if(B_set_pwm_period > SET_PWM_MAX)
        {
            B_set_pwm_period = SET_PWM_MAX;
        }

        if(B_pwm_period > B_set_pwm_period)
        {
            B_pwm_period--;
            if(B_set_pwm_period == 0)
            {
                B_pwm_period = 0;
            }
        }
        else if(B_pwm_period < B_set_pwm_period)
        {
            if(B_pwm_period == 0)
            {
                B_pwm_period = start_duty;
                B_timer_period = start_period;
                B_try_count = 100; // 100mSn
            }
            B_pwm_period++;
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
        // for(volatile uint32_t t = 0; t < 200; t++)
        // {
        //     __NOP();
        // }
        // at32_led_toggle(LED3);
        // for(volatile uint32_t t = 0; t < 200; t++)
        // {
        //     __NOP();
        // }
        // at32_led_toggle(LED3);
        // for(volatile uint32_t t = 0; t < 200; t++)
        // {
        //     __NOP();
        // }
        vTaskDelay(100);
        //printf("LEd_1 Task.\r\n");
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
