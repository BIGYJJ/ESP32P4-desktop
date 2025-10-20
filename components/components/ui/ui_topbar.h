#ifndef UI_TOPBAR_H
#define UI_TOPBAR_H

#include "lvgl.h"

lv_obj_t* ui_topbar_create(lv_obj_t *parent);
void ui_topbar_update_time(const char *time_str);

// 更新WiFi图标状态
// status: 0=未连接, 1=连接中, 2=已连接
void ui_topbar_update_wifi_status(int status);

// 设置按钮点击回调
void ui_topbar_set_settings_callback(void (*callback)(void));

#endif // UI_TOPBAR_H