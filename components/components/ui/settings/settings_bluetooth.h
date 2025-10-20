#ifndef SETTINGS_BLUETOOTH_H
#define SETTINGS_BLUETOOTH_H

#include "lvgl.h"
#include <stdbool.h>

// 蓝牙设备类型（从CoD推断）
typedef enum {
    BT_DEVICE_PHONE,
    BT_DEVICE_HEADSET,
    BT_DEVICE_SPEAKER,
    BT_DEVICE_KEYBOARD,
    BT_DEVICE_MOUSE,
    BT_DEVICE_UNKNOWN
} bt_device_type_t;

/**
 * @brief 创建蓝牙设置页面
 * @param parent 父容器
 * @return 蓝牙设置页面对象
 */
lv_obj_t* settings_bluetooth_create(lv_obj_t *parent);

/**
 * @brief 启用/禁用蓝牙
 * @param enable true=启用, false=禁用
 */
void settings_bluetooth_enable(bool enable);

/**
 * @brief 获取蓝牙是否已启用
 * @return true=已启用, false=已禁用
 */
bool settings_bluetooth_is_enabled(void);

/**
 * @brief 开始扫描蓝牙设备
 */
void settings_bluetooth_scan(void);

/**
 * @brief 刷新蓝牙设备列表（在LVGL任务中调用）
 * @note 此函数会在UI更新定时器中自动调用
 */
void settings_bluetooth_refresh_list(void);

/**
 * @brief 销毁蓝牙设置页面
 */
void settings_bluetooth_destroy(void);

#endif // SETTINGS_BLUETOOTH_H