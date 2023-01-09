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
TaskHandle_t system_handler;
TaskHandle_t led_handler;
TaskHandle_t modbus_handler;

/* system task */
void system_task_function(void *pvParameters);
/* led task */
void led_task_function(void *pvParameters);
/* modbus task */
void modbus_task_function(void *pvParameters);
/**
  * @brief  main function.
  * @param  none
  * @retval none
  */

crm_clocks_freq_type crm_clocks_freq_struct = {0};
gpio_init_type gpio_init_struct = {0};
tmr_output_config_type A_tmr_output_struct = {0};
tmr_input_config_type A_tmr_input_config_struct = {0};
exint_init_type zero_exint_init_struct = {0};
exint_init_type surge_exint_init_struct = {0};

tmr_output_config_type B_tmr_output_struct = {0};
tmr_input_config_type B_tmr_input_config_struct = {0};

#define PWM_PERIOD_MAX 6650 // ~18KHz
#define PWM_PERIOD_MIN 2800 // ~40KHz
#define TIMER_GUARD_DELTA 600

#define PWM_START_DUTY    225
#define DUTY_RAMP_VALUE   10
#define PULSE_STABLE_COUNT 128

#define SET_PWM_MAX 2000
#define SET_PWM_MIN 0

#define PULSE_DEDECT_PERIOD 1000 // 1sn

#define SURGE_LOCK_TIMEOUT 10000 // 10sn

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
        uint32_t pan_state  : 1;
        uint32_t burn_state : 1;
        uint32_t restart    : 1;
        uint32_t fail : 1;
    } bits;
} System_Flags_t;

typedef struct
{
    uint16_t set_duty;
    uint16_t duty;
    uint16_t period;
    uint16_t count;
    uint16_t captured_period;
    uint16_t pulse_count;
    uint16_t dedect_period;
    Dedect_t dedect_state;
    System_Flags_t flags;
} System_t;

static System_t ChA;
static System_t ChB;

static uint16_t rom_check_crc = 0xAA55;
static uint16_t sw_version = 100;
static uint16_t pulse_dedect_with = 500;

static uint16_t surge_burst_count = 0;

void TMR3_GLOBAL_IRQHandler(void);
void TMR1_BRK_OVF_TRG_HALL_IRQHandler(void);
void TMR1_CH_IRQHandler(void);
void EXINT15_4_IRQHandler(void);
void EXINT1_0_IRQHandler(void);
void ch_init(System_t *Ch);
void ch_control(System_t *Ch);
void ch_stop(System_t *Ch);

/*********************************/

void ch_init(System_t *Ch)
{
    Ch->set_duty = 0;
    Ch->duty = 0;
    Ch->count = 0;
    Ch->pulse_count = 0;
    Ch->period = PWM_PERIOD_MAX;
    Ch->dedect_state = IDLE;
    Ch->dedect_period = PULSE_DEDECT_PERIOD;
    Ch->flags.value = 0;
}

/*********************************/

