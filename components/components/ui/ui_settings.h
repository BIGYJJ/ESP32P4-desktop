#ifndef UI_SETTINGS_H
#define UI_SETTINGS_H

#include "lvgl.h"

// 设置界面类型
typedef enum {
    SETTINGS_MAIN,
    SETTINGS_DISPLAY,
    SETTINGS_WIFI,
    SETTINGS_BLUETOOTH,
    SETTINGS_USB
} settings_page_t;

// 创建设置界面
lv_obj_t* ui_settings_create(lv_obj_t *parent);

// 显示/隐藏设置界面
void ui_settings_show(void);
void ui_settings_hide(void);

// 导航到特定设置页面
void ui_settings_navigate_to(settings_page_t page);

#endif // UI_SETTINGS_H