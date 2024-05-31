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
#include "quasi_driver.hpp"

/** @addtogroup UTILITIES_examples
  * @{
  */

/** @addtogroup FreeRTOS_demo
  * @{
  */
TaskHandle_t system_handler;
TaskHandle_t led_handler;
TaskHandle_t modbus_handler;

quasi_driver ChA;
quasi_driver ChB;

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

static uint16_t rom_check_crc = 0xAA55;
static uint16_t sw_version = DRIVER_VERSION;

volatile uint16_t adc1_ordinary_valuetab[8] = {0};

uint16_t mcu_temp;

bool ext_board = false;

// #define DEBUG_MODE_ON // comment for release mode!!

/*************************************/

static void gpio_config(void)
{
    gpio_init_type gpio_initstructure;
    crm_periph_clock_enable(CRM_GPIOA_PERIPH_CLOCK, TRUE);
    crm_periph_clock_enable(CRM_GPIOB_PERIPH_CLOCK, TRUE);

    gpio_default_para_init(&gpio_initstructure);

    gpio_initstructure.gpio_drive_strength = GPIO_DRIVE_STRENGTH_STRONGER;
    gpio_initstructure.gpio_out_type  = GPIO_OUTPUT_PUSH_PULL;
    gpio_initstructure.gpio_mode = GPIO_MODE_INPUT;
    gpio_initstructure.gpio_pins = GPIO_PINS_15;
    gpio_initstructure.gpio_pull = GPIO_PULL_NONE;
    gpio_init(GPIOA, &gpio_initstructure);

    while(!gpio_input_data_bit_read(GPIOA, GPIO_PINS_15))// debugger pin tutucusu!
    {
        wdt_counter_reload();
    }

    gpio_initstructure.gpio_mode = GPIO_MODE_ANALOG;
#ifndef FODA_G3_PLATFORM
    gpio_initstructure.gpio_pins = GPIO_PINS_0 | GPIO_PINS_1 | GPIO_PINS_2 | GPIO_PINS_3 | GPIO_PINS_4 | GPIO_PINS_5 | GPIO_PINS_6;
#else
    gpio_initstructure.gpio_pins = GPIO_PINS_0 | GPIO_PINS_1 | GPIO_PINS_2 | GPIO_PINS_3 | GPIO_PINS_5 | GPIO_PINS_6 | GPIO_PINS_7;
#endif
    gpio_initstructure.gpio_pull = GPIO_PULL_DOWN;
    gpio_init(GPIOA, &gpio_initstructure);

    /* USART ADR configure the gpio */
    gpio_initstructure.gpio_drive_strength = GPIO_DRIVE_STRENGTH_STRONGER;
    gpio_initstructure.gpio_out_type  = GPIO_OUTPUT_PUSH_PULL;
    gpio_initstructure.gpio_mode = GPIO_MODE_INPUT;
    gpio_initstructure.gpio_pins = GPIO_PINS_13;
    gpio_initstructure.gpio_pull = GPIO_PULL_NONE;
#ifndef DEBUG_MODE_ON
    gpio_init(GPIOA, &gpio_initstructure);
#endif
    /* ID check pin configure the gpio */
    gpio_initstructure.gpio_drive_strength = GPIO_DRIVE_STRENGTH_STRONGER;
    gpio_initstructure.gpio_out_type  = GPIO_OUTPUT_PUSH_PULL;
    gpio_initstructure.gpio_mode = GPIO_MODE_INPUT;
    gpio_initstructure.gpio_pins = GPIO_PINS_11;
    gpio_initstructure.gpio_pull = GPIO_PULL_UP;
    gpio_init(GPIOA, &gpio_initstructure);

    for(volatile uint32_t t = 0; t < 10000; t++) //~60msec
    {
        __NOP();
    }
    if(!gpio_input_data_bit_read(GPIOA, GPIO_PINS_11))
    {
        for(volatile uint32_t t = 0; t < 5000; t++) //~30msec
        {
            __NOP();
        }
        if(!gpio_input_data_bit_read(GPIOA, GPIO_PINS_11))
        {
            for(volatile uint32_t t = 0; t < 5000; t++) //~30msec
            {
                __NOP();
            }
            if(!gpio_input_data_bit_read(GPIOA, GPIO_PINS_11))
            {
                ext_board = true;
            }
        }
    }
}

/*************************************/

