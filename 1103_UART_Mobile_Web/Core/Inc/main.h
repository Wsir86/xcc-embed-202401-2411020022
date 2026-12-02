/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32f4xx_hal.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */
/* 板上软件日历（由 TIME 校时设置，之后每秒自增） */
typedef struct
{
  uint16_t year;
  uint8_t  month;
  uint8_t  day;
  uint8_t  hour;
  uint8_t  minute;
  uint8_t  second;
} BoardTime;
/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */
#define UART_BAUD_BRR     729u    /* APB2 84MHz / 115200 ≈ 729，OVER16 */
#define SAMPLE_PERIOD_S   2u      /* 采集周期 2 秒 */
#define RX_BUF_SIZE       48u     /* 下行命令行缓冲 */
#define DHT_DATA_BYTES    5u      /* DHT11 一次 5 字节 */
/* USER CODE END EC */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */

/* USER CODE END EM */

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */
/* DWT 微秒计时 */
void DWT_Init(void);
void dwt_delay_us(uint32_t us);
uint32_t dwt_micros(void);
/* USART1（寄存器方式） */
void USART1_RegInit(void);
void uart_putc(char c);
void uart_puts(const char *s);
void uart_put_uint(uint32_t n);
void uart_put_2digit(uint8_t v);
void uart_put_ts(void);
void send_env(uint8_t ti, uint8_t tf, uint8_t hi, uint8_t hf);
void send_err(void);
void send_ack(uint8_t ok);
/* DHT11 */
uint8_t DHT11_Read(uint8_t data[DHT_DATA_BYTES]);
/* 下行命令处理 */
void handle_rx_line(void);
/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
/* DHT11 单总线：PC13 */
#define DHT11_Pin GPIO_PIN_13
#define DHT11_GPIO_Port GPIOC
/* USART1：TX=PA9、RX=PA10，复用 AF7 */
#define USART_TX_Pin GPIO_PIN_9
#define USART_TX_GPIO_Port GPIOA
#define USART_RX_Pin GPIO_PIN_10
#define USART_RX_GPIO_Port GPIOA

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
