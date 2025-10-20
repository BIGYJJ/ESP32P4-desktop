#include "lvgl_mouse_input.h"
#include "usb_mouse_driver.h"
#include "esp_log.h"
#include "lvgl.h"
#include <string.h>  // ⭐ 添加string.h

static const char *TAG = "LVGL_MOUSE";

// 鼠标光标状态
typedef struct {
    lv_coord_t x;
    lv_coord_t y;
    bool left_button;
    bool right_button;
    bool middle_button;
    lv_obj_t *cursor;
} lvgl_mouse_state_t;

static lvgl_mouse_state_t s_mouse_state = {0};
static lv_indev_t *s_indev = NULL;

/**
 * @brief LVGL 9.x输入设备读取回调
 * 
 * ⭐ LVGL 9.0改变了回调签名：不再有drv参数
 */
static void lvgl_mouse_read_cb(lv_indev_t *indev, lv_indev_data_t *data)
{
    usb_mouse_event_t event;
    
    // 批量读取所有待处理的事件
    int total_dx = 0;
    int total_dy = 0;
    uint8_t buttons = s_mouse_state.left_button ? 0x01 : 0x00;
    
    while (usb_mouse_get_event(&event)) {
        total_dx += event.x;
        total_dy += event.y;
        buttons = event.buttons;
    }
    
    // 更新光标位置
    if (total_dx != 0 || total_dy != 0) {
        s_mouse_state.x += total_dx;
        s_mouse_state.y += total_dy;
        
        // 边界检查
        lv_coord_t screen_w = lv_display_get_horizontal_resolution(lv_display_get_default());
        lv_coord_t screen_h = lv_display_get_vertical_resolution(lv_display_get_default());
        
        if (s_mouse_state.x < 0) s_mouse_state.x = 0;
        if (s_mouse_state.x >= screen_w) s_mouse_state.x = screen_w - 1;
        if (s_mouse_state.y < 0) s_mouse_state.y = 0;
        if (s_mouse_state.y >= screen_h) s_mouse_state.y = screen_h - 1;
    }
    
    // 更新按键状态
    s_mouse_state.left_button = (buttons & 0x01) != 0;
    s_mouse_state.right_button = (buttons & 0x02) != 0;
    s_mouse_state.middle_button = (buttons & 0x04) != 0;
    
    // 填充LVGL输入数据
    data->point.x = s_mouse_state.x;
    data->point.y = s_mouse_state.y;
    data->state = s_mouse_state.left_button ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    
    // ⭐⭐⭐ 更新光标对象位置并确保可见 ⭐⭐⭐
    if (s_mouse_state.cursor) {
        lv_obj_set_pos(s_mouse_state.cursor, s_mouse_state.x, s_mouse_state.y);
        
        // ⭐ 每次移动都确保光标在最顶层（防止被新窗口遮挡）
        static int move_counter = 0;
        if (++move_counter > 10) {  // 每10次移动强制一次前置
            lv_obj_move_foreground(s_mouse_state.cursor);
            move_counter = 0;
        }
    }
}

/**
 * @brief USB设备连接/断开回调
 */
