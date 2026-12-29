/**
 * @file ec11.c
 * @brief EC11 旋转编码器多模式测试驱动实现
 */
#include "ec11.h"
#include "delay.h"
#include "stm32f1xx_ll_tim.h"
#include "stm32f1xx_ll_bus.h"
#include "stm32f1xx_ll_exti.h"
#include "stm32f1xx_ll_gpio.h"
#include <stddef.h>

/* A/B 正交状态循环表：状态 = (A<<1)|B。
 * 统一约定：A 相超前 B 相（A 下降沿时 B=1）为正 / CW，
 * 与模式 1（A 下降沿 + B 电平）及硬件编码器接口的计数方向保持一致。 */
static const uint8_t s_cw_next[4]  = {0x2U, 0x0U, 0x3U, 0x1U}; /* 00->10->11->01->00 */
static const uint8_t s_ccw_next[4] = {0x1U, 0x3U, 0x2U, 0x0U}; /* 00->01->11->10->00 */

static const char *const s_mode_titles[EC11_MODE_MAX] = {
    "1/4 EXTI A-FALL",
    "2/4 EXTI AB-4X",
    "3/4 " EC11_TIM_NAME " ENCODER",
    "4/4 TIM2 POLL1MS"
};

static volatile EC11_Mode_t s_mode         = EC11_MODE_EXTI_A_FALL;
static volatile int32_t     s_raw          = 0;
static volatile uint32_t    s_irq          = 0U;
static volatile uint32_t    s_reject       = 0U;
static volatile EC11_Dir_t  s_dir          = EC11_DIR_NONE;
static volatile uint8_t     s_quad_ab      = 0U;
static volatile uint32_t    s_last_fall_ms = 0U;

static uint8_t ec11_read_ab(void)
{
    uint8_t a = (LL_GPIO_IsInputPinSet(EC11_A_PORT, EC11_A_PIN) != 0U) ? 1U : 0U;
    uint8_t b = (LL_GPIO_IsInputPinSet(EC11_B_PORT, EC11_B_PIN) != 0U) ? 1U : 0U;
    return (uint8_t)((a << 1U) | b);
}

static void ec11_gpio_init(void)
{
    LL_GPIO_InitTypeDef init = {0};

    LL_APB2_GRP1_EnableClock(EC11_GPIO_CLK);
    init.Pin  = EC11_A_PIN | EC11_B_PIN;
    init.Mode = LL_GPIO_MODE_INPUT;
    init.Pull = LL_GPIO_PULL_UP;
    LL_GPIO_Init(EC11_GPIO_PORT, &init);
}

/** @brief 当前 AB 状态与上次不同时推进四倍频状态机 */
static void ec11_quad_process(void)
{
    uint8_t old_ab = s_quad_ab;
    uint8_t new_ab = ec11_read_ab();

    if (new_ab == old_ab) {
        return;
    }

    if (new_ab == s_cw_next[old_ab]) {
        s_raw++;
        s_dir = EC11_DIR_CW;
    } else if (new_ab == s_ccw_next[old_ab]) {
        s_raw--;
        s_dir = EC11_DIR_CCW;
    } else {
        s_reject++;     /* 非法跳变（同时跳过两个状态）直接丢弃 */
    }

    s_quad_ab = new_ab;
}

/** @brief A 相下降沿：读 B 相电平判向，时间窗消抖（不在 ISR 内阻塞） */
static void ec11_handle_a_fall(void)
{
    uint32_t now = GetTick_ms();

    s_irq++;
    if ((uint32_t)(now - s_last_fall_ms) < EC11_DEBOUNCE_MS) {
        s_reject++;
        s_last_fall_ms = now;   /* 每次边沿都重新计时，覆盖整段抖动 */
        return;
    }
    s_last_fall_ms = now;

    if (LL_GPIO_IsInputPinSet(EC11_B_PORT, EC11_B_PIN) != 0U) {
        s_raw++;
        s_dir = EC11_DIR_CW;
    } else {
        s_raw--;
        s_dir = EC11_DIR_CCW;
    }
}

static void ec11_disable_sources(void)
{
    LL_EXTI_DisableIT_0_31(EC11_EXTI_LINES);
    LL_EXTI_DisableRisingTrig_0_31(EC11_EXTI_LINES);
    LL_EXTI_DisableFallingTrig_0_31(EC11_EXTI_LINES);
    LL_EXTI_ClearFlag_0_31(EC11_EXTI_LINES);
    NVIC_DisableIRQ(EXTI9_5_IRQn);
    NVIC_ClearPendingIRQ(EXTI9_5_IRQn);

    LL_TIM_DisableCounter(EC11_TIM);
    LL_TIM_SetCounter(EC11_TIM, 0U);

    LL_TIM_DisableCounter(TIM2);
    LL_TIM_DisableIT_UPDATE(TIM2);
    LL_TIM_ClearFlag_UPDATE(TIM2);
    NVIC_DisableIRQ(TIM2_IRQn);
    NVIC_ClearPendingIRQ(TIM2_IRQn);
}

