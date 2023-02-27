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
#include "quasi_driver.hpp"

extern uint8_t rx_byte;
extern uint8_t usart_tx_buffer[PRINT_UART_TX_BUFFER_SIZE];
extern uint8_t usart_tx_counter;
extern uint8_t usart_tx_index;
extern volatile uint16_t adc1_ordinary_valuetab[8];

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
        ChA.adc_current = adc1_ordinary_valuetab[2];
        ChA.adc_voltage = adc1_ordinary_valuetab[6];
        ChA.adc_igbt_temp = adc1_ordinary_valuetab[0];
        ChA.adc_plate_temp = adc1_ordinary_valuetab[3];
        ChB.adc_current = adc1_ordinary_valuetab[5];
        ChB.adc_voltage = adc1_ordinary_valuetab[6];
        ChB.adc_igbt_temp = adc1_ordinary_valuetab[1];
        ChB.adc_plate_temp = adc1_ordinary_valuetab[4];
        ChA.adc_done();
        ChB.adc_done();
        dma_flag_clear(DMA1_FDT1_FLAG);
    }
}

// /*************************************/

void TMR3_GLOBAL_IRQHandler(void) // CH:B
{
    if(tmr_flag_get(TMR3, TMR_C1_FLAG) != RESET)
    {
        tmr_flag_clear(TMR3, TMR_C1_FLAG);
        ChB.tmr_capture(tmr_channel_value_get(TMR3, TMR_SELECT_CHANNEL_1));
    }
    if(tmr_flag_get(TMR3, TMR_TRIGGER_FLAG) != RESET)
    {
        tmr_flag_clear(TMR3, TMR_TRIGGER_FLAG);
        tmr_flag_clear(TMR3, TMR_OVF_FLAG);
    }
    if(tmr_flag_get(TMR3, TMR_OVF_FLAG) != RESET)
    {
        tmr_flag_clear(TMR3, TMR_OVF_FLAG);
        if(ChB.tmr_overflow((uint32_t *)&TMR3->cval))
        {
            tmr_sub_mode_select(TMR3, TMR_SUB_RESET_MODE); // TRG ON
        }
        else
        {
            tmr_sub_mode_select(TMR3, TMR_SUB_MODE_DIABLE); // TRG OFF
        }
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
    if(exint_flag_get(EXINT_LINE_1) != RESET) // INT PPG2 Pin G1.3
    {
#ifndef FODA_G3_PLATFORM
        ChB.int_ppg_limit();
#else
        ChA.int_ppg_limit();
#endif
        exint_flag_clear(EXINT_LINE_1);
    }
}

/*************************************/

void EXINT3_2_IRQHandler(void)
{
    if(exint_flag_get(EXINT_LINE_3) != RESET) // INT PPG1 Pin G1.3
    {
#ifndef FODA_G3_PLATFORM
        ChA.int_ppg_limit();
#else
        ChB.int_ppg_limit();
#endif
        exint_flag_clear(EXINT_LINE_3);
    }
}

/*************************************/

void EXINT15_4_IRQHandler(void)
{
#ifndef FODA_G3_PLATFORM
    if(exint_flag_get(EXINT_LINE_7) != RESET) // zero Cross Pin
    {
        ChA.zero_cross();
        ChB.zero_cross();
        exint_flag_clear(EXINT_LINE_7);
    }
#else
    if(exint_flag_get(EXINT_LINE_4) != RESET) // zero Cross Pin
    {
        ChA.zero_cross();
        ChB.zero_cross();
        exint_flag_clear(EXINT_LINE_4);
    }
#endif
    if(exint_flag_get(EXINT_LINE_6) != RESET) // INT PPG Pin
    {
        ChA.int_ppg_max();
        ChB.int_ppg_max();
        exint_flag_clear(EXINT_LINE_6);
    }
}

/*************************************/

void TMR1_CH_IRQHandler(void)
{
    if(tmr_flag_get(TMR1, TMR_C1_FLAG) != RESET)
    {
        tmr_flag_clear(TMR1, TMR_C1_FLAG);
        ChA.tmr_capture(tmr_channel_value_get(TMR1, TMR_SELECT_CHANNEL_1));
    }
}

/*************************************/

void TMR1_BRK_OVF_TRG_HALL_IRQHandler(void) // CH:A
{
    if(tmr_flag_get(TMR1, TMR_TRIGGER_FLAG) != RESET)
    {
        tmr_flag_clear(TMR1, TMR_TRIGGER_FLAG);
        tmr_flag_clear(TMR1, TMR_OVF_FLAG);
    }
    if(tmr_flag_get(TMR1, TMR_OVF_FLAG) != RESET)
    {
        tmr_flag_clear(TMR1, TMR_OVF_FLAG);

        if(ChA.tmr_overflow((uint32_t *)&TMR1->cval))
        {
            tmr_sub_mode_select(TMR1, TMR_SUB_RESET_MODE); // TRG ON
        }
        else
        {
            tmr_sub_mode_select(TMR1, TMR_SUB_MODE_DIABLE); // TRG OFF
        }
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