static void dma_config(void)
{
    dma_init_type dma_init_struct;
    crm_periph_clock_enable(CRM_DMA1_PERIPH_CLOCK, TRUE);
    nvic_irq_enable(DMA1_Channel1_IRQn, 2, 2);
    dma_reset(DMA1_CHANNEL1);
    dma_default_para_init(&dma_init_struct);
    dma_init_struct.buffer_size = 8;
    dma_init_struct.direction = DMA_DIR_PERIPHERAL_TO_MEMORY;
    dma_init_struct.memory_base_addr = (uint32_t)adc1_ordinary_valuetab;
    dma_init_struct.memory_data_width = DMA_MEMORY_DATA_WIDTH_HALFWORD;
    dma_init_struct.memory_inc_enable = TRUE;
    dma_init_struct.peripheral_base_addr = (uint32_t) & (ADC1->odt);
    dma_init_struct.peripheral_data_width = DMA_PERIPHERAL_DATA_WIDTH_HALFWORD;
    dma_init_struct.peripheral_inc_enable = FALSE;
    dma_init_struct.priority = DMA_PRIORITY_HIGH;
    dma_init_struct.loop_mode_enable = TRUE;
    dma_init(DMA1_CHANNEL1, &dma_init_struct);

    dma_interrupt_enable(DMA1_CHANNEL1, DMA_FDT_INT, TRUE);
    dma_channel_enable(DMA1_CHANNEL1, TRUE);
}

/*************************************/

static void adc_config(void)
{
    adc_base_config_type adc_base_struct;

    crm_periph_clock_enable(CRM_ADC1_PERIPH_CLOCK, TRUE);
    crm_adc_clock_div_set(CRM_ADC_DIV_6);

    adc_base_default_para_init(&adc_base_struct);
    adc_base_struct.sequence_mode = TRUE;
    adc_base_struct.repeat_mode = TRUE;
    adc_base_struct.data_align = ADC_RIGHT_ALIGNMENT;
    adc_base_struct.ordinary_channel_length = 8;
    adc_base_config(ADC1, &adc_base_struct);
#ifndef FODA_G3_PLATFORM
    adc_ordinary_channel_set(ADC1, ADC_CHANNEL_0, 1, ADC_SAMPLETIME_239_5); // ChA igbt ntc
    adc_ordinary_channel_set(ADC1, ADC_CHANNEL_1, 2, ADC_SAMPLETIME_239_5); // ChB igbt ntc
    adc_ordinary_channel_set(ADC1, ADC_CHANNEL_2, 3, ADC_SAMPLETIME_239_5); // ChA curr
    adc_ordinary_channel_set(ADC1, ADC_CHANNEL_3, 4, ADC_SAMPLETIME_239_5); // ChA plate ntc
    adc_ordinary_channel_set(ADC1, ADC_CHANNEL_4, 5, ADC_SAMPLETIME_239_5); // ChB plate ntc
    adc_ordinary_channel_set(ADC1, ADC_CHANNEL_5, 6, ADC_SAMPLETIME_239_5); // ChB curr
    adc_ordinary_channel_set(ADC1, ADC_CHANNEL_6, 7, ADC_SAMPLETIME_239_5); // ChA,ChB Voltage
#else
    adc_ordinary_channel_set(ADC1, ADC_CHANNEL_7, 1, ADC_SAMPLETIME_239_5); // ChB igbt ntc
    adc_ordinary_channel_set(ADC1, ADC_CHANNEL_1, 2, ADC_SAMPLETIME_239_5); // ChA igbt ntc
    adc_ordinary_channel_set(ADC1, ADC_CHANNEL_6, 3, ADC_SAMPLETIME_239_5); // ChB curr
    adc_ordinary_channel_set(ADC1, ADC_CHANNEL_3, 4, ADC_SAMPLETIME_239_5); // ChB plate ntc
    adc_ordinary_channel_set(ADC1, ADC_CHANNEL_2, 5, ADC_SAMPLETIME_239_5); // ChA plate ntc
    adc_ordinary_channel_set(ADC1, ADC_CHANNEL_5, 6, ADC_SAMPLETIME_239_5); // ChA curr
    adc_ordinary_channel_set(ADC1, ADC_CHANNEL_0, 7, ADC_SAMPLETIME_239_5); // ChA,ChB Voltage
#endif
    adc_ordinary_channel_set(ADC1, ADC_CHANNEL_16, 8, ADC_SAMPLETIME_239_5);
    adc_ordinary_conversion_trigger_set(ADC1, ADC12_ORDINARY_TRIG_SOFTWARE, TRUE);
    adc_dma_mode_enable(ADC1, TRUE);
    adc_tempersensor_vintrv_enable(TRUE);

    adc_enable(ADC1, TRUE);
    adc_calibration_init(ADC1);
    while(adc_calibration_init_status_get(ADC1));
    adc_calibration_start(ADC1);
    while(adc_calibration_status_get(ADC1));

    adc_ordinary_software_trigger_enable(ADC1, TRUE);
}


