/**
 * @file key_port.h
 * @brief 按键驱动接口（裸机 MultiButton 状态机）
 * @details KEY1=PB12、EC11 按压开关=PB13、KEY2=PB14，低电平按下。事件回调只在主循环上下文
 *          记录单击标志，由 Key_TakeClicks() 消费。
 */
#ifndef __KEY_PORT_H_
#define __KEY_PORT_H_

#include "main.h"
#include <stdint.h>
#include "multi_button.h"

#define KEY_ID_1        1U          /**< KEY1: PB12 */
#define KEY_ID_2        2U          /**< KEY2: PB14 */
#define KEY_ID_EC11     3U          /**< EC11 按压开关: PB13 */
#define KEY_CLICK_KEY1  0x01U       /**< Key_TakeClicks() bit0 */
#define KEY_CLICK_KEY2  0x02U       /**< Key_TakeClicks() bit1 */
#define KEY_CLICK_EC11  0x04U       /**< Key_TakeClicks() bit2 */

/** @brief 初始化按键与 MultiButton 对象（须在 Timebase_Init() 之后调用） */
void KEY_Init(void);

/** @brief 读取按键引脚电平（0=按下，1=释放） */
uint8_t Read_Pin_Level(uint8_t button_id);

/** @brief 回调：只记录单击事件，不阻塞、不做业务处理 */
void Key_Common_Callback(Button *btn);

/**
 * @brief 取走并清除待处理的单击事件
 * @return 位掩码：bit0=KEY1 单击，bit1=KEY2 单击
 */
uint8_t Key_TakeClicks(void);

#endif /* __KEY_PORT_H_ */
