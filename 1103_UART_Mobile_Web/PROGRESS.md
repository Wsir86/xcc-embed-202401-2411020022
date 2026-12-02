# 实验四：串口上报与手机网页检测 — 工程记录

工程目录：`1103_UART_Mobile_Web`（Eclipse 工程名 `UART_Mobile_Web`，MCU：STM32F407ZET6）。
本工程以寄存器方式配置 USART1，DHT11 单总线时序由 DWT 周期计数完成；上位机网关与网页位于 `host/` 子目录。

## 1. 硬件连接

| 信号 | 引脚 | 说明 |
| --- | --- | --- |
| DHT11 数据 | PC13 | 单总线，方向在固件中切换；外接上拉 |
| USART1_TX | PA9 | 复用 AF7 |
| USART1_RX | PA10 | 复用 AF7 |
| SWD | PA13 / PA14 | 调试下载 |
| 晶振 | PH0 / PH1 | 8MHz HSE |

## 2. 串口与时钟

- USART1 挂 APB2（84MHz），115200 8N1，OVER16，BRR=729（84e6/115200≈729.17）。
- CR1 使能 TE、RE、RXNEIE、UE；接收中断优先级 5。
- 系统主频 168MHz（HSE 8MHz，PLLM=8、PLLN=336、PLLP=2）。
- DWT：使能 TRCENA、清零 CYCCNT、置位 CYCCNTENA，提供微秒级延时与计时。

## 3. 文本行协议（单行 ASCII，逗号分隔，CRLF 结尾）

| 方向 | 报文 | 含义 |
| --- | --- | --- |
| 上行 | `ENV,T=<整数.小数>,H=<整数.小数>,TS=<时间戳>` | 温湿度正常数据 |
| 上行 | `ERR,CODE=DHT11,TS=<时间戳>` | 传感器读取失败 |
| 上行 | `ACK,STATUS=OK|REJECT,TS=<时间戳>` | 校时应答 |
| 下行 | `TIME,YYYY,M,D,HH,MI,SS` | 手机/网页下发校时 |

- 时间戳格式 `YYYY-MM-DDTHH:MM:SS`，前端将 T 替换为空格显示。
- 主循环每 2 秒读一次 DHT11：成功发 ENV（湿度整/小、温度整/小、校验），失败发 ERR。
- 接收中断逐字符组行，遇 LF 置位；主循环用 sscanf 解析 TIME，合法性校验后回 ACK。
- 板上软件日历每秒自增，含闰年与月份天数处理；未校时前占位 2026-01-01 00:00:00。

## 4. 上位机（host/）

- `gateway.py`：串口工作线程（断线每 1 秒重连）、协议解析、样本缓存（历史上限 180）、事件日志、五态判定（7 秒无有效样本判过期）；HTTP 服务 0.0.0.0:8080，提供 `/api/data`、`/api/events`，POST `/api/sync` 返回 202。默认串口 COM5。
- `index.html`：深色科技风离线网页，内联 CSS/JS，手写 canvas 趋势图，响应式，每秒轮询；手机连同一热点即可访问。

## 5. 构建

- 工具链：STM32CubeIDE 2.2.0 自带 GCC 14.3.1，headless 构建（Debug/Release）。
- 编译结果：0 errors, 0 warnings（具体代码量见构建输出 size 报告）。
- Debug/Release 及 elf/o/d 等产物由仓库根 `.gitignore` 忽略，仅提交源码。
