#ifndef USB_MOUSE_DRIVER_H
#define USB_MOUSE_DRIVER_H

#include "esp_err.h"
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief USB鼠标事件结构
 */
typedef struct {
    int16_t x;              // X轴相对移动量
    int16_t y;              // Y轴相对移动量
    uint8_t buttons;        // 按键状态：bit0=左键, bit1=右键, bit2=中键
    int8_t wheel;           // 滚轮滚动量
} usb_mouse_event_t;

/**
 * @brief USB鼠标设备信息结构
 * 
 * ⚠️ 注意：重命名避免与ESP-IDF的usb_device_info_t冲突
 */
typedef struct {
    uint16_t vid;           // Vendor ID
    uint16_t pid;           // Product ID
    char manufacturer[64];  // 厂商名称
    char product[64];       // 产品名称
    bool is_connected;      // 是否已连接
} mouse_device_info_t;  // ⭐ 改名避免冲突

/**
 * @brief 鼠标事件回调函数类型
 */
typedef void (*usb_mouse_callback_t)(usb_mouse_event_t *event, void *user_data);

/**
 * @brief USB设备连接/断开回调
 */
typedef void (*usb_device_callback_t)(bool connected, mouse_device_info_t *device_info, void *user_data);

/**
 * @brief 初始化USB Host和鼠标驱动
 */
esp_err_t usb_mouse_driver_init(void);

/**
 * @brief 反初始化USB鼠标驱动
 */
esp_err_t usb_mouse_driver_deinit(void);

/**
 * @brief 注册鼠标事件回调
 */
void usb_mouse_register_callback(usb_mouse_callback_t callback, void *user_data);

/**
 * @brief 注册USB设备连接/断开回调
 */
void usb_mouse_register_device_callback(usb_device_callback_t callback, void *user_data);

/**
 * @brief 获取最新的鼠标事件（非阻塞）
 */
bool usb_mouse_get_event(usb_mouse_event_t *event);

/**
 * @brief 检查是否有鼠标连接
 */
bool usb_mouse_is_connected(void);

/**
 * @brief 获取已连接的USB设备信息
 */
esp_err_t usb_mouse_get_device_info(mouse_device_info_t *info);

#ifdef __cplusplus
}
#endif

#endif // USB_MOUSE_DRIVER_H