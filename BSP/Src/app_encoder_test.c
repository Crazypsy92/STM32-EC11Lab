/**
 * @file app_encoder_test.c
 * @brief EC11 多模式 OLED 测试界面实现
 * @details KEY1 单击切换模式（1→2→3→4→1）；KEY2 或 EC11 按压开关单击清零。
 *          OLED 布局：8x16 模式标题 + 8x16 当前模式主参数 + 6x8 辅助信息。
 *          模式 1 大字看 CNT，模式 2/3/4 大字看 RAW。
 */
#include "app_encoder_test.h"
#include "bsp_includes.h"

#define APP_BODY_CHARS      21U     /* 6x8 字体一行可容纳 21 个字符 */
#define APP_REFRESH_MS      5U      /* 按键状态机节拍 */

static EC11_Snapshot_t s_shown;
static uint8_t         s_shown_valid = 0U;
static uint32_t        s_last_btn_ms = 0U;

static uint8_t snap_equal(const EC11_Snapshot_t *a, const EC11_Snapshot_t *b)
{
    return (a->mode   == b->mode)   &&
           (a->raw    == b->raw)    &&
           (a->irq    == b->irq)    &&
           (a->reject == b->reject) &&
           (a->ab     == b->ab)     &&
           (a->dir    == b->dir);
}

/** @brief 6x8 正文行：格式化后截断/补空格到 21 字符，避免旧字符残留 */
static void show_body_line(int16_t y, const char *fmt, ...)
{
    char    buf[32];
    va_list ap;
    int     n;

    va_start(ap, fmt);
    n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);

    if (n < 0) {
        n = 0;
    }
    if ((uint32_t)n > APP_BODY_CHARS) {
        n = (int)APP_BODY_CHARS;
    }
    while ((uint32_t)n < APP_BODY_CHARS) {
        buf[n++] = ' ';
    }
    buf[n] = '\0';

    OLED_ShowString(&g_oled, 0, y, buf, OLED_6X8);
}

static const char *dir_text(EC11_Dir_t dir)
{
    switch (dir) {
    case EC11_DIR_CW:  return "CW ";
    case EC11_DIR_CCW: return "CCW";
    default:           return "-- ";
    }
}

static void render_screen(const EC11_Snapshot_t *s)
{
    char title[17];

    snprintf(title, sizeof(title), "%-16.16s", EC11_ModeTitle(s->mode));
    OLED_ShowString(&g_oled, 0, 0, title, OLED_8X16);

    /* 8x16 大字：当前模式主看参数 */
    if (s->mode == EC11_MODE_EXTI_A_FALL) {
        char line[17];
        snprintf(line, sizeof(line), "CNT:%+011ld", (long)s->steps);
        OLED_ShowString(&g_oled, 0, 16, line, OLED_8X16);
    } else {
        char line[17];
        snprintf(line, sizeof(line), "RAW:%+011ld", (long)s->raw);
        OLED_ShowString(&g_oled, 0, 16, line, OLED_8X16);
    }

    show_body_line(32, "DIR:%s AB:%u%u",
                   dir_text(s->dir),
                   (unsigned)((s->ab >> 1U) & 1U),
                   (unsigned)(s->ab & 1U));

    switch (s->mode) {
    case EC11_MODE_EXTI_A_FALL:
        show_body_line(40, "IRQ:%lu REJ:%lu",
                       (unsigned long)s->irq, (unsigned long)s->reject);
        break;
    case EC11_MODE_EXTI_AB_4X:
        show_body_line(40, "CNT:%+ld REJ:%lu",
                       (long)s->steps, (unsigned long)s->reject);
        break;
    case EC11_MODE_HW_ENCODER:
        show_body_line(40, "CNT:%+ld NO IRQ", (long)s->steps);
        break;
    case EC11_MODE_TIM2_POLL:
        show_body_line(40, "CNT:%+ld REJ:%lu",
                       (long)s->steps, (unsigned long)s->reject);
        break;
    default:
        show_body_line(40, "?");
        break;
    }

    show_body_line(48, "K1:NEXT K2/EC11:CLR");
    OLED_Update(&g_oled);
}

void AppEncoderTest_Init(void)
{
    EC11_Init();

    s_shown_valid = 0U;
    s_last_btn_ms = GetTick_ms();
}

void AppEncoderTest_Task(void)
{
    uint32_t        now = GetTick_ms();
    uint8_t         clicks;
    EC11_Snapshot_t snap;

    if ((uint32_t)(now - s_last_btn_ms) >= APP_REFRESH_MS) {
        s_last_btn_ms = now;
        button_ticks();
    }

    clicks = Key_TakeClicks();

    if ((clicks & KEY_CLICK_KEY1) != 0U) {
        EC11_Mode_t next = (EC11_Mode_t)(((uint32_t)EC11_GetMode() + 1U) % (uint32_t)EC11_MODE_MAX);
        EC11_SetMode(next);
        s_shown_valid = 0U;
    }
    if ((clicks & (KEY_CLICK_KEY2 | KEY_CLICK_EC11)) != 0U) {
        EC11_Reset();
        s_shown_valid = 0U;
    }

    EC11_Poll();

    EC11_GetSnapshot(&snap);
    if ((s_shown_valid == 0U) || (snap_equal(&snap, &s_shown) == 0U)) {
        render_screen(&snap);
        s_shown         = snap;
        s_shown_valid   = 1U;
    }
}
