/*
 *  Modbus Library
 *
 *  Created on: Oct 30, 2019
 *
 *  Author: Coskun ERGAN
 */

#include "lib_modbus.h"

#include "..\modbus\include\mbconfig.h"
#include "modbus\include\mb.h"
#include "modbus\include\mbport.h"
#include "modbus\rtu\mbrtu.h"

#if MB_FUNC_OTHER_REP_SLAVEID_ENABLED > 0
uint8_t ucSlaveID[16] = {0};
#endif

uint8_t SleepAbortWhileTransmit = MB_FALSE;

uint16_t *usRegInputBuf[REG_INPUT_NREGS + 1];
uint16_t *usRegHoldingBuf[REG_HOLDING_NREGS + 1];

extern bool ext_board;

/*********************************************************/
/*********************************************************/
/*********************************************************/
eMBErrorCode eMBRegInputCB(uint8_t *pucRegBuffer, uint16_t usAddress, uint16_t usNRegs)
{
    eMBErrorCode    eStatus = MB_ENOERR;
    uint16_t iRegIndex;

    if((usAddress >= REG_INPUT_START) && (usAddress + usNRegs <= REG_INPUT_START + REG_INPUT_NREGS))
    {
        iRegIndex = (uint16_t)(usAddress - REG_INPUT_START);
        while(usNRegs > 0)
        {
            if(usRegInputBuf[iRegIndex])
            {
                *pucRegBuffer++ = (uint8_t)(*usRegInputBuf[iRegIndex] >> 8);
                *pucRegBuffer++ = (uint8_t)(*usRegInputBuf[iRegIndex] & 0xFF);
            }
            else
            {
                *pucRegBuffer++ = 0;
                *pucRegBuffer++ = 0;
                //eStatus = MB_ENOREG;
            }
            iRegIndex++;
            usNRegs--;
        }
    }
    else
    {
        eStatus = MB_ENOREG;
    }

    return eStatus;
}
/*********************************************************/
eMBErrorCode eMBRegHoldingCB(uint8_t *pucRegBuffer, uint16_t usAddress, uint16_t usNRegs, eMBRegisterMode eMode)
{
    eMBErrorCode eStatus = MB_ENOERR;
    uint16_t temp;
    uint16_t iRegIndex;

    if((usAddress >= REG_HOLDING_START) && (usAddress /*+ usNRegs*/ <= REG_HOLDING_START + REG_HOLDING_NREGS))
    {
        iRegIndex = (uint16_t)(usAddress - REG_HOLDING_START);
        switch(eMode)
        {
            case MB_REG_READ:
                //osKernelLock();
                while(usNRegs > 0)
                {
                    if(usRegHoldingBuf[iRegIndex])
                    {
                        *pucRegBuffer++ = (uint8_t)(*usRegHoldingBuf[iRegIndex] >> 8);
                        *pucRegBuffer++ = (uint8_t)(*usRegHoldingBuf[iRegIndex] & 0xFF);
                    }
                    else
                    {
                        *pucRegBuffer++ = 0;
                        *pucRegBuffer++ = 0;
                        //eStatus = MB_ENOREG;
                    }
                    iRegIndex++;
                    usNRegs--;
                }
                //osKernelUnlock();
                break;

            case MB_REG_WRITE:
                //osKernelLock();
                while(usNRegs > 0)
                {
                    if((usRegHoldingBuf[iRegIndex]) && (iRegIndex != REG_HOLDING_NREGS - 1))
                    {
                        *usRegHoldingBuf[iRegIndex] = *pucRegBuffer++ << 8;
                        *usRegHoldingBuf[iRegIndex] |= *pucRegBuffer++;
                    }
                    else
                    {
                        //eStatus = MB_ENOREG;
                        //--------------------------
                        if(iRegIndex == REG_HOLDING_NREGS - 1)
                        {
                            while(usNRegs > 0)
                            {
                                temp = (*pucRegBuffer++ << 8);
                                temp |= *pucRegBuffer++;
                                usRegHoldingBuf[iRegIndex] = (uint16_t *)(uintptr_t) temp;
                                iRegIndex--;
                                usNRegs--;
                            }
                            usNRegs = 1;
                        }
                        //--------------------------
                    }
                    iRegIndex++;
                    usNRegs--;
                }
                //osKernelUnlock();
                break;
        }
    }
    else
    {
        eStatus = MB_ENOREG;
    }
    return eStatus;
}
/*********************************************************/
//eMBErrorCode eMBRegCoilsCB(uint8_t *pucRegBuffer, uint16_t usAddress, uint16_t usNCoils, eMBRegisterMode eMode)
//{
//    return MB_ENOREG;
//}
///*********************************************************/
//eMBErrorCode eMBRegDiscreteCB(uint8_t *pucRegBuffer, uint16_t usAddress, uint16_t usNDiscrete)
//{
//    return MB_ENOREG;
//}
/*********************************************************/
eMBErrorCode eMB_AddReadOnlyReg(void *pucRegBuffer, uint16_t usAddress, uint16_t usNRegs)
{
    eMBErrorCode  eStatus = MB_ENOERR;
    uint16_t  iRegIndex;
    uint16_t *RegPtr = pucRegBuffer;

    if(!pucRegBuffer)
    {
        eStatus = MB_EINVAL;
    }
    else if((usAddress >= REG_INPUT_START) && (usAddress + usNRegs <= REG_INPUT_START + REG_INPUT_NREGS))
    {
        iRegIndex = (uint16_t)(usAddress - REG_INPUT_START + 1);
        //osKernelLock();
        while(usNRegs > 0)
        {
            usRegInputBuf[iRegIndex] =	RegPtr++;
            iRegIndex++;
            usNRegs--;
        }
        //osKernelUnlock();
    }
    else
    {
        eStatus = MB_ENOREG;
    }

    return eStatus;
}

