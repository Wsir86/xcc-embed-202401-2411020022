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

/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */

/* 三种工作模式 */
#define MODE_ON         0u   /* 常亮：上电默认 */
#define MODE_BLINK      1u   /* 闪烁：300ms 亮 / 300ms 灭 */
#define MODE_BREATH     2u   /* 呼吸：软件 PWM 10 级占空比 */

/* 软件 PWM 参数 */
#define BRIGHT_LEVELS   10u  /* 亮度分级数 */
#define REPEAT_PER_LVL  100u /* 每个亮度级重复次数 */
#define DELAY_FACTOR    1500u/* 亮/灭延时系数 */
#define DEBOUNCE_MS     200u /* 按键中断软件消抖时间 */
#define BLINK_MS        300u /* 闪烁亮/灭时长 */
/* USER CODE END EC */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */
/* 本板 LED 低电平点亮：复位(低)=点亮，置位(高)=熄灭 */
#define LED1_ON()   HAL_GPIO_WritePin(LED1_GPIO_Port, LED1_Pin, GPIO_PIN_RESET)
#define LED1_OFF()  HAL_GPIO_WritePin(LED1_GPIO_Port, LED1_Pin, GPIO_PIN_SET)
/* USER CODE END EM */

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */
void delay(uint32_t i);
void Breath_Led(void);
/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define LED1_Pin GPIO_PIN_0
#define LED1_GPIO_Port GPIOF
/* K1 所在列：PE0，上拉输入、EXTI0 下降沿 */
#define KEY_COL_Pin GPIO_PIN_0
#define KEY_COL_GPIO_Port GPIOE

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
