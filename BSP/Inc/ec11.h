/**
 * @file ec11.h
 * @brief EC11 旋转编码器多模式测试驱动
 * @details 默认 A=PA6、B=PA7（内部上拉，公共端接 GND）。
 *          提供四种计数方式，可在运行期由 EC11_SetMode() 切换：
 *            1) EXTI A 相下降沿 + B 相电平判向（软件消抖）
 *            2) EXTI A/B 双边沿 + 四倍频状态机
 *            3) 硬件定时器编码器接口（X4，无中断；默认 TIM3，PB6_PB7 时为 TIM4）
 *            4) TIM2 1 ms 周期中断采样 A/B + 四倍频状态机
 */
#ifndef __EC11_H__
#define __EC11_H__

#include "main.h"
#include <stdint.h>

/* ===================== 板级接线 =====================
 * 默认 PA6/PA7（沿用 oled_encoder 工程的 TIM3_CH1/TIM3_CH2 接线）。
 * 在 CMake 中传 -DEC11_PIN_SET=PB6_PB7 可切换到 LL/Interrupt 例程的
 * PB6/PB7（TIM4_CH1/TIM4_CH2）接线。
 */
#ifndef EC11_PINS_PA6_PA7
#define EC11_PINS_PA6_PA7       1
#endif

#if EC11_PINS_PA6_PA7
#define EC11_A_PIN              LL_GPIO_PIN_6
#define EC11_A_PORT             GPIOA
#define EC11_B_PIN              LL_GPIO_PIN_7
#define EC11_B_PORT             GPIOA
#define EC11_GPIO_PORT          GPIOA
#define EC11_GPIO_CLK           LL_APB2_GRP1_PERIPH_GPIOA
#define EC11_EXTI_PORT          LL_GPIO_AF_EXTI_PORTA
#define EC11_TIM                TIM3
#define EC11_TIM_CLK            LL_APB1_GRP1_PERIPH_TIM3
#define EC11_TIM_NAME           "TIM3"
#else
#define EC11_A_PIN              LL_GPIO_PIN_6
#define EC11_A_PORT             GPIOB
#define EC11_B_PIN              LL_GPIO_PIN_7
#define EC11_B_PORT             GPIOB
#define EC11_GPIO_PORT          GPIOB
#define EC11_GPIO_CLK           LL_APB2_GRP1_PERIPH_GPIOB
#define EC11_EXTI_PORT          LL_GPIO_AF_EXTI_PORTB
#define EC11_TIM                TIM4
#define EC11_TIM_CLK            LL_APB1_GRP1_PERIPH_TIM4
#define EC11_TIM_NAME           "TIM4"
#endif

/* A 相下降沿模式的软件消抖窗口（ms） */
#define EC11_DEBOUNCE_MS        6U

/* EXTI 线（A 相 -> EXTI6，B 相 -> EXTI7） */
#define EC11_EXTI_LINE_A        LL_EXTI_LINE_6
#define EC11_EXTI_LINE_B        LL_EXTI_LINE_7
#define EC11_EXTI_LINES         (EC11_EXTI_LINE_A | EC11_EXTI_LINE_B)

typedef enum {
    EC11_MODE_EXTI_A_FALL = 0,  /**< A 相下降沿 + B 相电平 */
    EC11_MODE_EXTI_AB_4X,       /**< A/B 双边沿，四倍频状态机 */
    EC11_MODE_HW_ENCODER,       /**< 硬件定时器编码器接口（TIM3/TIM4） */
    EC11_MODE_TIM2_POLL,        /**< TIM2 1 ms 定时采样 */
    EC11_MODE_MAX
} EC11_Mode_t;

typedef enum {
    EC11_DIR_NONE = 0,
    EC11_DIR_CW,
    EC11_DIR_CCW
} EC11_Dir_t;

typedef struct {
    EC11_Mode_t mode;       /**< 当前模式 */
    int32_t     steps;      /**< 换算后的机械格数 */
    int32_t     raw;        /**< 当前模式的原始计数（见 README） */
    uint32_t    irq;        /**< EXTI 中断次数（模式 1/2） */
    uint32_t    reject;     /**< 消抖/非法跳变丢弃次数 */
    uint8_t     ab;         /**< 当前 AB 电平：bit1=A，bit0=B */
    EC11_Dir_t  dir;        /**< 最近一次有效变化的方向 */
} EC11_Snapshot_t;

/** @brief 初始化 GPIO/EXTI 源并进入默认模式（EXTI A 相下降沿） */
void EC11_Init(void);

/** @brief 切换计数模式并清零计数与统计 */
void EC11_SetMode(EC11_Mode_t mode);

/** @brief 获取当前模式 */
EC11_Mode_t EC11_GetMode(void);

/** @brief 清零计数与统计（保持当前模式） */
void EC11_Reset(void);

/** @brief 主循环轮询入口：仅硬件编码器模式需要，其他模式空操作 */
void EC11_Poll(void);

/** @brief 读取一致性快照（供 OLED 显示） */
void EC11_GetSnapshot(EC11_Snapshot_t *snap);

/** @brief 模式显示名（不超过 16 个 ASCII 字符） */
const char *EC11_ModeTitle(EC11_Mode_t mode);

/** @brief EXTI9_5 中断服务入口（由 stm32f1xx_it.c 调用） */
void EC11_EXTI_IRQHandler(void);

/** @brief TIM2 更新中断服务入口（由 stm32f1xx_it.c 调用） */
void EC11_TIM2_IRQHandler(void);

#endif /* __EC11_H__ */
