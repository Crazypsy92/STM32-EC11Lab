/**
 * @file app_encoder_test.h
 * @brief EC11 多模式 OLED 测试界面
 */
#ifndef __APP_ENCODER_TEST_H__
#define __APP_ENCODER_TEST_H__

/** @brief 初始化 OLED 界面与编码器（进入默认模式） */
void AppEncoderTest_Init(void);

/** @brief 主循环任务：按键扫描、模式切换、计数刷新显示 */
void AppEncoderTest_Task(void);

#endif /* __APP_ENCODER_TEST_H__ */
