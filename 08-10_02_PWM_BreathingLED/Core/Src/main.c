/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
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
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
/* 当前工作模式：在 EXTI 中断中修改，故用 volatile；上电默认常亮 */
volatile uint8_t mode = MODE_ON;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
/**
  * @brief  粗略软件延时
  * @param  i: 循环次数；主频 168MHz 时 24000000 约等于 1 秒
  */
void delay(uint32_t i)
{
  while (i--)
  {
  }
}

/**
  * @brief  软件 PWM 呼吸灯：10 级亮度，先 1→10 渐亮再 10→1 渐灭。
  *         每级重复 100 次，点亮延时 bright×1500、熄灭延时 (10-bright)×1500。
  *         循环内检测 mode，按键切换到其他模式时立即退出。
  * @retval None
  */
void Breath_Led(void)
{
  uint8_t bright;
  uint16_t rep;

  /* 渐亮：bright 由 1 递增到 10 */
  for (bright = 1; bright <= BRIGHT_LEVELS; bright++)
  {
    for (rep = 0; rep < REPEAT_PER_LVL; rep++)
    {
      if (mode != MODE_BREATH)
      {
        return;
      }
      LED1_ON();
      delay(bright * DELAY_FACTOR);
      LED1_OFF();
      delay((BRIGHT_LEVELS - bright) * DELAY_FACTOR);
    }
  }

  /* 渐灭：bright 由 10 递减到 1 */
  for (bright = BRIGHT_LEVELS; bright >= 1; bright--)
  {
    for (rep = 0; rep < REPEAT_PER_LVL; rep++)
    {
      if (mode != MODE_BREATH)
      {
        return;
      }
      LED1_ON();
      delay(bright * DELAY_FACTOR);
      LED1_OFF();
      delay((BRIGHT_LEVELS - bright) * DELAY_FACTOR);
    }
  }
}

/**
  * @brief  EXTI 线中断回调：K1 有效按下后切换到下一种模式。
  *         用 HAL 时间戳做 200ms 非阻塞软件消抖，避免抖动连跳。
  * @param  GPIO_Pin: 触发中断的引脚
  * @retval None
  */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
  static uint32_t last_tick = 0;
  uint32_t now = HAL_GetTick();

  if (GPIO_Pin != KEY_COL_Pin)
  {
    return;
  }
  if ((now - last_tick) < DEBOUNCE_MS)
  {
    return;                                  /* 200ms 内的抖动，忽略 */
  }
  last_tick = now;
  mode = (mode + 1u) % 3u;                   /* 0→1→2→0 三种模式循环 */
}
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  /* USER CODE BEGIN 2 */

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    switch (mode)
    {
      case MODE_ON:                          /* 常亮：PF0 输出低电平，LED 稳定点亮 */
        LED1_ON();
        break;

      case MODE_BLINK:                       /* 闪烁：300ms 亮、300ms 灭，周期约 0.6s */
        LED1_ON();
        HAL_Delay(BLINK_MS);
        if (mode != MODE_BLINK)              /* 亮灯期间若已切换模式，及时退出 */
        {
          LED1_OFF();
          break;
        }
        LED1_OFF();
        HAL_Delay(BLINK_MS);
        break;

      case MODE_BREATH:                      /* 呼吸：软件 PWM 控制亮度渐亮渐灭 */
        Breath_Led();
        break;

      default:
        mode = MODE_ON;
        break;
    }
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 8;
  RCC_OscInitStruct.PLL.PLLN = 336;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 4;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