int main(void)
{
    for(volatile uint32_t t = 0; t < 1000000; t++) //~3sec
    {
        __NOP();
    }

    nvic_priority_group_config(NVIC_PRIORITY_GROUP_4);

    system_clock_config();

    ch_init(&ChA);
    ch_init(&ChB);

    /* init led2 and led3 */
    at32_led_init(LED2);
    at32_led_init(LED3);

    /******** Exti init *********/

    crm_periph_clock_enable(CRM_SCFG_PERIPH_CLOCK, TRUE);
    crm_periph_clock_enable(CRM_GPIOA_PERIPH_CLOCK, TRUE);
    crm_periph_clock_enable(CRM_GPIOF_PERIPH_CLOCK, TRUE);

    scfg_exint_line_config(SCFG_PORT_SOURCE_GPIOA, SCFG_PINS_SOURCE7);

    exint_default_para_init(&zero_exint_init_struct);
    zero_exint_init_struct.line_enable = TRUE;
    zero_exint_init_struct.line_mode = EXINT_LINE_INTERRUPUT;
    zero_exint_init_struct.line_select = EXINT_LINE_7;
    zero_exint_init_struct.line_polarity = EXINT_TRIGGER_RISING_EDGE;
    exint_init(&zero_exint_init_struct);
    exint_flag_clear(EXINT_LINE_7); // ZeroCross pin
    nvic_irq_enable(EXINT15_4_IRQn, 2, 2);

    scfg_exint_line_config(SCFG_PORT_SOURCE_GPIOF, SCFG_PINS_SOURCE0);

    exint_default_para_init(&surge_exint_init_struct);
    surge_exint_init_struct.line_enable = TRUE;
    surge_exint_init_struct.line_mode = EXINT_LINE_INTERRUPUT;
    surge_exint_init_struct.line_select = EXINT_LINE_0;
    surge_exint_init_struct.line_polarity = EXINT_TRIGGER_RISING_EDGE;
    exint_init(&surge_exint_init_struct);
    exint_flag_clear(EXINT_LINE_0); // Surge pin ~250V
    nvic_irq_enable(EXINT1_0_IRQn, 1, 0);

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

    tmr_base_init(TMR1, ChA.period, 0);
    tmr_cnt_dir_set(TMR1, TMR_COUNT_UP);
    tmr_clock_source_div_set(TMR1, TMR_CLOCK_DIV1);

    tmr_output_default_para_init(&A_tmr_output_struct);
    A_tmr_output_struct.oc_mode = TMR_OUTPUT_CONTROL_PWM_MODE_B;
    A_tmr_output_struct.oc_idle_state = TRUE;
    A_tmr_output_struct.oc_polarity = TMR_OUTPUT_ACTIVE_HIGH;
    A_tmr_output_struct.oc_output_state = TRUE;

    tmr_output_channel_config(TMR1, TMR_SELECT_CHANNEL_2, &A_tmr_output_struct); // guard sinyal kapatma farkı hep 600 olmalı ~5uS
    tmr_channel_value_set(TMR1, TMR_SELECT_CHANNEL_2,  ChA.duty + TIMER_GUARD_DELTA); // guard duty

    tmr_output_channel_config(TMR1, TMR_SELECT_CHANNEL_3, &A_tmr_output_struct);
    tmr_channel_value_set(TMR1, TMR_SELECT_CHANNEL_3,  ChA.duty); // pwm duty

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

    //----------------------------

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

    tmr_base_init(TMR3, ChB.period, 0);
    tmr_cnt_dir_set(TMR3, TMR_COUNT_UP);
    tmr_clock_source_div_set(TMR3, TMR_CLOCK_DIV1);

    tmr_output_default_para_init(&B_tmr_output_struct);
    B_tmr_output_struct.oc_mode = TMR_OUTPUT_CONTROL_PWM_MODE_B;
    B_tmr_output_struct.oc_idle_state = TRUE;
    B_tmr_output_struct.oc_polarity = TMR_OUTPUT_ACTIVE_HIGH;
    B_tmr_output_struct.oc_output_state = TRUE;

    tmr_output_channel_config(TMR3, TMR_SELECT_CHANNEL_2, &B_tmr_output_struct); // guard sinyal kapatma farkı hep 600 olmalı ~5uS
    tmr_channel_value_set(TMR3, TMR_SELECT_CHANNEL_2, ChB.duty + TIMER_GUARD_DELTA);// guard duty

    tmr_output_channel_config(TMR3, TMR_SELECT_CHANNEL_4, &B_tmr_output_struct);
    tmr_channel_value_set(TMR3, TMR_SELECT_CHANNEL_4, ChB.duty);  // pwm duty

    tmr_input_default_para_init(&B_tmr_input_config_struct);
    B_tmr_input_config_struct.input_channel_select = TMR_SELECT_CHANNEL_1;
    B_tmr_input_config_struct.input_mapped_select = TMR_CC_CHANNEL_MAPPED_DIRECT;
    B_tmr_input_config_struct.input_polarity_select = TMR_INPUT_FALLING_EDGE;
    tmr_input_channel_init(TMR3, &B_tmr_input_config_struct, TMR_CHANNEL_INPUT_DIV_1);

    tmr_trigger_input_select(TMR3, TMR_SUB_INPUT_SEL_C1DF1);

    tmr_sub_mode_select(TMR3, TMR_SUB_MODE_DIABLE);

    tmr_input_channel_filter_set(TMR3, TMR_SELECT_CHANNEL_1, 12); //12 => ~1uS digital filter 128 cycle

    tmr_interrupt_enable(TMR3, TMR_OVF_INT, TRUE);
    tmr_interrupt_enable(TMR3, TMR_C1_INT, TRUE);
    nvic_irq_enable(TMR3_GLOBAL_IRQn, 2, 0);

    tmr_output_enable(TMR3, TRUE);
    tmr_counter_enable(TMR3, TRUE);

    //----------------------------

    Modbus_Init();

    eMB_AddReadOnlyReg(&rom_check_crc, 0, 1);
    eMB_AddReadOnlyReg(&sw_version, 1, 1);

    eMB_AddReadOnlyReg(&ChA.period, 15, 1);
    eMB_AddReadOnlyReg(&ChB.period, 16, 1);

    eMB_AddReadOnlyReg(&ChA.set_duty, 20, 1);
    eMB_AddReadWriteReg(&ChA.set_duty, 20, 1);
    eMB_AddReadOnlyReg(&ChB.set_duty, 21, 1);
    eMB_AddReadWriteReg(&ChB.set_duty, 21, 1);

    eMB_AddReadOnlyReg(&pulse_dedect_with, 45, 1);
    eMB_AddReadWriteReg(&pulse_dedect_with, 45, 1);

    eMB_AddReadOnlyReg(&ChA.captured_period, 46, 1);//????
    eMB_AddReadWriteReg(&ChA.captured_period, 46, 1);//???

    eMB_AddReadOnlyReg(&ChA.pulse_count, 47, 1);
    eMB_AddReadOnlyReg(&ChB.pulse_count, 48, 1);

    /* init usart1 */
    uart_print_init(9600);

    /* enter critical */
    taskENTER_CRITICAL();

    /* create system task */
    if(xTaskCreate((TaskFunction_t)system_task_function,
                   (const char *)"LED2_task",
                   (uint16_t)512,
                   (void *)NULL,
                   (UBaseType_t)2,
                   (TaskHandle_t *)&system_handler) != pdPASS)
    {
        printf("System task could not be created as there was insufficient heap memory remaining.\r\n");
    }
    else
    {
        printf("System task was created successfully.\r\n");
    }
    /* create led task */
    if(xTaskCreate((TaskFunction_t)led_task_function,
                   (const char *)"LED_task",
                   (uint16_t)512,
                   (void *)NULL,
                   (UBaseType_t)2,
                   (TaskHandle_t *)&led_handler) != pdPASS)
    {
        printf("LED task could not be created as there was insufficient heap memory remaining.\r\n");
    }
    else
    {
        printf("LED task was created successfully.\r\n");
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

/*************************************/

void TMR3_GLOBAL_IRQHandler(void)
{
    if(tmr_flag_get(TMR3, TMR_C1_FLAG) != RESET)
    {
        tmr_flag_clear(TMR3, TMR_C1_FLAG);
        ChB.pulse_count++;
        if(ChB.pulse_count == 1)
        {
            ChB.captured_period = tmr_channel_value_get(TMR3, TMR_SELECT_CHANNEL_1);
        }
        else if(ChB.pulse_count == 2)
        {
            ChB.captured_period = tmr_channel_value_get(TMR3, TMR_SELECT_CHANNEL_1) - ChB.captured_period;
        }
    }
    if(tmr_flag_get(TMR3, TMR_TRIGGER_FLAG) != RESET)
    {
        tmr_flag_clear(TMR3, TMR_TRIGGER_FLAG);
        tmr_flag_clear(TMR3, TMR_OVF_FLAG);
    }
    if(tmr_flag_get(TMR3, TMR_OVF_FLAG) != RESET)
    {
        tmr_flag_clear(TMR3, TMR_OVF_FLAG);
        if(ChB.count)
        {
            if(--ChB.count == 0)
            {
                ChB.period = PWM_PERIOD_MAX;
                ChB.duty += DUTY_RAMP_VALUE;
                tmr_sub_mode_select(TMR3, TMR_SUB_RESET_MODE);
            }
        }
    }
    switch(ChB.dedect_state)
    {
        case IDLE:
            break;
        case START:
            ChB.dedect_state = TRIGGER;
            ChB.duty = pulse_dedect_with;
            tmr_counter_value_set(TMR3, ChB.duty + 1);
            ChB.period = PWM_PERIOD_MIN;
            break;
        case TRIGGER:
            ChB.dedect_state = IDLE;
            ChB.period = 0xFFFF;
            ChB.pulse_count = 0;
            while(tmr_counter_value_get(TMR3) < ChB.duty);
            ChB.duty = 0;
            break;
        default:
            break;
    }
    tmr_channel_value_set(TMR3, TMR_SELECT_CHANNEL_2, ChB.duty + TIMER_GUARD_DELTA);
    tmr_channel_value_set(TMR3, TMR_SELECT_CHANNEL_4, ChB.duty);
    tmr_period_value_set(TMR3, ChB.period);
}

/*************************************/

void EXINT1_0_IRQHandler(void)
{
    if(exint_flag_get(EXINT_LINE_0) != RESET) // Surge Pin ~250V
    {
        ch_stop(&ChA);
        ch_stop(&ChB);
        surge_burst_count = SURGE_LOCK_TIMEOUT;
        at32_led_toggle(LED3);
        exint_flag_clear(EXINT_LINE_0);
    }
}

/*************************************/

void EXINT15_4_IRQHandler(void)
{
    if(exint_flag_get(EXINT_LINE_7) != RESET) // zero Cross Pin
    {
        at32_led_toggle(LED3);
        exint_flag_clear(EXINT_LINE_7);
    }
}

/*************************************/

void TMR1_CH_IRQHandler(void)
{
    if(tmr_flag_get(TMR1, TMR_C1_FLAG) != RESET)
    {
        tmr_flag_clear(TMR1, TMR_C1_FLAG);
        ChA.pulse_count++;
        if(ChA.pulse_count == 1)
        {
            ChA.captured_period = tmr_channel_value_get(TMR1, TMR_SELECT_CHANNEL_1);
        }
        else if(ChA.pulse_count == 2)
        {
            ChA.captured_period = tmr_channel_value_get(TMR1, TMR_SELECT_CHANNEL_1) - ChA.captured_period;
        }
    }
}

/*************************************/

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
        if(ChA.count)
        {
            if(--ChA.count == 0)
            {
                ChA.period = PWM_PERIOD_MAX;
                ChA.duty += DUTY_RAMP_VALUE;
                tmr_sub_mode_select(TMR1, TMR_SUB_RESET_MODE); // TRG ON
            }
        }
    }
    switch(ChA.dedect_state)
    {
        case IDLE:
            break;
        case START:
            ChA.dedect_state = TRIGGER;
            ChA.duty = pulse_dedect_with;
            tmr_counter_value_set(TMR1, ChA.duty + 1);
            ChA.period = PWM_PERIOD_MIN;
            break;
        case TRIGGER:
            ChA.dedect_state = IDLE;
            ChA.period = 0xFFFF;
            ChA.pulse_count = 0;
            while(tmr_counter_value_get(TMR1) < ChA.duty);
            ChA.duty = 0;
            break;
        default:
            break;
    }
    tmr_channel_value_set(TMR1, TMR_SELECT_CHANNEL_2, ChA.duty + TIMER_GUARD_DELTA);
    tmr_channel_value_set(TMR1, TMR_SELECT_CHANNEL_3, ChA.duty);
    tmr_period_value_set(TMR1, ChA.period);
}

