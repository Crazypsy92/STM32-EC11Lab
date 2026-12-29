# STM32-EC11Test — EC11 旋转编码器多模式中断/定时器测试

基于 STM32F103C8T6 + LL 库 + CMake/Ninja 的裸机工程，用同一只 EC11 旋转编码器对比
四种常见计数/触发方式，并通过 SSD1306 OLED（128×64）实时显示计数与诊断信息。
KEY1 切换模式，KEY2 或 EC11 按压开关清零计数。

## 硬件接线

接线沿用同级 Modbus 工程（`Agreement/ModbusLab`）的 OLED/按键引脚，
以及 `External_peripherals/OELD/oled_encoder` 的 EC11 引脚（`PA6/PA7`）。
如果你的 EC11 实际接在 LL/Interrupt 例程的 `PB6/PB7`，构建时加
`-DEC11_PIN_SET=PB6_PB7` 即可切换（模式 3 会使用 TIM4）。

| 模块 | 信号 | STM32 引脚 | 说明 |
|---|---|---|---|
| OLED SSD1306 (0x3C) | SCL | `PB10` | 默认软件 I2C，也可 `-DBSP_I2C_BACKEND=HARD` 用 I2C2 |
| OLED SSD1306 (0x3C) | SDA | `PB11` | 同上，与 SCL 同一总线 |
| EC11 旋转编码器 | A 相 | `PA6` | 内部上拉；对应 EXTI6 / TIM3_CH1（可切 PB6） |
| EC11 旋转编码器 | B 相 | `PA7` | 内部上拉；对应 EXTI7 / TIM3_CH2（可切 PB7） |
| EC11 旋转编码器 | 公共端 C | `GND` | A/B 对地闭合 |
| 按键 KEY1 | 模式切换 | `PB12` | 低电平按下，内部上拉 |
| EC11 按压开关 | 计数清零 | `PB13` | 开关一端接 PB13、一端接 GND；内部上拉，单击清零 |
| 按键 KEY2 | 计数清零 | `PB14` | 低电平按下，内部上拉；与 EC11 按压开关同功能 |
| 板载 LED | 状态指示 | `PC13` | 低电平点亮（当前测试界面未使用） |
| SWD 调试 | SWDIO/SWCLK | `PA13`/`PA14` | 工程保留 SW-DP，仅关闭 JTAG |

> EC11 按压开关按 `oled_encoder` 例程接在 PB13；如果你的编码器按键接到其他引脚，修改
> `Core/Inc/main.h` 中的 `ec11_key_Pin` / `ec11_key_GPIO_Port` 即可。
> EC11 的 A/B 相请按表中顺序接入，公共端接 GND；若编码器模块板载了上拉电阻也可正常工作。

## 四种模式

KEY1 单击按 1 → 2 → 3 → 4 → 1 循环切换，切换时会关闭旧模式的 EXTI/TIM 中断并清零统计。

| # | 标题 | 触发/计数方式 | 大字主看 | 小字辅助 | 怎么看 |
|---|---|---|---|---|---|
| 1 | `1/4 EXTI A-FALL` | `PA6` 下降沿 EXTI，中断内读 B 相判向；6 ms 非阻塞消抖 | `CNT`（有效格数，每格 ±1） | `IRQ` / `REJ` | 慢转一格看 `CNT` ±1；`CNT≈IRQ-REJ`，`REJ` 是抖动被过滤的次数 |
| 2 | `2/4 EXTI AB-4X` | `PA6`/`PA7` 双边沿 EXTI + 四倍频正交状态机 | `RAW`（每格 ±4） | `CNT` / `REJ` | 转一格 `RAW` 约 ±4、`CNT` ±1；`REJ` 是非法跳变次数 |
| 3 | `3/4 TIM3 ENCODER` | TIM3 硬件编码器接口 X4，无中断，主循环轮询累计 | `RAW`（每格 ±4） | `CNT` / `NO IRQ` | 转一格 `RAW` 约 ±4、`CNT` ±1；没有任何边沿中断参与 |
| 4 | `4/4 TIM2 POLL1MS` | TIM2 每 1 ms 中断采样 A/B + 四倍频状态机 | `RAW`（每格 ±4） | `CNT` / `REJ` | 转一格 `RAW` 约 ±4、`CNT` ±1；对比 1 ms 采样与边沿中断的差异 |

方向约定：**A 相超前 B 相为正（CW）**，即 A 下降沿时 B=1。模式 1 的判向与模式 2/4 的
状态表按此约定对齐，模式 3 的 TIM3（或 TIM4）在 A→CH1、B→CH2 接线下也按同一方向计数。
若物理旋转方向与期望相反，可交换 A/B 接线或统一修改各模式的取反逻辑。

## OLED 界面

界面只保留 4 个信息层：8×16 模式标题、8×16 主参数大字、6×8 方向/AB、6×8 当前模式的辅助参数。

模式 1（大字看 `CNT`）：

