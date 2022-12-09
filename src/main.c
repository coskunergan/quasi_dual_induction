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
static uint16_t temp = 0x1234;
crm_clocks_freq_type crm_clocks_freq_struct = {0};
gpio_init_type gpio_init_struct = {0};
tmr_output_config_type tmr_output_struct;
tmr_input_config_type tmr_input_config_struct;
tmr_brkdt_config_type tmr_brkdt_config_struct = {0};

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

    /* timer1 output pin configuration */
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

    /* hang mode test
      1/tmr1 is configured as master timer:
       - toggle mode is used

      2/tmr1 is configured as slave timer for an external trigger connected
       to tmr1 ti2 pin (tmr1 ch2 configured as input pin):
       - the tmr1 c2if2 is used as trigger input
       - rising edge is used to start and stop the tmr1: hang mode.

      * the timxclk is fixed to 120 mhz, the prescaler is equal to 2 so the tmrx clock
        counter is equal to 40 mhz.
        tmrx frequency = tmrx clock counter/ (2*(timx_period + 1)) = 333.33 khz.
    */

    uint16_t prescaler_value = (uint16_t)(system_core_clock / 24000000) - 1;
    tmr_base_init(TMR1, 1600, 1); // ~15khz
    tmr_cnt_dir_set(TMR1, TMR_COUNT_UP);
    tmr_clock_source_div_set(TMR1, TMR_CLOCK_DIV1);

    tmr_output_default_para_init(&tmr_output_struct);
    tmr_output_struct.oc_mode = TMR_OUTPUT_CONTROL_PWM_MODE_A;
    tmr_output_struct.oc_idle_state = TRUE;
    tmr_output_struct.oc_polarity = TMR_OUTPUT_ACTIVE_LOW;
    tmr_output_struct.oc_output_state = TRUE;
    // tmr_output_struct.occ_output_state = FALSE;
    // tmr_output_struct.occ_polarity = TMR_OUTPUT_ACTIVE_HIGH;
    // tmr_output_struct.occ_idle_state = FALSE;

    tmr_output_channel_config(TMR1, TMR_SELECT_CHANNEL_2, &tmr_output_struct); // gard sinyal kapatma farkı hep 600 olmalı ~5uS
    tmr_channel_value_set(TMR1, TMR_SELECT_CHANNEL_2, 250);

    tmr_output_channel_config(TMR1, TMR_SELECT_CHANNEL_3, &tmr_output_struct);
    tmr_channel_value_set(TMR1, TMR_SELECT_CHANNEL_3, 128);

    tmr_input_default_para_init(&tmr_input_config_struct);
    tmr_input_config_struct.input_channel_select = TMR_SELECT_CHANNEL_1;
    tmr_input_config_struct.input_mapped_select = TMR_CC_CHANNEL_MAPPED_DIRECT;
    tmr_input_config_struct.input_polarity_select = TMR_INPUT_FALLING_EDGE;
    tmr_input_channel_init(TMR1, &tmr_input_config_struct, TMR_CHANNEL_INPUT_DIV_1);

    //tmr_channel1_input_select(TMR1, TMR_CHANEL1_CONNECTED_C1IRAW);

    tmr_trigger_input_select(TMR1, TMR_SUB_INPUT_SEL_C1DF1);

    tmr_sub_mode_select(TMR1, TMR_SUB_RESET_MODE);

    //tmr_interrupt_enable(TMR1, TMR_TRIGGER_INT, TRUE);

    tmr_input_channel_filter_set(TMR1, TMR_SELECT_CHANNEL_1, 12); //12 => ~1uS digital filter 128 cycle

    //tmr_one_cycle_mode_enable(TMR1, TRUE);

    /* automatic output enable, break, dead time and lock configuration */
    // tmr_brkdt_default_para_init(&tmr_brkdt_config_struct);
    // tmr_brkdt_config_struct.brk_enable = FALSE;
    // tmr_brkdt_config_struct.auto_output_enable = TRUE;
    // tmr_brkdt_config_struct.deadtime = 0;
    // tmr_brkdt_config_struct.fcsodis_state = TRUE;
    // tmr_brkdt_config_struct.fcsoen_state = TRUE;
    // tmr_brkdt_config_struct.brk_polarity = TMR_BRK_INPUT_ACTIVE_HIGH;
    // tmr_brkdt_config_struct.wp_level = TMR_WP_OFF;
    // tmr_brkdt_config(TMR1, &tmr_brkdt_config_struct);
    // tmr_channel_buffer_enable(TMR1, FALSE);    

    //tmr_interrupt_enable(TMR1, TMR_OVF_INT, TRUE);
    //tmr_interrupt_enable(TMR1, TMR_TRIGGER_INT, TRUE);
    //nvic_irq_enable(TMR1_BRK_OVF_TRG_HALL_IRQn, 2, 0);

    tmr_output_enable(TMR1, TRUE);
    tmr_counter_enable(TMR1, TRUE);

    /*********************************/

    Modbus_Init();

    eMB_AddReadWriteReg(&temp, 1, 1);

    /* init usart1 */
    uart_print_init(115200);

    /* enter critical */
    taskENTER_CRITICAL();

    /* create led2 task */
    // if(xTaskCreate((TaskFunction_t)led2_task_function,
    //                (const char *)"LED2_task",
    //                (uint16_t)512,
    //                (void *)NULL,
    //                (UBaseType_t)2,
    //                (TaskHandle_t *)&led2_handler) != pdPASS)
    // {
    //     printf("LED2 task could not be created as there was insufficient heap memory remaining.\r\n");
    // }
    // else
    // {
    //     printf("LED2 task was created successfully.\r\n");
    // }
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
    // if(xTaskCreate((TaskFunction_t)modbus_task_function,
    //                (const char *)"Modbus_task",
    //                (uint16_t)512,
    //                (void *)NULL,
    //                (UBaseType_t)0,// yüksek olan öncelikli !!!
    //                (TaskHandle_t *)&modbus_handler) != pdPASS)
    // {
    //     printf("Modbus task could not be created as there was insufficient heap memory remaining.\r\n");
    // }
    // else
    // {
    //     printf("Modbus task was created successfully.\r\n");
    // }

    /* exit critical */
    taskEXIT_CRITICAL();

    /* start scheduler */
    vTaskStartScheduler();
}

