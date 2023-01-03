/*
 * FreeModbus Libary: Coskun ERGAN LPOS STM32 Application
 * Copyright (C) 2010 Christian Walter <cwalter@embedded-solutions.at>
 *
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *   notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *   notice, this list of conditions and the following disclaimer in the
 *   documentation and/or other materials provided with the distribution.
 * 3. The name of the author may not be used to endorse or promote products
 *   derived from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE AUTHOR ``AS IS'' AND ANY EXPRESS OR
 * IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
 * IF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
 * IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY DIRECT, INDIRECT,
 * INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT
 * NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 * DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 * THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
 * THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *
 * File: $Id$
 */

/* ----------------------- System includes ----------------------------------*/

/* ----------------------- Modbus includes ----------------------------------*/
#include "..\port\port.h"
#include "..\modbus\include\mb.h"
#include "..\modbus\include\mbport.h"

/* ----------------------- Defines ------------------------------------------*/
//static struct tc_module tc2_instance;

uint32_t MB_Timer_Count;
uint32_t MB_Timer_Period;
static bool Timer_Enable_Flag;

/* ----------------------- Static variables ---------------------------------*/

/******************************************************************/
void vMBPortTimersTick(void)
{
    uint8_t bTaskWoken = MB_FALSE;

    if(MB_Timer_Count)
    {
        if(--MB_Timer_Count == 0)
        {
            bTaskWoken = pxMBPortCBTimerExpired();

            if(bTaskWoken == MB_TRUE)
            {
                //msg.data = eMODBUS_TASKWOKEN;
            }
        }
    }
}
/******************************************************************/
uint8_t xMBPortTimersInit(uint16_t usTim1Timerout50us)
{
    MB_Timer_Count = 0;
    MB_Timer_Period = usTim1Timerout50us >= 40 ? usTim1Timerout50us / 20 : 2;
    return MB_TRUE;
}

void vMBPortTimersEnable()
{
    Timer_Enable_Flag = MB_TRUE;
    MB_Timer_Count = MB_Timer_Period;
}

void vMBPortTimersDisable()
{
    Timer_Enable_Flag = MB_FALSE;
    MB_Timer_Count = 0;
}

void vMBPortTimerClose(void)
{
    Timer_Enable_Flag = MB_FALSE;
    MB_Timer_Count = 0;
}

void vMBPortTimersDelay(uint16_t usTimeOutMS)
{

}

