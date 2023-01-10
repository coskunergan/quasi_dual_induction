/**
  **************************************************************************
  * @file     at32f421_board.h
  * @version  v2.0.8
  * @date     2022-08-16
  * @brief    header file for at-start board. set of firmware functions to
  *           manage leds and push-button. initialize delay function.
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

#ifndef __AT32F421_BOARD_H
#define __AT32F421_BOARD_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stdio.h"
#include "at32f421.h"
#include "at32f421_int.h"

#define ADC_VREF                         (3.3)
#define ADC_TEMP_BASE                    (1.26)
#define ADC_TEMP_SLOPE                   (-0.00423)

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

/** @addtogroup AT32F421_board
  * @{
  */

/** @addtogroup BOARD
  * @{
  */

/** @defgroup BOARD_pins_definition
  * @{
  */

/**
  * this header include define support list:
  * 1. at-start-f421 v1.x boards
  * if define AT_START_F421_V1, the header file support at-start-f421 v1.x board
  */

#if !defined (AT_START_F421_V1)
#error "please select first the board at-start device used in your application (in at32f421_board.h file)"
#endif

/******************** define led ********************/
typedef enum
{
    LED2                                   = 0,
    LED3                                   = 1,
    LED4                                   = 2
} led_type;

#define LED_NUM                          3

#if defined (AT_START_F421_V1)
#define LED2_PIN                         GPIO_PINS_0
#define LED2_GPIO                        GPIOA
#define LED2_GPIO_CRM_CLK                CRM_GPIOA_PERIPH_CLOCK

#define LED3_PIN                         GPIO_PINS_13
#define LED3_GPIO                        GPIOA
#define LED3_GPIO_CRM_CLK                CRM_GPIOA_PERIPH_CLOCK

#define LED4_PIN                         GPIO_PINS_11
#define LED4_GPIO                        GPIOB
#define LED4_GPIO_CRM_CLK                CRM_GPIOB_PERIPH_CLOCK
#endif

/**************** define print uart ******************/
#define PRINT_UART                       USART2
#define PRINT_UART_CRM_CLK               CRM_USART2_PERIPH_CLOCK
#define PRINT_UART_TX_PIN                GPIO_PINS_14
#define PRINT_UART_TX_GPIO               GPIOA
#define PRINT_UART_TX_GPIO_CRM_CLK       CRM_GPIOA_PERIPH_CLOCK
#define PRINT_UART_TX_PIN_SOURCE         GPIO_PINS_SOURCE14
#define PRINT_UART_TX_PIN_MUX_NUM        GPIO_MUX_1
#define PRINT_UART_IRQN                  USART2_IRQn
#define PRINT_UART_TX_BUFFER_SIZE        128

#define PRINT_UART_RX_PIN                GPIO_PINS_15
#define PRINT_UART_RX_GPIO               GPIOA
#define PRINT_UART_RX_GPIO_CRM_CLK       CRM_GPIOA_PERIPH_CLOCK
#define PRINT_UART_RX_PIN_SOURCE         GPIO_PINS_SOURCE15
#define PRINT_UART_RX_PIN_MUX_NUM        GPIO_MUX_1

/******************* define button *******************/
typedef enum
{
    USER_BUTTON                            = 0,
    NO_BUTTON                              = 1
} button_type;

#define USER_BUTTON_PIN                  GPIO_PINS_2
#define USER_BUTTON_PORT                 GPIOA
#define USER_BUTTON_CRM_CLK              CRM_GPIOA_PERIPH_CLOCK

/**
  * @}
  */

/** @defgroup BOARD_exported_functions
  * @{
  */

/******************** functions ********************/
void at32_board_init(void);

/* led operation function */
void at32_led_init(led_type led);
void at32_led_on(led_type led);
void at32_led_off(led_type led);
void at32_led_toggle(led_type led);

/* button operation function */
void at32_button_init(void);
button_type at32_button_press(void);
uint8_t at32_button_state(void);

/* delay function */
void delay_init(void);
void delay_us(uint32_t nus);
void delay_ms(uint16_t nms);
void delay_sec(uint16_t sec);

/* printf uart init function */
void uart_print_init(uint32_t baudrate);
int _write(int fd, char *pbuffer, int size);

/**
  * @}
  */

/**
  * @}
  */

/**
  * @}
  */

#ifdef __cplusplus
}
#endif

#endif