static void usb_device_event_cb(bool connected, mouse_device_info_t *device_info, void *user_data)
{
    if (connected) {
        ESP_LOGI(TAG, "✓ USB Mouse connected and ready");
        if (device_info) {
            ESP_LOGI(TAG, "  VID:PID = %04X:%04X", device_info->vid, device_info->pid);
            ESP_LOGI(TAG, "  Product: %s", device_info->product);
        }
        
        // 将光标移到屏幕中心
        lv_coord_t screen_w = lv_display_get_horizontal_resolution(lv_display_get_default());
        lv_coord_t screen_h = lv_display_get_vertical_resolution(lv_display_get_default());
        s_mouse_state.x = screen_w / 2;
        s_mouse_state.y = screen_h / 2;
        
        // ⭐⭐⭐ 关键修复：确保光标可见 ⭐⭐⭐
        if (s_mouse_state.cursor) {
            // 清除隐藏标志
            lv_obj_clear_flag(s_mouse_state.cursor, LV_OBJ_FLAG_HIDDEN);
            
            // 移动到屏幕中心
            lv_obj_set_pos(s_mouse_state.cursor, s_mouse_state.x, s_mouse_state.y);
            
            // ⭐ 强制移到最顶层（避免被其他UI遮挡）
            lv_obj_move_foreground(s_mouse_state.cursor);
            
            // ⭐ 设置高层级（确保在所有窗口之上）
            lv_obj_set_style_opa(s_mouse_state.cursor, LV_OPA_COVER, 0);
            
            ESP_LOGI(TAG, "✓ Cursor shown at center (%ld, %ld)", 
                     s_mouse_state.x, s_mouse_state.y);
        } else {
            ESP_LOGW(TAG, "⚠ Cursor object is NULL!");
        }
    } else {
        ESP_LOGI(TAG, "✗ USB Mouse disconnected");
        
        // 隐藏光标
        if (s_mouse_state.cursor) {
            lv_obj_add_flag(s_mouse_state.cursor, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

/**
 * @brief 创建自定义鼠标光标
 */
static void create_mouse_cursor(void)
{
    // ⭐ 获取活动屏幕（确保光标在正确的屏幕上）
    lv_obj_t *active_screen = lv_screen_active();
    
    // 创建光标容器（使用透明背景）
    s_mouse_state.cursor = lv_obj_create(active_screen);
    lv_obj_set_size(s_mouse_state.cursor, 24, 24);
    
    // ⭐⭐⭐ 关键样式设置 ⭐⭐⭐
    lv_obj_set_style_bg_opa(s_mouse_state.cursor, LV_OPA_TRANSP, 0);  // 透明背景
    lv_obj_set_style_border_width(s_mouse_state.cursor, 0, 0);        // 无边框
    lv_obj_set_style_shadow_width(s_mouse_state.cursor, 0, 0);        // 无阴影
    lv_obj_set_style_pad_all(s_mouse_state.cursor, 0, 0);             // 无内边距
    
    // ⭐ 取消交互（光标不应该响应点击）
    lv_obj_clear_flag(s_mouse_state.cursor, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(s_mouse_state.cursor, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(s_mouse_state.cursor, LV_OBJ_FLAG_FLOATING);       // 浮动对象
    lv_obj_add_flag(s_mouse_state.cursor, LV_OBJ_FLAG_IGNORE_LAYOUT); // 忽略布局
    
    // 创建白色箭头图标（带黑色描边）
    lv_obj_t *arrow = lv_label_create(s_mouse_state.cursor);
    lv_label_set_text(arrow, LV_SYMBOL_UP);
    lv_obj_set_style_text_color(arrow, lv_color_white(), 0);
    lv_obj_set_style_text_font(arrow, &lv_font_montserrat_24, 0);  // 稍大一点
    
    // ⭐ 添加黑色描边（让光标更明显）
    lv_obj_set_style_outline_width(arrow, 2, 0);
    lv_obj_set_style_outline_color(arrow, lv_color_black(), 0);
    lv_obj_set_style_outline_pad(arrow, 0, 0);
    
    lv_obj_center(arrow);
    
    // 旋转-45度（斜向左上）
    lv_obj_set_style_transform_rotation(arrow, -450, 0);  // LVGL 9.x: 角度 * 10
    
    // ⭐⭐⭐ 初始隐藏（等待鼠标连接）⭐⭐⭐
    lv_obj_add_flag(s_mouse_state.cursor, LV_OBJ_FLAG_HIDDEN);
    
    // ⭐ 确保光标在最顶层
    lv_obj_move_foreground(s_mouse_state.cursor);
    
    ESP_LOGI(TAG, "Custom mouse cursor created (hidden until mouse connects)");
}

/* ========== 公共API ========== */

esp_err_t lvgl_mouse_input_init(bool show_cursor)
{
    ESP_LOGI(TAG, "Initializing LVGL mouse input...");
    
    // 1. 初始化USB鼠标驱动
    esp_err_t ret = usb_mouse_driver_init();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize USB mouse driver");
        return ret;
    }
    
    // 2. 注册USB设备事件回调
    usb_mouse_register_device_callback(usb_device_event_cb, NULL);
    
    // 3. 注册LVGL输入设备（LVGL 9.x新API）
    s_indev = lv_indev_create();
    if (!s_indev) {
        ESP_LOGE(TAG, "Failed to create LVGL input device");
        usb_mouse_driver_deinit();
        return ESP_FAIL;
    }
    
    lv_indev_set_type(s_indev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(s_indev, lvgl_mouse_read_cb);
    
    // 4. 创建自定义光标（可选）
    if (show_cursor) {
        create_mouse_cursor();
        lv_indev_set_cursor(s_indev, s_mouse_state.cursor);
    }
    
    // 初始化光标位置
    lv_coord_t screen_w = lv_display_get_horizontal_resolution(lv_display_get_default());
    lv_coord_t screen_h = lv_display_get_vertical_resolution(lv_display_get_default());
    s_mouse_state.x = screen_w / 2;
    s_mouse_state.y = screen_h / 2;
    
    ESP_LOGI(TAG, "✓ LVGL mouse input initialized");
    ESP_LOGI(TAG, "  Screen resolution: %"PRId32"x%"PRId32,  // ⭐ 修复格式化字符串
             screen_w, screen_h);
    
    return ESP_OK;
}

esp_err_t lvgl_mouse_input_deinit(void)
{
    if (s_indev) {
        lv_indev_delete(s_indev);
        s_indev = NULL;
    }
    
    if (s_mouse_state.cursor) {
        lv_obj_delete(s_mouse_state.cursor);  // ⭐ LVGL 9.x API
        s_mouse_state.cursor = NULL;
    }
    
    usb_mouse_driver_deinit();
    
    memset(&s_mouse_state, 0, sizeof(s_mouse_state));
    
    ESP_LOGI(TAG, "LVGL mouse input deinitialized");
    return ESP_OK;
}

void lvgl_mouse_get_position(lv_coord_t *x, lv_coord_t *y)
{
    if (x) *x = s_mouse_state.x;
    if (y) *y = s_mouse_state.y;
}

void lvgl_mouse_set_position(lv_coord_t x, lv_coord_t y)
{
    s_mouse_state.x = x;
    s_mouse_state.y = y;
    
    if (s_mouse_state.cursor) {
        lv_obj_set_pos(s_mouse_state.cursor, x, y);
    }
}