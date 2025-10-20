#ifndef SETTINGS_WIFI_H
#define SETTINGS_WIFI_H

#include "lvgl.h"
#include <stdbool.h>

// WiFi状态枚举
typedef enum {
    WIFI_STATUS_DISCONNECTED = 0,
    WIFI_STATUS_CONNECTING = 1,
    WIFI_STATUS_CONNECTED = 2
} wifi_status_t;

// 创建WiFi设置页面
lv_obj_t* settings_wifi_create(lv_obj_t *parent);

// WiFi开关控制
void settings_wifi_enable(bool enable);
bool settings_wifi_is_enabled(void);

// WiFi扫描
void settings_wifi_scan(void);

// 刷新WiFi列表（在LVGL任务中调用）
void settings_wifi_refresh_list(void);

// 获取WiFi连接状态
wifi_status_t settings_wifi_get_status(void);

// 更新顶部栏WiFi图标
void settings_wifi_update_topbar_icon(void);

// 开机自动连接WiFi
void settings_wifi_auto_connect(void);

#endif // SETTINGS_WIFI_H