/*************************************/

static void exti_config(void)
{
    exint_init_type zero_exint_init_struct;
    exint_init_type surge_exint_init_struct;

    crm_periph_clock_enable(CRM_SCFG_PERIPH_CLOCK, TRUE);
    crm_periph_clock_enable(CRM_GPIOA_PERIPH_CLOCK, TRUE);
    crm_periph_clock_enable(CRM_GPIOB_PERIPH_CLOCK, TRUE);
    crm_periph_clock_enable(CRM_GPIOF_PERIPH_CLOCK, TRUE);

    scfg_exint_line_config(SCFG_PORT_SOURCE_GPIOA, SCFG_PINS_SOURCE7);

#ifndef FODA_G3_PLATFORM
    exint_default_para_init(&zero_exint_init_struct);
    zero_exint_init_struct.line_enable = TRUE;
    zero_exint_init_struct.line_mode = EXINT_LINE_INTERRUPUT;
    zero_exint_init_struct.line_select = EXINT_LINE_7;
    zero_exint_init_struct.line_polarity = EXINT_TRIGGER_RISING_EDGE;
    exint_init(&zero_exint_init_struct);
    exint_flag_clear(EXINT_LINE_7); // ZeroCross pin
    nvic_irq_enable(EXINT15_4_IRQn, 2, 2);
#else
    exint_default_para_init(&zero_exint_init_struct);
    zero_exint_init_struct.line_enable = TRUE;
    zero_exint_init_struct.line_mode = EXINT_LINE_INTERRUPUT;
    zero_exint_init_struct.line_select = EXINT_LINE_4;
    zero_exint_init_struct.line_polarity = EXINT_TRIGGER_RISING_EDGE;
    exint_init(&zero_exint_init_struct);
    exint_flag_clear(EXINT_LINE_4); // ZeroCross pin
    nvic_irq_enable(EXINT15_4_IRQn, 2, 2);
#endif

    scfg_exint_line_config(SCFG_PORT_SOURCE_GPIOF, SCFG_PINS_SOURCE0);

    exint_default_para_init(&surge_exint_init_struct);
    surge_exint_init_struct.line_enable = TRUE;
    surge_exint_init_struct.line_mode = EXINT_LINE_INTERRUPUT;
    surge_exint_init_struct.line_select = EXINT_LINE_0;
    surge_exint_init_struct.line_polarity = EXINT_TRIGGER_RISING_EDGE;
    exint_init(&surge_exint_init_struct);
    exint_flag_clear(EXINT_LINE_0); // Surge pin ~250V
    nvic_irq_enable(EXINT1_0_IRQn, 1, 0);

    scfg_exint_line_config(SCFG_PORT_SOURCE_GPIOF, SCFG_PINS_SOURCE1);

    exint_default_para_init(&surge_exint_init_struct);
    surge_exint_init_struct.line_enable = TRUE;
    surge_exint_init_struct.line_mode = EXINT_LINE_INTERRUPUT;
    surge_exint_init_struct.line_select = EXINT_LINE_1;
    surge_exint_init_struct.line_polarity = EXINT_TRIGGER_FALLING_EDGE;
    exint_init(&surge_exint_init_struct);
    exint_flag_clear(EXINT_LINE_1); // INT_PPG2 pin
    nvic_irq_enable(EXINT1_0_IRQn, 1, 0);

    scfg_exint_line_config(SCFG_PORT_SOURCE_GPIOB, SCFG_PINS_SOURCE3);

    exint_default_para_init(&surge_exint_init_struct);
    surge_exint_init_struct.line_enable = TRUE;
    surge_exint_init_struct.line_mode = EXINT_LINE_INTERRUPUT;
    surge_exint_init_struct.line_select = EXINT_LINE_3;
    surge_exint_init_struct.line_polarity = EXINT_TRIGGER_FALLING_EDGE;
    exint_init(&surge_exint_init_struct);
    exint_flag_clear(EXINT_LINE_3); // INT_PPG1 pin
    nvic_irq_enable(EXINT3_2_IRQn, 2, 2);

    scfg_exint_line_config(SCFG_PORT_SOURCE_GPIOB, SCFG_PINS_SOURCE6);

    exint_default_para_init(&surge_exint_init_struct);
    surge_exint_init_struct.line_enable = TRUE;
    surge_exint_init_struct.line_mode = EXINT_LINE_INTERRUPUT;
    surge_exint_init_struct.line_select = EXINT_LINE_6;
    surge_exint_init_struct.line_polarity = EXINT_TRIGGER_FALLING_EDGE;
    exint_init(&surge_exint_init_struct);
    exint_flag_clear(EXINT_LINE_6); // INT_PPG pin
    nvic_irq_enable(EXINT15_4_IRQn, 2, 2);
}

