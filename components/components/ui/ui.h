#ifndef UI_H
#define UI_H

#include "lvgl.h"

// 屏幕尺寸配置
#define SCREEN_WIDTH  800
#define SCREEN_HEIGHT 1250

// UI组件尺寸
#define TOPBAR_HEIGHT 32
#define DOCK_WIDTH 64

// 颜色定义 (Ubuntu风格)
#define UBUNTU_ORANGE   0xE95420
#define UBUNTU_DARK     0x2C2C2C
#define UBUNTU_SIDEBAR  0x313131
#define UBUNTU_AUBERGINE 0x77216F

// UI初始化和销毁
void ui_init(void);
void ui_deinit(void);

// 获取主要容器
lv_obj_t* ui_get_desktop(void);
lv_obj_t* ui_get_topbar(void);
lv_obj_t* ui_get_dock(void);
lv_obj_t* ui_get_settings(void);

#endif // UI_H