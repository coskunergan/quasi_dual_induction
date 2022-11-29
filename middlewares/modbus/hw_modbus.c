/*
*  Modbus Library
*
*  Created on: Oct 30, 2019
*
*  Author: Coskun ERGAN
*/

#include "at32f421.h"
#include "at32f421_board.h"
#include "lib_modbus.h"

#include "modbus\include\mb.h"
#include "modbus\include\mbport.h"

extern uint8_t rx_byte;
extern uint8_t usart_tx_buffer[PRINT_UART_TX_BUFFER_SIZE];
extern uint8_t usart_tx_counter;
extern uint8_t usart_tx_index;

/*********************************************************/
void Modbus_Hw_SendByte(uint8_t byte)
{
    if(usart_tx_index == usart_tx_counter)
    {
        usart_tx_buffer[usart_tx_index++] = byte;
        usart_interrupt_enable(PRINT_UART, USART_TDBE_INT, TRUE);
    }
    else
    {
        usart_tx_buffer[usart_tx_index++] = byte;
    }
    if(usart_tx_index == PRINT_UART_TX_BUFFER_SIZE)
    {
        usart_tx_index = 0;
    }
}
/*********************************************************/
uint8_t Modbus_Hw_GetByte(void)
{
    return rx_byte;
}
/*********************************************************/
void Modbus_Hw_Init(uint8_t port, uint32_t baudrate, uint8_t databit, uint8_t parity)
{
    // settings in to uart_print_init.
}
/*********************************************************/
void Modbus_Hw_Rx_State(uint8_t state)
{
    if(state == MB_TRUE)
    {
    }
    else
    {
    }
}
/*********************************************************/
void Modbus_Hw_Tx_State(uint8_t state)
{
    if(state == MB_TRUE)
    {
        usart_interrupt_enable(PRINT_UART, USART_TDBE_INT, TRUE);
    }
    else
    {
    }
}
/*********************************************************/
void Modbus_Hw_Disable(void)
{
    __NOP();
}
/*********************************************************/
/*********************************************************/
/*********************************************************/