/*************************************/

static void tmr_config(void)
{
    gpio_init_type gpio_init_struct;
    crm_clocks_freq_type crm_clocks_freq_struct = {0};
    tmr_output_config_type A_tmr_output_struct;
    tmr_input_config_type A_tmr_input_config_struct;
    tmr_output_config_type B_tmr_output_struct;
    tmr_input_config_type B_tmr_input_config_struct;
    tmr_output_config_type tmr_oc_init_structure;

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

    gpio_init_struct.gpio_pins = GPIO_PINS_11;
    gpio_init_struct.gpio_mode = GPIO_MODE_MUX;
    gpio_init_struct.gpio_out_type = GPIO_OUTPUT_PUSH_PULL;
    gpio_init_struct.gpio_pull = GPIO_PULL_NONE;
    gpio_init_struct.gpio_drive_strength = GPIO_DRIVE_STRENGTH_STRONGER;
    gpio_init(GPIOA, &gpio_init_struct);

    gpio_bits_set(GPIOA, GPIO_PINS_9 | GPIO_PINS_8 | GPIO_PINS_10);

    gpio_pin_mux_config(GPIOA, GPIO_PINS_SOURCE8, GPIO_MUX_2);
    gpio_pin_mux_config(GPIOA, GPIO_PINS_SOURCE9, GPIO_MUX_2);
    gpio_pin_mux_config(GPIOA, GPIO_PINS_SOURCE10, GPIO_MUX_2);
    gpio_pin_mux_config(GPIOA, GPIO_PINS_SOURCE11, GPIO_MUX_2);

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

    tmr_output_channel_config(TMR1, TMR_SELECT_CHANNEL_4, &A_tmr_output_struct);
    tmr_channel_value_set(TMR1, TMR_SELECT_CHANNEL_4,  0); // V33b // max 1800 -> 200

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

    gpio_init_struct.gpio_pins = GPIO_PINS_0;
    gpio_init_struct.gpio_mode = GPIO_MODE_MUX;
    gpio_init_struct.gpio_out_type = GPIO_OUTPUT_PUSH_PULL;
    gpio_init_struct.gpio_pull = GPIO_PULL_NONE;
    gpio_init_struct.gpio_drive_strength = GPIO_DRIVE_STRENGTH_STRONGER;
    gpio_init(GPIOB, &gpio_init_struct);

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

    gpio_pin_mux_config(GPIOB, GPIO_PINS_SOURCE0, GPIO_MUX_1);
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

    tmr_output_channel_config(TMR3, TMR_SELECT_CHANNEL_3, &B_tmr_output_struct);
    tmr_channel_value_set(TMR3, TMR_SELECT_CHANNEL_3,  0); // V33a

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

    //----------- FAN Timer -------------
    crm_periph_clock_enable(CRM_GPIOB_PERIPH_CLOCK, TRUE);
    crm_periph_clock_enable(CRM_TMR17_PERIPH_CLOCK, TRUE);

    gpio_default_para_init(&gpio_init_struct);

    gpio_init_struct.gpio_pins = GPIO_PINS_7;
    gpio_init_struct.gpio_mode = GPIO_MODE_MUX;
    gpio_init_struct.gpio_out_type = GPIO_OUTPUT_PUSH_PULL;
    gpio_init_struct.gpio_pull = GPIO_PULL_NONE;
    gpio_init_struct.gpio_drive_strength = GPIO_DRIVE_STRENGTH_STRONGER;
    gpio_init(GPIOB, &gpio_init_struct);

    gpio_pin_mux_config(GPIOB, GPIO_PINS_SOURCE7, GPIO_MUX_2);

    tmr_base_init(TMR17, 30000, 4); // 1KHz
    tmr_cnt_dir_set(TMR17, TMR_COUNT_UP);
    tmr_clock_source_div_set(TMR17, TMR_CLOCK_DIV1);

    tmr_output_default_para_init(&tmr_oc_init_structure);
    tmr_oc_init_structure.oc_mode = TMR_OUTPUT_CONTROL_PWM_MODE_A;
    tmr_oc_init_structure.occ_output_state = TRUE;
    tmr_oc_init_structure.occ_polarity = TMR_OUTPUT_ACTIVE_HIGH;
    tmr_oc_init_structure.occ_idle_state = TRUE;

    tmr_output_channel_config(TMR17, TMR_SELECT_CHANNEL_1, &tmr_oc_init_structure);
    tmr_channel_value_set(TMR17, TMR_SELECT_CHANNEL_1, 30000);

    tmr_output_enable(TMR17, TRUE);
    tmr_counter_enable(TMR17, TRUE);
    //-----------------------------------
}

