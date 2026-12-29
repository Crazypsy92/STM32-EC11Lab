/**
 * @file key_port.c
 * @brief 按键驱动实现（裸机 MultiButton）
 */
#include "key_port.h"

static Button s_key1;
static Button s_key2;
static Button s_ec11_key;
static volatile uint8_t s_pending_clicks = 0U;

static void key_gpio_init(void)
{
    LL_GPIO_InitTypeDef init = {0};

    LL_APB2_GRP1_EnableClock(LL_APB2_GRP1_PERIPH_GPIOB);

    init.Pin  = key1_Pin | key2_Pin | ec11_key_Pin;
    init.Mode = LL_GPIO_MODE_INPUT;
    init.Pull = LL_GPIO_PULL_UP;
    LL_GPIO_Init(GPIOB, &init);
}

uint8_t Read_Pin_Level(uint8_t button_id)
{
    switch (button_id) {
    case KEY_ID_1:
        return LL_GPIO_IsInputPinSet(key1_GPIO_Port, key1_Pin);
    case KEY_ID_2:
        return LL_GPIO_IsInputPinSet(key2_GPIO_Port, key2_Pin);
    case KEY_ID_EC11:
        return LL_GPIO_IsInputPinSet(ec11_key_GPIO_Port, ec11_key_Pin);
    default:
        return 1U;
    }
}

void Key_Common_Callback(Button *btn)
{
    if (btn == NULL) {
        return;
    }
    if (button_get_event(btn) != BTN_SINGLE_CLICK) {
        return;
    }

    if (btn->button_id == KEY_ID_1) {
        s_pending_clicks |= KEY_CLICK_KEY1;
    } else if (btn->button_id == KEY_ID_2) {
        s_pending_clicks |= KEY_CLICK_KEY2;
    } else if (btn->button_id == KEY_ID_EC11) {
        s_pending_clicks |= KEY_CLICK_EC11;
    }
}

uint8_t Key_TakeClicks(void)
{
    uint8_t pending = s_pending_clicks;
    s_pending_clicks = 0U;
    return pending;
}

void KEY_Init(void)
{
    key_gpio_init();

    button_init(&s_key1, Read_Pin_Level, 0U, KEY_ID_1);
    button_init(&s_key2, Read_Pin_Level, 0U, KEY_ID_2);
    button_init(&s_ec11_key, Read_Pin_Level, 0U, KEY_ID_EC11);

    button_attach(&s_key1, BTN_SINGLE_CLICK, Key_Common_Callback);
    button_attach(&s_key2, BTN_SINGLE_CLICK, Key_Common_Callback);
    button_attach(&s_ec11_key, BTN_SINGLE_CLICK, Key_Common_Callback);

    button_start(&s_key1);
    button_start(&s_key2);
    button_start(&s_ec11_key);
}
