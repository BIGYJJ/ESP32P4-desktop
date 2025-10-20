#ifndef SETTINGS_USB_H
#define SETTINGS_USB_H

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 创建USB设置页面
 * 
 * @param parent 父容器
 * @return lv_obj_t* USB设置页面对象
 */
lv_obj_t* settings_usb_create(lv_obj_t *parent);

/**
 * @brief 删除USB设置页面
 */
void settings_usb_delete(void);

#ifdef __cplusplus
}
#endif

#endif // SETTINGS_USB_H