/*************************************/

static void Update_Fan_Speed(void)
{
    static bool first_start = false;
    static uint8_t first_start_cnt = 0;
    uint16_t speed = (ChA.fan_speed > ChB.fan_speed) ? ChA.fan_speed : ChB.fan_speed;

    if(speed > 0)
    {
        if(first_start == false)
        {
            first_start = true;
            first_start_cnt = 4; // ~1sn
        }
    }
    else
    {
        if((first_start == true) && (first_start_cnt == 0))
        {
            first_start = false;
        }
    }
    if(first_start_cnt)
    {
        first_start_cnt--;
        if(first_start_cnt > 1)
        {
            speed = 15000;
        }
    }
    if(speed > 0 && speed < 800)
    {
        speed = 800; // sürdür
    }
    tmr_channel_value_set(TMR17, TMR_SELECT_CHANNEL_1, speed);
}

/*************************************/
#ifndef DEBUG_MODE_ON
static void wdt_config(void)
{
    wdt_register_write_enable(TRUE);
    wdt_divider_set(WDT_CLK_DIV_4);
    /* set reload value
     timeout = reload_value * (divider / lick_freq )    (s)
     lick_freq    = 40000 Hz
     divider      = 4
     reload_value = 3000
     timeout = 3000 * (4 / 40000 ) = 0.3s = 300ms
    */
    wdt_reload_value_set(3000 - 1);
    wdt_counter_reload();
    wdt_enable();
}
#endif
/*************************************/
/*************************************/
/*************************************/
/*************************************/
/*************************************/
/*************************************/

