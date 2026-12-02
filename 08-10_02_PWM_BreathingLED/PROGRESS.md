# 实验三 PWM 调光与按键控制呼吸灯 实验记录

工程目录：`08-10_02_PWM_BreathingLED`（内部 Eclipse 工程名 PWM_BreathingLED）
环境：STM32CubeIDE 2.2.0 + ARM GCC 14.3 headless 构建 + OpenOCD(CMSIS-DAP) 烧录；不使用 Keil。
芯片：STM32F407ZETX，168MHz（HSE 8MHz，PLLM=8/N=336/P=2）。

## 一、引脚映射

| 功能 | 引脚 | 方向/模式 | 说明 |
|---|---|---|---|
| LED1 | PF0 | 推挽输出、无上下拉、低速、初始高 | **LED 低电平点亮**，初始高即上电熄灭 |
| 按键列 K1 | PE0 | 上拉输入、EXTI0 下降沿 | 按下被拉低产生中断 |
| 矩阵行 ROW0 | PE4 | 推挽输出、初始低 | 拉低选中 K1 所在行 |
| 矩阵行 ROW1/ROW2 | PE5/PE6 | 推挽输出、初始高 | 其余行保持高 |
| 调试接口 | PA13/PA14 | SWD | CMSIS-DAP 下载调试 |

## 二、三种工作模式

| 模式 | 宏 | 触发方式 | 工作现象 |
|---|---|---|---|
| 0 常亮 | MODE_ON | 上电默认 | PF0 输出低电平，LED 稳定点亮 |
| 1 闪烁 | MODE_BLINK | 按一次 K1 | 300ms 亮、300ms 灭，周期约 0.6s |
| 2 呼吸 | MODE_BREATH | 再按 K1 | 软件 PWM 10 级占空比，渐亮渐灭循环 |

按键中断有效后 `mode = (mode + 1) % 3`，三种模式循环。

## 三、核心代码要点

### gpio.c（MX_GPIO_Init）
- 开 GPIOE/GPIOF/GPIOH/GPIOA 时钟。
- PF0 = GPIO_MODE_OUTPUT_PP / NOPULL / SPEED_LOW，初始 GPIO_PIN_SET。
- PE4/PE5/PE6 = GPIO_MODE_OUTPUT_PP；PE4 初始 RESET（选中 K1 行），PE5/PE6 初始 SET。
- PE0 = **GPIO_MODE_IT_FALLING**（HAL 宏无 _EDGE 后缀）/ GPIO_PULLUP。
- `HAL_NVIC_SetPriority(EXTI0_IRQn, 5, 0); HAL_NVIC_EnableIRQ(EXTI0_IRQn);`

### stm32f4xx_it.c
- `EXTI0_IRQHandler` 调用 `HAL_GPIO_EXTI_IRQHandler(KEY_COL_Pin)`，清标志后进入回调。

### main.c
- 全局 `volatile uint8_t mode = MODE_ON;`（中断中修改，故 volatile）。
- `HAL_GPIO_EXTI_Callback`：用 HAL_GetTick 时间戳做 **200ms 非阻塞软件消抖**，确认有效后切换 mode。
- 主循环 `switch(mode)` 调度三模式；闪烁在每个 HAL_Delay 后复查 mode，呼吸函数在内层循环复查 mode，按键切换时可及时退出。

### 软件 PWM（Breath_Led）
- 亮度 10 级 bright=1~10，每级重复 100 次。
- 每次：点亮 `delay(bright×1500)`，熄灭 `delay((10-bright)×1500)`。
- 先 bright 由 1→10 渐亮，再由 10→1 渐灭，循环形成呼吸效果。
- 因 PF0 无定时器 PWM 通道，故用软件空循环延时（`delay`）实现。

## 四、headless 构建命令

```powershell
$idec = "D:\Download1\stm32\STM32CubeIDE_2.2.0\STM32CubeIDE\stm32cubeidec.exe"
& $idec --launcher.suppressErrors -data "$env:TEMP\cube_build_ws" `
  -application org.eclipse.cdt.managedbuilder.core.headlessbuild `
  -import "<工程目录>" -cleanBuild PWM_BreathingLED
```

结果：Debug 与 Release 均 **Build Finished，0 errors, 0 warnings**。
Debug 代码量（arm-none-eabi-size）：text 6756、data 12、bss 1580 字节。

## 五、踩坑记录

1. HAL 下降沿中断宏是 `GPIO_MODE_IT_FALLING`，误写 `GPIO_MODE_IT_FALLING_EDGE` 会报 undeclared。
2. 中断回调里不能用 HAL_Delay 阻塞式消抖（依赖 SysTick），改用 HAL_GetTick 时间戳做 200ms 消抖。
3. 本板 LED 低电平点亮，控制极性与常规高电平点亮相反，宏 LED1_ON 对应 GPIO_PIN_RESET。
4. 呼吸/闪烁耗时较长，需在循环内复查 mode，否则按键后不能及时切换模式。

## 六、实测结论

真实硬件上电默认常亮；每按一次 K1，依次切换闪烁、呼吸，再按回到常亮。消抖可靠、无连跳，呼吸效果平滑，验证了占空比与平均亮度的对应关系。