```text
1/4 EXTI A-FALL      <- 模式标题
CNT:+0000000123      <- 大字主参数：有效格数
DIR:CW AB:11         <- 最近方向 / 当前 AB 电平
IRQ:125 REJ:3        <- 辅助：中断次数 / 被消抖丢弃次数
K1:NEXT K2/EC11:CLR  <- KEY1 切模式，KEY2 或 EC11 按压开关清零
```

模式 2/3/4（大字看 `RAW`）：

```text
2/4 EXTI AB-4X       <- 模式标题（模式 3 显示 3/4 TIM3 ENCODER）
RAW:+0000000492      <- 大字主参数：4 倍频原始计数
DIR:CW AB:11
CNT:+123 REJ:0       <- 辅助：换算格数 / 非法跳变（模式 3 为 CNT:+123 NO IRQ）
K1:NEXT K2/EC11:CLR
```

测试建议：

- 模式 1：主要看 `CNT`；`IRQ` 与 `REJ` 用来观察机械抖动被消抖窗口处理的情况。
- 模式 2：主要看 `RAW` 与 `CNT` 是否满足 4:1，`REJ` 是否保持很小。
- 模式 3：主要看 `RAW` 是否同样每格 ±4，并确认 `NO IRQ`（不依赖边沿中断）。
- 模式 4：主要看 `RAW` 与 `CNT`；极快旋转时若 1 ms 采样漏边沿，可对比模式 2/3 的计数。
- 清零（KEY2 或 EC11 按压开关）会同时重置 `CNT/RAW/IRQ/REJ`，并重新同步当前 A/B 状态。

## 构建与烧录

```bash
# 需要 arm-none-eabi-gcc、cmake、ninja
cmake --preset Debug
cmake --build --preset Debug

# 可选：改用硬件 I2C2 400 kHz 刷新 OLED（默认软件 I2C 100 kHz）
cmake --preset Debug -DBSP_I2C_BACKEND=HARD
cmake --build --preset Debug

# 可选：EC11 接在 PB6/PB7 时（默认 PA6/PA7）
cmake --preset Debug -DEC11_PIN_SET=PB6_PB7
cmake --build --preset Debug

# ST-Link 烧录示例
openocd -f interface/stlink.cfg -f target/stm32f1x.cfg \
  -c "program build/Debug/STM32-EC11Test.elf verify reset exit"
```

产物：`build/Debug/STM32-EC11Test.elf`（Release 构建用 `--preset Release`）。

本工程当前 Debug 资源占用：FLASH 24,552 B（37.46%），RAM 3,432 B（16.76%）。

## 目录结构

```text
Core/                启动、系统时钟、GPIO、中断向量与主循环
BSP/Inc, BSP/Src/
  ec11.h/.c          四种 EC11 模式、EXTI/TIM2 中断入口、TIM3/TIM4 初始化
  app_encoder_test.* OLED 简化界面、KEY1/KEY2/EC11 按键交互、按变化刷新
  key_port.*         KEY1(PB12)/EC11 按压(PB13)/KEY2(PB14) MultiButton 适配
  multi_button.*     裸机按键状态机
  oled*.*            SSD1306 显存驱动与移植层
  bsp_i2c.* / i2c_*.* 软件/硬件 I2C 总线
  delay.*            SysTick 1 ms 心跳 + DWT 微秒计时
Drivers/              CMSIS、STM32F1 LL（含 stm32f1xx_ll_tim）
cmake/                工具链与 CubeMX 源文件列表
```

## 实现说明

- 所有中断入口在 `Core/Src/stm32f1xx_it.c`：`EXTI9_5_IRQHandler` 和 `TIM2_IRQHandler`。
- `PA6/PA7`（或 `PB6/PB7`）通过 AFIO 映射到 `EXTI6/EXTI7`，共享 `EXTI9_5_IRQn`；
  模式 1 只使能 EXTI6，模式 2 同时使能 EXTI6/EXTI7。
- 模式 1 的 6 ms 消抖通过 `GetTick_ms()` 时间戳实现，**不在中断内阻塞延时**（LL 例程里
  `Public.ms(20)` 的阻塞写法会占住中断 20 ms，本工程改为非阻塞窗口）。
- 模式 3 使用 TIM3（PB6_PB7 构建为 TIM4）编码器接口 X4 + 输入滤波 `FDIV32_N8`，
  计数器 16 位，主循环每次读增量后清零并累加到 32 位 `s_raw`，避免 16 位溢出。
- 模式 4 使用 TIM2：PSC=71、ARR=999（72 MHz → 1 kHz 更新中断）。
- OLED 刷新采用“快照变化才整屏刷新”，无变化时不占用 I2C；软件 I2C 整屏约 90 ms，
  连续旋转时界面约 10 Hz 更新，计数仍在中断中实时累计。
- EC11 按压开关（PB13）与 KEY2（PB14）都接到清除计数逻辑，内部上拉、低电平有效。
- 本工程不包含 Modbus、USART2、AT24xx 代码，仅保留 OLED/按键/时基等板级驱动。
