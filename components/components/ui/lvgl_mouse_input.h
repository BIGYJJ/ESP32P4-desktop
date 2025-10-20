#ifndef LVGL_MOUSE_INPUT_H
#define LVGL_MOUSE_INPUT_H

#include "esp_err.h"
#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 初始化LVGL鼠标输入
 * 
 * 此函数会：
 * 1. 初始化USB Host和鼠标驱动
 * 2. 注册LVGL输入设备
 * 3. 创建鼠标光标（可选）
 * 
 * @param show_cursor 是否显示自定义鼠标光标
 *                    - true: 显示箭头光标
 *                    - false: 不显示（使用系统默认或无光标）
 * 
 * @return 
 *    - ESP_OK: 成功
 *    - ESP_FAIL: 初始化失败
 */
esp_err_t lvgl_mouse_input_init(bool show_cursor);

/**
 * @brief 反初始化LVGL鼠标输入
 * 
 * 停止USB驱动并释放所有资源
 * 
 * @return ESP_OK on success
 */
esp_err_t lvgl_mouse_input_deinit(void);

/**
 * @brief 获取当前鼠标光标位置
 * 
 * @param[out] x X坐标（可以为NULL）
 * @param[out] y Y坐标（可以为NULL）
 */
void lvgl_mouse_get_position(lv_coord_t *x, lv_coord_t *y);

/**
 * @brief 设置鼠标光标位置
 * 
 * @param x 新的X坐标
 * @param y 新的Y坐标
 */
void lvgl_mouse_set_position(lv_coord_t x, lv_coord_t y);

#ifdef __cplusplus
}
#endif

#endif // LVGL_MOUSE_INPUT_H