static void ec11_hw_encoder_init(void)
{
    LL_TIM_InitTypeDef         tim_init = {0};
    LL_TIM_ENCODER_InitTypeDef enc_init = {0};

    LL_TIM_StructInit(&tim_init);
    tim_init.Prescaler     = 0U;
    tim_init.CounterMode   = LL_TIM_COUNTERMODE_UP;
    tim_init.Autoreload    = 0xFFFFU;
    tim_init.ClockDivision = LL_TIM_CLOCKDIVISION_DIV1;
    (void)LL_TIM_Init(EC11_TIM, &tim_init);

    LL_TIM_ENCODER_StructInit(&enc_init);
    enc_init.EncoderMode    = LL_TIM_ENCODERMODE_X4_TI12;
    enc_init.IC1Polarity    = LL_TIM_IC_POLARITY_RISING;
    enc_init.IC1ActiveInput = LL_TIM_ACTIVEINPUT_DIRECTTI;
    enc_init.IC1Prescaler   = LL_TIM_ICPSC_DIV1;
    enc_init.IC1Filter      = LL_TIM_IC_FILTER_FDIV32_N8;
    enc_init.IC2Polarity    = LL_TIM_IC_POLARITY_RISING;
    enc_init.IC2ActiveInput = LL_TIM_ACTIVEINPUT_DIRECTTI;
    enc_init.IC2Prescaler   = LL_TIM_ICPSC_DIV1;
    enc_init.IC2Filter      = LL_TIM_IC_FILTER_FDIV32_N8;
    (void)LL_TIM_ENCODER_Init(EC11_TIM, &enc_init);

    LL_TIM_SetCounter(EC11_TIM, 0U);
    LL_TIM_ClearFlag_UPDATE(EC11_TIM);
    LL_TIM_EnableCounter(EC11_TIM);
}

static void ec11_tim2_poll_init(void)
{
    LL_TIM_InitTypeDef tim_init = {0};

    LL_TIM_StructInit(&tim_init);
    tim_init.Prescaler     = 71U;       /* 72 MHz / 72 = 1 MHz */
    tim_init.CounterMode   = LL_TIM_COUNTERMODE_UP;
    tim_init.Autoreload    = 999U;      /* 1 MHz / 1000 = 1 kHz */
    tim_init.ClockDivision = LL_TIM_CLOCKDIVISION_DIV1;
    (void)LL_TIM_Init(TIM2, &tim_init);

    LL_TIM_ClearFlag_UPDATE(TIM2);
    LL_TIM_EnableIT_UPDATE(TIM2);
    NVIC_SetPriority(TIM2_IRQn, NVIC_EncodePriority(NVIC_GetPriorityGrouping(), 2U, 0U));
    NVIC_ClearPendingIRQ(TIM2_IRQn);
    NVIC_EnableIRQ(TIM2_IRQn);

    LL_TIM_SetCounter(TIM2, 0U);
    LL_TIM_EnableCounter(TIM2);
}

void EC11_Init(void)
{
    LL_APB1_GRP1_EnableClock(LL_APB1_GRP1_PERIPH_TIM2);
    LL_APB1_GRP1_EnableClock(EC11_TIM_CLK);
    LL_APB2_GRP1_EnableClock(LL_APB2_GRP1_PERIPH_AFIO);

    /* A/B 作为 EXTI6/EXTI7 源 */
    LL_GPIO_AF_SetEXTISource(EC11_EXTI_PORT, LL_GPIO_AF_EXTI_LINE6);
    LL_GPIO_AF_SetEXTISource(EC11_EXTI_PORT, LL_GPIO_AF_EXTI_LINE7);

    EC11_SetMode(EC11_MODE_EXTI_A_FALL);
}

