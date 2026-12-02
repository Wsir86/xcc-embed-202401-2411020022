/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  *
  * 实验四：USART1 上报 DHT11 温湿度（ENV/ERR），接收 TIME 校时并回 ACK。
  *         USART1 以寄存器方式配置（APB2，BRR=729，115200 8N1）；
  *         DHT11 单总线时序以 DWT 周期计数做微秒级等待；主循环每 2 秒采集。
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
#include <stdio.h>
#include <string.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
/* DHT11 单总线 PC13：方向/电平/读电平 */
#define DHT_SET_OUTPUT()  (GPIOC->MODER = (GPIOC->MODER & ~(3UL<<26)) | (1UL<<26))
#define DHT_SET_INPUT()   (GPIOC->MODER = (GPIOC->MODER & ~(3UL<<26)))
#define DHT_DRIVE_LOW()   (GPIOC->BSRR = (1UL<<(13+16)))
#define DHT_DRIVE_HIGH()  (GPIOC->BSRR = (1UL<<13))
#define DHT_PIN()         (((GPIOC->IDR & (1UL<<13)) != 0u) ? 1u : 0u)
#define DHT_TIMEOUT_US    120u
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
/* 板上软件日历 */
volatile BoardTime btime;
/* 下行命令行缓冲（USART1 接收中断填充） */
volatile char    rxbuf[RX_BUF_SIZE];
volatile uint8_t rx_idx = 0;
volatile uint8_t line_ready = 0;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
static uint8_t is_leap(uint16_t y);
static uint8_t days_in_month(uint16_t y, uint8_t m);
static void btime_second_tick(void);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
/* ============================ DWT 微秒计时 ============================ */
void DWT_Init(void)
{
  CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
  DWT->CYCCNT = 0;
  DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

void dwt_delay_us(uint32_t us)
{
  uint32_t start = DWT->CYCCNT;
  uint32_t cycles = us * (SystemCoreClock / 1000000u);
  while ((DWT->CYCCNT - start) < cycles)
  {
  }
}

uint32_t dwt_micros(void)
{
  return DWT->CYCCNT / (SystemCoreClock / 1000000u);
}

/* ============================ USART1（寄存器） ============================ */
void USART1_RegInit(void)
{
  RCC->APB2ENR |= RCC_APB2ENR_USART1EN;
  (void)RCC->APB2ENR;                              /* 使能后等待一个时钟 */

  USART1->CR1 = 0;
  USART1->CR2 = 0;
  USART1->CR3 = 0;
  USART1->BRR = UART_BAUD_BRR;                     /* 84MHz/115200 ≈ 729 */
  /* 8N1：TE/RE 使能，RXNE 接收中断，UE 使能；CR2 STOP=00 即 1 停止位 */
  USART1->CR1 = USART_CR1_TE | USART_CR1_RE | USART_CR1_RXNEIE | USART_CR1_UE;

  HAL_NVIC_SetPriority(USART1_IRQn, 5, 0);
  HAL_NVIC_EnableIRQ(USART1_IRQn);
}

void uart_putc(char c)
{
  while ((USART1->SR & USART_SR_TXE) == 0u)
  {
  }
  USART1->DR = (uint8_t)c;
}

void uart_puts(const char *s)
{
  while (*s != '\0')
  {
    uart_putc(*s++);
  }
}

void uart_put_uint(uint32_t n)
{
  char buf[10];
  int i = 0;

  if (n == 0u)
  {
    uart_putc('0');
    return;
  }
  while (n != 0u)
  {
    buf[i++] = (char)('0' + (n % 10u));
    n /= 10u;
  }
  while (i > 0)
  {
    uart_putc(buf[--i]);
  }
}

void uart_put_2digit(uint8_t v)
{
  uart_putc((char)('0' + v / 10u));
  uart_putc((char)('0' + v % 10u));
}

/* 时间戳：YYYY-MM-DDTHH:MM:SS（前端将 T 替换为空格显示） */
void uart_put_ts(void)
{
  uart_put_uint(btime.year);
  uart_putc('-');
  uart_put_2digit(btime.month);
  uart_putc('-');
  uart_put_2digit(btime.day);
  uart_putc('T');
  uart_put_2digit(btime.hour);
  uart_putc(':');
  uart_put_2digit(btime.minute);
  uart_putc(':');
  uart_put_2digit(btime.second);
}

/* ============================ 协议报文 ============================ */
/* 正常环境数据：ENV,T=<整数.小数>,H=<整数.小数>,TS=<时间戳> */
void send_env(uint8_t ti, uint8_t tf, uint8_t hi, uint8_t hf)
{
  uart_puts("ENV,T=");
  uart_put_uint(ti);
  uart_putc('.');
  uart_putc((char)('0' + (tf % 10u)));
  uart_puts(",H=");
  uart_put_uint(hi);
  uart_putc('.');
  uart_putc((char)('0' + (hf % 10u)));
  uart_puts(",TS=");
  uart_put_ts();
  uart_puts("\r\n");
}

/* 传感器读取失败：ERR,CODE=DHT11,TS=<时间戳> */
void send_err(void)
{
  uart_puts("ERR,CODE=DHT11,TS=");
  uart_put_ts();
  uart_puts("\r\n");
}

/* 校时应答：ACK,STATUS=OK|REJECT,TS=<时间戳> */
void send_ack(uint8_t ok)
{
  uart_puts("ACK,STATUS=");
  uart_puts(ok != 0u ? "OK" : "REJECT");
  uart_puts(",TS=");
  uart_put_ts();
  uart_puts("\r\n");
}

/* ============================ DHT11 驱动 ============================ */
uint8_t DHT11_Read(uint8_t data[DHT_DATA_BYTES])
{
  uint8_t i, j;
  uint32_t t0;

  /* 1. 起始信号：主机拉低 ≥18ms，再拉高 20~40us */
  DHT_SET_OUTPUT();
  DHT_DRIVE_LOW();
  dwt_delay_us(18000);
  DHT_DRIVE_HIGH();
  dwt_delay_us(30);
  DHT_SET_INPUT();

  /* 2. 等待 DHT 响应：先拉低约 80us，再拉高约 80us */
  t0 = dwt_micros();
  while (DHT_PIN() != 0u)
  {
    if ((dwt_micros() - t0) > DHT_TIMEOUT_US) { return 0; }
  }
  t0 = dwt_micros();
  while (DHT_PIN() == 0u)
  {
    if ((dwt_micros() - t0) > DHT_TIMEOUT_US) { return 0; }
  }
  t0 = dwt_micros();
  while (DHT_PIN() != 0u)
  {
    if ((dwt_micros() - t0) > DHT_TIMEOUT_US) { return 0; }
  }

  /* 3. 读取 40 位（5 字节） */
  for (i = 0; i < DHT_DATA_BYTES; i++)
  {
    uint8_t v = 0;
    for (j = 0; j < 8; j++)
    {
      /* 每位以约 50us 低电平开始，等待其拉高 */
      t0 = dwt_micros();
      while (DHT_PIN() == 0u)
      {
        if ((dwt_micros() - t0) > DHT_TIMEOUT_US) { return 0; }
      }
      /* 高电平 26~28us 为 0、约 70us 为 1；延时 40us 后采样 */
      dwt_delay_us(40);
      v <<= 1;
      if (DHT_PIN() != 0u)
      {
        v |= 1u;
      }
      /* 若为 1，等待本位高电平结束 */
      t0 = dwt_micros();
      while (DHT_PIN() != 0u)
      {
        if ((dwt_micros() - t0) > DHT_TIMEOUT_US) { return 0; }
      }
    }
    data[i] = v;
  }

  /* 4. 校验和：data[0..3] 之和的低 8 位应等于 data[4] */
  if ((uint8_t)(data[0] + data[1] + data[2] + data[3]) != data[4])
  {
    return 0;
  }
  return 1;
}

/* ============================ 日历辅助 ============================ */
static uint8_t is_leap(uint16_t y)
{
  return ((y % 4u == 0u) && (y % 100u != 0u)) || (y % 400u == 0u);
}

static uint8_t days_in_month(uint16_t y, uint8_t m)
{
  static const uint8_t dm[12] = {31,28,31,30,31,30,31,31,30,31,30,31};
  if (m == 2u)
  {
    return (uint8_t)(dm[1] + is_leap(y));
  }
  return dm[m - 1u];
}

static void btime_second_tick(void)
{
  btime.second++;
  if (btime.second >= 60u)
  {
    btime.second = 0;
    btime.minute++;
  }
  if (btime.minute >= 60u)
  {
    btime.minute = 0;
    btime.hour++;
  }
  if (btime.hour >= 24u)
  {
    btime.hour = 0;
    btime.day++;
  }
  if (btime.day > days_in_month(btime.year, btime.month))
  {
    btime.day = 1;
    btime.month++;
    if (btime.month > 12u)
    {
      btime.month = 1;
      btime.year++;
    }
  }
}

/* ============================ 下行命令处理 ============================ */
void handle_rx_line(void)
{
  char tmp[RX_BUF_SIZE];
  int y, mo, d, h, mi, s;
  uint8_t ok = 0;

  __disable_irq();
  strcpy(tmp, (const char *)rxbuf);
  rx_idx = 0;
  line_ready = 0;
  __enable_irq();

  /* 解析 TIME,YYYY,M,D,HH,MI,SS */
  if (sscanf(tmp, "TIME,%d,%d,%d,%d,%d,%d", &y, &mo, &d, &h, &mi, &s) == 6)
  {
    if ((y >= 2020) && (y <= 2099) &&
        (mo >= 1) && (mo <= 12) &&
        (d >= 1) && (d <= days_in_month((uint16_t)y, (uint8_t)mo)) &&
        (h <= 23) && (mi <= 59) && (s <= 59))
    {
      btime.year = (uint16_t)y;
      btime.month = (uint8_t)mo;
      btime.day = (uint8_t)d;
      btime.hour = (uint8_t)h;
      btime.minute = (uint8_t)mi;
      btime.second = (uint8_t)s;
      ok = 1;
    }
  }
  send_ack(ok);
}
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{
  /* USER CODE BEGIN 1 */
  uint32_t last_sample = 0;
  uint32_t last_tick_sec = 0;
  uint8_t dht[DHT_DATA_BYTES];
  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */
  SystemCoreClockUpdate();                          /* 确保 SystemCoreClock=168MHz */
  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  /* USER CODE BEGIN 2 */
  DWT_Init();
  USART1_RegInit();

  /* 初始软件日历（未校时前的占位值） */
  btime.year = 2026;
  btime.month = 1;
  btime.day = 1;
  btime.hour = 0;
  btime.minute = 0;
  btime.second = 0;
  last_tick_sec = dwt_micros() / 1000000u;
  last_sample = dwt_micros() / 1000000u;
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    uint32_t now_sec = dwt_micros() / 1000000u;

    /* 软件日历每秒自增 */
    if (now_sec != last_tick_sec)
    {
      last_tick_sec = now_sec;
      btime_second_tick();
    }

    /* 处理下行 TIME 校时命令并回 ACK */
    if (line_ready != 0u)
    {
      handle_rx_line();
    }

    /* 每 2 秒读取 DHT11：成功发 ENV，失败发 ERR */
    if ((now_sec - last_sample) >= SAMPLE_PERIOD_S)
    {
      last_sample = now_sec;
      if (DHT11_Read(dht) != 0u)
      {
        /* DHT11 顺序：湿度整/小、温度整/小、校验 */
        send_env(dht[2], dht[3], dht[0], dht[1]);
      }
      else
      {
        send_err();
      }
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
/* USART1 接收中断：逐字符组装下行命令行，遇 LF 置位 line_ready */
void USART1_IRQHandler(void)
{
  if ((USART1->SR & USART_SR_RXNE) != 0u)
  {
    char c = (char)(USART1->DR & 0xFFu);
    if (c == '\n')
    {
      if (rx_idx < RX_BUF_SIZE)
      {
        rxbuf[rx_idx] = '\0';
        line_ready = 1;
      }
      else
      {
        rx_idx = 0;                                   /* 溢出保护 */
      }
    }
    else if (c != '\r')
    {
      if (rx_idx < (RX_BUF_SIZE - 1u))
      {
        rxbuf[rx_idx++] = c;
      }
      else
      {
        rx_idx = 0;
      }
    }
  }
  /* 清除溢出错误 ORE，避免后续无法接收 */
  if ((USART1->SR & USART_SR_ORE) != 0u)
  {
    (void)USART1->DR;
    (void)USART1->SR;
  }
}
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