int main(void)
{
#ifndef DEBUG_MODE_ON
    wdt_config();

    for(volatile uint32_t t = 0; t < 500000; t++) //~3sec
    {
        __NOP();
        wdt_counter_reload();
    }
#endif

    nvic_priority_group_config(NVIC_PRIORITY_GROUP_4);

    system_clock_config();

    gpio_config();

    /* init led2 and led3 */
//     at32_led_init(LED2);
// #ifndef DEBUG_MODE_ON
//     at32_led_init(LED3);
// #endif
    exti_config();

    dma_config();

    adc_config();

    tmr_config();

    //----------------------------
    Modbus_Init();

    eMB_AddReadOnlyReg(&rom_check_crc, 0, 1);
    eMB_AddReadOnlyReg(&sw_version, 1, 1);

    eMB_AddReadOnlyReg(&ChA.voltage, 2, 1);
    //eMB_AddReadWriteReg(&ChA.voltage, 2, 1);
    eMB_AddReadOnlyReg(&ChA.rms_frequency, 3, 1);

    eMB_AddReadOnlyReg(&ChA.rms_current, 5, 1);
    eMB_AddReadOnlyReg(&ChB.rms_current, 6, 1);

    eMB_AddReadOnlyReg((uint16_t *)&ChA.duty, 10, 1);
    eMB_AddReadOnlyReg((uint16_t *)&ChB.duty, 11, 1);

    eMB_AddReadOnlyReg(&ChA.rms_period, 15, 1);
    eMB_AddReadOnlyReg(&ChB.rms_period, 16, 1);

    eMB_AddReadOnlyReg(&ChA.set_power, 20, 1);
    eMB_AddReadWriteReg(&ChA.set_power, 20, 1);
    eMB_AddReadOnlyReg(&ChB.set_power, 21, 1);
    eMB_AddReadWriteReg(&ChB.set_power, 21, 1);

    eMB_AddReadOnlyReg(&ChA.output_power, 25, 1);
    eMB_AddReadOnlyReg(&ChB.output_power, 26, 1);

    eMB_AddReadOnlyReg(&ChA.info, 30, 1);
    eMB_AddReadOnlyReg(&ChB.info, 31, 1);

    eMB_AddReadOnlyReg(&ChA.rms_plate_temp, 35, 1);
    eMB_AddReadOnlyReg(&ChB.rms_plate_temp, 36, 1);

    eMB_AddReadOnlyReg(&ChA.rms_igbt_temp, 40, 1);
    eMB_AddReadOnlyReg(&ChB.rms_igbt_temp, 41, 1);

    eMB_AddReadOnlyReg(&ChA.adc_current, 45, 1);// TEST

    //eMB_AddReadWriteReg(&ChA.pulse_dedect_with, 45, 1);

    eMB_AddReadOnlyReg(&ChA.captured_period, 46, 1);
    eMB_AddReadOnlyReg(&ChA.available_power, 47, 1);
    eMB_AddReadOnlyReg(&ChB.available_power, 48, 1);

    /* init usart1 */
#ifndef DEBUG_MODE_ON
    uart_print_init(9600); // comment func. for debug!!!
#endif

    /* enter critical */
    taskENTER_CRITICAL();

    /* create system task */
    if(xTaskCreate((TaskFunction_t)system_task_function,
                   (const char *)"System_task",
                   (uint16_t)512,
                   (void *)NULL,
                   (UBaseType_t)2,
                   (TaskHandle_t *)&system_handler) != pdPASS)
    {
        printf("System task could not be created as there was insufficient heap memory remaining.\r\n");
    }
    else
    {
#ifndef DEBUG_MODE_ON
        printf("System task was created successfully.\r\n");
#endif
    }

    /* create modbus task */
    if(xTaskCreate((TaskFunction_t)modbus_task_function,
                   (const char *)"Modbus_task",
                   (uint16_t)512,
                   (void *)NULL,
                   (UBaseType_t)1,// yüksek olan öncelikli !!!
                   (TaskHandle_t *)&modbus_handler) != pdPASS)
    {
        printf("Modbus task could not be created as there was insufficient heap memory remaining.\r\n");
    }
    else
    {
#ifndef DEBUG_MODE_ON
        printf("Modbus task was created successfully.\r\n");
#endif
    }

    /* create led task */
    if(xTaskCreate((TaskFunction_t)led_task_function,
                   (const char *)"Led_task",
                   (uint16_t)512,
                   (void *)NULL,
                   (UBaseType_t)0,
                   (TaskHandle_t *)&led_handler) != pdPASS)
    {
        printf("LED task could not be created as there was insufficient heap memory remaining.\r\n");
    }
    else
    {
#ifndef DEBUG_MODE_ON
        printf("LED task was created successfully.\r\n");
#endif
    }

    /* exit critical */
    taskEXIT_CRITICAL();

    /* start scheduler */
    vTaskStartScheduler();
}

/*************************************/

void system_task_function(void *pvParameters)
{
#ifndef DEBUG_MODE_ON
    printf("System Task Start.\r\n");
#endif
    while(1)
    {
        vTaskDelay(1);
        ChA.tick_ms();
        ChB.tick_ms();
    }
}

/*************************************/
/*************************************/
/*************************************/
/*************************************/
/*************************************/
/*************************************/

/* led task function */
void led_task_function(void *pvParameters)
{
#ifndef DEBUG_MODE_ON
    printf("Led Task Start.\r\n");
#endif
    while(1)
    {
        //at32_led_toggle(LED3);
#ifndef DEBUG_MODE_ON
        wdt_counter_reload();
#else
        ChA.flags.bits.zero_cross = true;
        ChB.flags.bits.zero_cross = true;
#endif
        vTaskDelay(250);
        Update_Fan_Speed();
        mcu_temp = (ADC_TEMP_BASE - (double)adc1_ordinary_valuetab[7] * ADC_VREF / 4096) / ADC_TEMP_SLOPE + 25;
    }
}

/*************************************/

/* modbus task function */
void modbus_task_function(void *pvParameters)
{
    static uint32_t set_clear_timer = 0;
#ifndef DEBUG_MODE_ON
    printf("MODBUS Task Start.\r\n");
#endif
    vTaskDelay(2000);
    while(1)
    {
        vTaskDelay(1);
        Ms_Tick_Modbus();
        if(Modbus_Procces())
        {
            set_clear_timer = 0;
        }
        if(++set_clear_timer > 2500)
        {
            set_clear_timer = 0;
            ChA.set_power = 0;
            ChB.set_power = 0;
        }
    }
}

/*************************************/



/**
  * @}
  */

/**
  * @}
  */