void EC11_SetMode(EC11_Mode_t mode)
{
    uint32_t primask;

    if ((uint32_t)mode >= (uint32_t)EC11_MODE_MAX) {
        return;
    }

    primask = __get_PRIMASK();
    __disable_irq();

    ec11_disable_sources();
    ec11_gpio_init();

    s_mode     = mode;
    s_raw      = 0;
    s_irq      = 0U;
    s_reject   = 0U;
    s_dir      = EC11_DIR_NONE;
    s_quad_ab  = ec11_read_ab();
    s_last_fall_ms = GetTick_ms() - EC11_DEBOUNCE_MS - 1U;

    switch (mode) {
    case EC11_MODE_EXTI_A_FALL:
        LL_EXTI_EnableFallingTrig_0_31(EC11_EXTI_LINE_A);
        LL_EXTI_ClearFlag_0_31(EC11_EXTI_LINES);
        LL_EXTI_EnableIT_0_31(EC11_EXTI_LINE_A);
        NVIC_SetPriority(EXTI9_5_IRQn, NVIC_EncodePriority(NVIC_GetPriorityGrouping(), 1U, 0U));
        NVIC_ClearPendingIRQ(EXTI9_5_IRQn);
        NVIC_EnableIRQ(EXTI9_5_IRQn);
        break;

    case EC11_MODE_EXTI_AB_4X:
        LL_EXTI_EnableRisingTrig_0_31(EC11_EXTI_LINES);
        LL_EXTI_EnableFallingTrig_0_31(EC11_EXTI_LINES);
        LL_EXTI_ClearFlag_0_31(EC11_EXTI_LINES);
        LL_EXTI_EnableIT_0_31(EC11_EXTI_LINES);
        NVIC_SetPriority(EXTI9_5_IRQn, NVIC_EncodePriority(NVIC_GetPriorityGrouping(), 1U, 0U));
        NVIC_ClearPendingIRQ(EXTI9_5_IRQn);
        NVIC_EnableIRQ(EXTI9_5_IRQn);
        break;

    case EC11_MODE_HW_ENCODER:
        ec11_hw_encoder_init();
        break;

    case EC11_MODE_TIM2_POLL:
        ec11_tim2_poll_init();
        break;

    default:
        break;
    }

    __set_PRIMASK(primask);
}

EC11_Mode_t EC11_GetMode(void)
{
    return s_mode;
}

void EC11_Reset(void)
{
    uint32_t primask = __get_PRIMASK();
    __disable_irq();

    s_raw    = 0;
    s_irq    = 0U;
    s_reject = 0U;
    s_dir    = EC11_DIR_NONE;
    s_quad_ab = ec11_read_ab();
    s_last_fall_ms = GetTick_ms() - EC11_DEBOUNCE_MS - 1U;

    if (s_mode == EC11_MODE_HW_ENCODER) {
        LL_TIM_SetCounter(EC11_TIM, 0U);
    }

    __set_PRIMASK(primask);
}

void EC11_Poll(void)
{
    int16_t delta;

    if (s_mode != EC11_MODE_HW_ENCODER) {
        return;
    }

    /* EC11_TIM 为 16 位计数器：每次取出增量并清零，累计到 32 位 s_raw */
    delta = (int16_t)LL_TIM_GetCounter(EC11_TIM);
    if (delta != 0) {
        LL_TIM_SetCounter(EC11_TIM, 0U);
        s_raw += delta;
        s_dir = (delta > 0) ? EC11_DIR_CW : EC11_DIR_CCW;
    }
}

void EC11_GetSnapshot(EC11_Snapshot_t *snap)
{
    EC11_Mode_t mode;
    int32_t raw;

    if (snap == NULL) {
        return;
    }

    mode = s_mode;
    raw  = s_raw;

    snap->mode   = mode;
    snap->raw    = raw;
    snap->steps  = (mode == EC11_MODE_EXTI_A_FALL) ? raw : (raw / 4);
    snap->irq    = s_irq;
    snap->reject = s_reject;
    snap->ab     = ec11_read_ab();
    snap->dir    = s_dir;
}

const char *EC11_ModeTitle(EC11_Mode_t mode)
{
    if ((uint32_t)mode >= (uint32_t)EC11_MODE_MAX) {
        return "?";
    }
    return s_mode_titles[(uint32_t)mode];
}

void EC11_EXTI_IRQHandler(void)
{
    uint32_t flags = LL_EXTI_ReadFlag_0_31(EC11_EXTI_LINES);

    if (flags == 0U) {
        return;
    }
    LL_EXTI_ClearFlag_0_31(flags);

    if (s_mode == EC11_MODE_EXTI_A_FALL) {
        if ((flags & EC11_EXTI_LINE_A) != 0U) {
            ec11_handle_a_fall();
        }
    } else if (s_mode == EC11_MODE_EXTI_AB_4X) {
        s_irq++;
        ec11_quad_process();
    } else {
        /* 其他模式不应进入，保持安全空操作 */
    }
}

void EC11_TIM2_IRQHandler(void)
{
    if (LL_TIM_IsActiveFlag_UPDATE(TIM2) != 0U) {
        LL_TIM_ClearFlag_UPDATE(TIM2);
        if (s_mode == EC11_MODE_TIM2_POLL) {
            ec11_quad_process();
        }
    }
}
