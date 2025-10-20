#ifndef SETTINGS_DISPLAY_H
#define SETTINGS_DISPLAY_H

#include "lvgl.h"

// 创建显示设置页面
lv_obj_t* settings_display_create(lv_obj_t *parent);

// 设置亮度值（0-100）
void settings_display_set_brightness(uint8_t brightness);

// 获取当前亮度值
uint8_t settings_display_get_brightness(void);

#endif // SETTINGS_DISPLAY_H