/*********************************************************/
eMBErrorCode eMB_AddReadWriteReg(void *pucRegBuffer, uint16_t usAddress, uint16_t usNRegs)
{
    eMBErrorCode  eStatus = MB_ENOERR;
    uint16_t  iRegIndex;
    uint16_t *RegPtr = pucRegBuffer;

    if(!pucRegBuffer)
    {
        eStatus = MB_EINVAL;
    }
    else if((usAddress >= REG_HOLDING_START) && (usAddress + usNRegs <= REG_HOLDING_START + REG_HOLDING_NREGS))
    {
        iRegIndex = (uint16_t)(usAddress - REG_HOLDING_START + 1);
        //osKernelLock();
        while(usNRegs > 0)
        {
            usRegHoldingBuf[iRegIndex] =	RegPtr++;
            iRegIndex++;
            usNRegs--;
        }
        //osKernelUnlock();
    }
    else
    {
        eStatus = MB_ENOREG;
    }

    return eStatus;
}
/*********************************************************/
//eMBErrorCode eMB_DeleteRegister(uint16_t usAddress, uint16_t usNRegs)
//{
//    eMBErrorCode    eStatus = MB_ENOERR;
//    uint16_t iRegIndex;

//    if((usAddress >= REG_INPUT_START) && (usAddress + usNRegs <= REG_INPUT_START + REG_INPUT_NREGS))
//    {
//        iRegIndex = (uint16_t)(usAddress - REG_INPUT_START);
//        //osKernelLock();
//        while(usNRegs > 0)
//        {
//            usRegInputBuf[iRegIndex] =	0;
//            iRegIndex++;
//            usNRegs--;
//        }
//        //osKernelUnlock();
//    }
//    else
//    {
//        eStatus = MB_ENOREG;
//    }

//    return eStatus;
//}
/*********************************************************/
void Modbus_Init(void)
{
    uint8_t adr = 255;
    if(gpio_input_data_bit_read(GPIOA, GPIO_PINS_13))
    {
        if(gpio_input_data_bit_read(GPIOA, GPIO_PINS_13))
        {
            if(gpio_input_data_bit_read(GPIOA, GPIO_PINS_13))
            {
                adr = 1;
            }
        }
    }
    else if(!gpio_input_data_bit_read(GPIOA, GPIO_PINS_13))
    {
        if(!gpio_input_data_bit_read(GPIOA, GPIO_PINS_13))
        {
            if(!gpio_input_data_bit_read(GPIOA, GPIO_PINS_13))
            {
                if(ext_board)
                {
                    adr = 3;
                }
                else
                {
                    adr = 2;
                }
            }
        }
    }
    if(adr == 255)
    {
        /* Can not initialize. Add error handling code here. */
        while(1);
    }
    if(MB_ENOERR != eMBInit(MB_RTU, adr, 1, BAUD_CORRECTION(9600), MB_PAR_EVEN))
    {
        /* Can not initialize. Add error handling code here. */
        while(1);
    }
    else
    {
#if MB_FUNC_OTHER_REP_SLAVEID_ENABLED > 0
        if(MB_ENOERR != eMBSetSlaveID(ucModelNo, MB_TRUE, ucSlaveID, sizeof(ucSlaveID)))
        {
            /* Can not set slave id. Check arguments */
            while(1);
        }
        else
#endif
            if(MB_ENOERR != eMBEnable())
            {
                /* Enable failed. */
                while(1);
            }
    }
}
/*********************************************************/
bool Modbus_Procces(void)
{
    return (eMBPoll() == MB_EXECUTED) ? true : false;
}
/*********************************************************/
void Ms_Tick_Modbus(void)
{
    vMBPortTimersTick();
}
/*********************************************************/
/*********************************************************/
/*********************************************************/