// void TMR1_BRK_OVF_TRG_HALL_IRQHandler(void)
// {
//     /* clear tmr1 com pending bit */
//     tmr_flag_clear(TMR1, TMR_TRIGGER_FLAG);
//     tmr_flag_clear(TMR1, TMR_BRK_FLAG);
//     tmr_flag_clear(TMR1, TMR_C1_RECAPTURE_FLAG);
//     tmr_flag_clear(TMR1, TMR_C1_FLAG);
//     tmr_flag_clear(TMR1, TMR_OVF_FLAG);
//     at32_led_toggle(LED2);
//     //tmr_event_sw_trigger(TMR1, TMR_TRIGGER_SWTRIG);

// }

/* led2 task function */
void led2_task_function(void *pvParameters)
{
    printf("LEd_2 Task Start.\r\n");
    while(1)
    {
//        at32_led_toggle(LED2);
        vTaskDelay(100);
        //tmr_event_sw_trigger(TMR1, TMR_C1_SWTRIG);
        //printf("LEd_2 Task.\r\n");
    }
}

/* led3 task function */
void led3_task_function(void *pvParameters)
{
    printf("LEd_3 Task Start.\r\n");
    while(1)
    {
        at32_led_toggle(LED3);
        for(volatile uint32_t t = 0; t < 300; t++) 
        {
            __NOP();
        }
        at32_led_toggle(LED3);
        for(volatile uint32_t t = 0; t < 300; t++) 
        {
            __NOP();
        }
        at32_led_toggle(LED3);
        for(volatile uint32_t t = 0; t < 300; t++) 
        {
            __NOP();
        }        
        //vTaskDelay(1);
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
