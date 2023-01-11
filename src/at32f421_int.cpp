/**
  **************************************************************************
  * @file     at32f421_int.c
  * @version  v2.0.8
  * @date     2022-08-16
  * @brief    main interrupt service routines.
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

/* includes ------------------------------------------------------------------*/
#include "at32f421_int.h"
#include "at32f421_board.h"
#include "modbus\include\mb.h"
#include "quasi_driver.h"

extern uint8_t rx_byte;
extern uint8_t usart_tx_buffer[PRINT_UART_TX_BUFFER_SIZE];
extern uint8_t usart_tx_counter;
extern uint8_t usart_tx_index;

extern quasi_driver ChA;
extern quasi_driver ChB;

//extern uint16_t adc_value_to_int_temp;

/** @addtogroup UTILITIES_examples
  * @{
  */

/** @addtogroup FreeRTOS_demo
  * @{
  */

/**
  * @brief  this function handles nmi exception.
  * @param  none
  * @retval none
  */
void NMI_Handler(void)
{
}

/**
  * @brief  this function handles hard fault exception.
  * @param  none
  * @retval none
  */
void HardFault_Handler(void)
{
    /* go to infinite loop when hard fault exception occurs */
    while(1)
    {
    }
}

/**
  * @brief  this function handles memory manage exception.
  * @param  none
  * @retval none
  */
void MemManage_Handler(void)
{
    /* go to infinite loop when memory manage exception occurs */
    while(1)
    {
    }
}

/**
  * @brief  this function handles bus fault exception.
  * @param  none
  * @retval none
  */
void BusFault_Handler(void)
{
    /* go to infinite loop when bus fault exception occurs */
    while(1)
    {
    }
}

/**
  * @brief  this function handles usage fault exception.
  * @param  none
  * @retval none
  */
void UsageFault_Handler(void)
{
    /* go to infinite loop when usage fault exception occurs */
    while(1)
    {
    }
}

/**
  * @brief  this function handles svcall exception.
  * @param  none
  * @retval none
  */
//void SVC_Handler(void)
//{
//}

/**
  * @brief  this function handles debug monitor exception.
  * @param  none
  * @retval none
  */
void DebugMon_Handler(void)
{
}

/**
  * @brief  this function handles pendsv_handler exception.
  * @param  none
  * @retval none
  */
//void PendSV_Handler(void)
//{
//}

/**
  * @brief  this function handles systick handler.
  * @param  none
  * @retval none
  */
//void SysTick_Handler(void)
//{
//}

void USART2_IRQHandler(void)
{
    if(usart_flag_get(PRINT_UART, USART_RDBF_FLAG) != RESET)
    {
        /* read one byte from the receive data register */
        rx_byte = usart_data_receive(PRINT_UART);
        pxMBFrameCBByteReceived();
    }
    if(usart_flag_get(PRINT_UART, USART_TDBE_FLAG) != RESET)
    {
        /* write one byte to the transmit data register */
        if(usart_tx_index != usart_tx_counter)
        {
            usart_data_transmit(PRINT_UART, usart_tx_buffer[usart_tx_counter++]);
            if(usart_tx_counter == PRINT_UART_TX_BUFFER_SIZE)
            {
                usart_tx_counter = 0;
            }
        }
        else
        {
            /* disable the usart2 transmit interrupt */
            usart_interrupt_enable(PRINT_UART, USART_TDBE_INT, FALSE);
        }
        pxMBFrameCBTransmitterEmpty();
    }
}


/*************************************/

void DMA1_Channel1_IRQHandler(void)
{
    if(dma_flag_get(DMA1_FDT1_FLAG) != RESET)
    {
        dma_flag_clear(DMA1_FDT1_FLAG);
        at32_led_toggle(LED3);
        ChA.adc_done();
        ChB.adc_done();
    }
}

// /*************************************/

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
                tmr_sub_mode_select(TMR3, TMR_SUB_RESET_MODE); // TRG ON
            }
        }
        else
        {
            //ChB.duty = 0; ??????????????????
            tmr_sub_mode_select(TMR3, TMR_SUB_MODE_DIABLE); // TRG OFF
        }
    }
    switch(ChB.dedect_state)
    {
        case IDLE:
            break;
        case START:
            ChB.dedect_state = TRIGGER;
            ChB.duty = ChB.pulse_dedect_with;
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
        ChA.surge_burst();
        tmr_sub_mode_select(TMR1, TMR_SUB_MODE_DIABLE); // TRG OFF
        ChB.surge_burst();
        tmr_sub_mode_select(TMR3, TMR_SUB_MODE_DIABLE); // TRG OFF
        exint_flag_clear(EXINT_LINE_0);
    }
}

/*************************************/

void EXINT15_4_IRQHandler(void)
{
    if(exint_flag_get(EXINT_LINE_7) != RESET) // zero Cross Pin
    {
        ChA.zero_cross();
        ChB.zero_cross();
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
        else
        {
            //ChA.duty = 0; ??????????????????
            tmr_sub_mode_select(TMR1, TMR_SUB_MODE_DIABLE); // TRG OFF
        }        
    }
    switch(ChA.dedect_state)
    {
        case IDLE:
            break;
        case START:
            ChA.dedect_state = TRIGGER;
            ChA.duty = ChA.pulse_dedect_with;;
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

/**
  * @}
  */

/**
  * @}
  */
