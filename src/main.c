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

    Modbus_Init();

    eMB_AddReadWriteReg(&temp, 1, 1);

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

/* led2 task function */
void led2_task_function(void *pvParameters)
{
    printf("LEd_2 Task Start.\r\n");
    while(1)
    {
        at32_led_toggle(LED2);
        vTaskDelay(100);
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
        vTaskDelay(50);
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