/*************************************/

void ch_stop(System_t *Ch)
{
    Ch->duty = 0;
    Ch->period = PWM_PERIOD_MAX;
    Ch->count = 0;
    Ch->pulse_count = 0;
    if(Ch == &ChA)
    {
        tmr_sub_mode_select(TMR1, TMR_SUB_MODE_DIABLE); // TRG OFF
    }
    else //if(Ch == &ChB)
    {
        tmr_sub_mode_select(TMR3, TMR_SUB_MODE_DIABLE); // TRG OFF
    }
    Ch->flags.bits.burn_state = false;
}

/*************************************/

void ch_control(System_t *Ch)
{
    if(Ch->set_duty > SET_PWM_MAX)
    {
        Ch->set_duty = SET_PWM_MAX;
    }
    if(Ch->duty > Ch->set_duty)
    {
        Ch->duty--;
        if(Ch->set_duty == 0)
        {
            //     if(Ch->duty < PWM_START_DUTY)
            //     {
            ch_stop(Ch);
            //     }
            //     else
            //     {
            //         Ch->duty -= PWM_START_DUTY / 4;
            //     }
        }
    }
    else if(Ch->duty < Ch->set_duty)
    {
        if(Ch->flags.bits.burn_state == false)
        {
            if(Ch->flags.bits.pan_state == true)
            {
                Ch->flags.bits.burn_state = true;
                Ch->dedect_state = IDLE;
                Ch->duty = PWM_START_DUTY;
                Ch->period = Ch->captured_period;
                Ch->count = PULSE_STABLE_COUNT;
            }
        }
        else
        {
            Ch->duty++;
        }
    }
    if(--Ch->dedect_period == 0)
    {
        Ch->dedect_period = PULSE_DEDECT_PERIOD;
        if(Ch->set_duty && Ch->flags.bits.burn_state == false)
        {
            Ch->dedect_state = START;
        }
    }
    if(Ch->dedect_period == (PULSE_DEDECT_PERIOD - 50))
    {
        if(Ch->pulse_count > 1 && Ch->pulse_count < 4)
        {
            if(Ch->captured_period > PWM_PERIOD_MAX)
            {
                Ch->captured_period = PWM_PERIOD_MAX;
            }
            else if(Ch->captured_period < PWM_PERIOD_MIN)
            {
                Ch->captured_period = PWM_PERIOD_MIN;
            }
            Ch->flags.bits.pan_state = true;
        }
        else
        {
            Ch->flags.bits.pan_state = false;
        }
    }
}

/*************************************/

void system_task_function(void *pvParameters)
{
    printf("System Task Start.\r\n");
    while(1)
    {
        vTaskDelay(1);
        if(surge_burst_count == 0)
        {
            ch_control(&ChA);
            ch_control(&ChB);
        }
        else
        {
            surge_burst_count--;
        }
    }
}

/*************************************/

/* led task function */
void led_task_function(void *pvParameters)
{
    printf("Led Task Start.\r\n");
    while(1)
    {
        //at32_led_toggle(LED3);
        vTaskDelay(100);
    }
}

/*************************************/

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

/*************************************/

/**
  * @}
  */

/**
  * @}
  */
