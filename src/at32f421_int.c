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

extern uint8_t rx_byte;
extern uint8_t usart_tx_buffer[PRINT_UART_TX_BUFFER_SIZE];
extern uint8_t usart_tx_counter;
extern uint8_t usart_tx_index;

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

/**
  * @}
  */

/**
  * @}
  */
