#include "ui_settings.h"
#include "ui.h"
#include "settings_display.h"
#include "settings_wifi.h"
#include "settings_bluetooth.h"
#include "esp_log.h"
#include "settings_usb.h"


static const char *TAG = "UI_SETTINGS";

// 窗口相关
static lv_obj_t *settings_window = NULL;
static lv_obj_t *main_page = NULL;
static lv_obj_t *current_subpage = NULL;
static settings_page_t current_page = SETTINGS_MAIN;

// 拖动相关变量
static lv_point_t drag_start_pos;
static lv_point_t window_start_pos;
static bool is_dragging = false;

/* ========== 窗口拖动实现原理 ========== 
 * 
 * 1. 监听标题栏的触摸事件 (LV_EVENT_PRESSING)
 * 2. 记录初始触摸位置和窗口位置
 * 3. 计算触摸移动的偏移量
 * 4. 将偏移量应用到窗口位置
 * 5. 限制窗口不超出屏幕边界
 * 
 * 关键函数：
 * - lv_indev_get_point(): 获取当前触摸点
 * - lv_obj_set_pos(): 设置对象位置
 * - lv_obj_get_x/y(): 获取当前位置
 */

// 标题栏拖动事件处理
static void header_drag_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_indev_t *indev = lv_indev_get_act();
    
    if (code == LV_EVENT_PRESSED) {
        // 记录拖动开始的位置
        is_dragging = true;
        lv_indev_get_point(indev, &drag_start_pos);
        
        // 记录窗口当前位置
        window_start_pos.x = lv_obj_get_x(settings_window);
        window_start_pos.y = lv_obj_get_y(settings_window);
        
        ESP_LOGI(TAG, "=== Drag Start ===");
        ESP_LOGI(TAG, "Touch point: (%ld, %ld)", drag_start_pos.x, drag_start_pos.y);
        ESP_LOGI(TAG, "Window pos: (%ld, %ld)", window_start_pos.x, window_start_pos.y);
    }
    else if (code == LV_EVENT_PRESSING && is_dragging) {
        // 获取当前触摸位置
        lv_point_t current_pos;
        lv_indev_get_point(indev, &current_pos);
        
        // 计算偏移量（当前位置 - 起始位置）
        lv_coord_t dx = current_pos.x - drag_start_pos.x;
        lv_coord_t dy = current_pos.y - drag_start_pos.y;
        
        // 计算新的窗口位置（起始位置 + 偏移量）
        lv_coord_t new_x = window_start_pos.x + dx-100;
        lv_coord_t new_y = window_start_pos.y + dy-330;
        
        // // 边界检查（保证窗口不会完全移出屏幕）
        // lv_coord_t min_visible = 50;  // 至少保留50px可见
        
        // // 左边界
        // if (new_x < -500 + min_visible) {
        //     new_x = -500 + min_visible;
        // }
        // // 右边界
        // if (new_x > SCREEN_WIDTH - min_visible) {
        //     new_x = SCREEN_WIDTH - min_visible;
        // }
        // // 上边界
        // if (new_y < 0) {
        //     new_y = 0;
        // }
        // // 下边界
        // if (new_y > SCREEN_HEIGHT - min_visible) {
        //     new_y = SCREEN_HEIGHT - min_visible;
        // }
        
        // 应用新位置
        lv_obj_set_pos(settings_window, new_x, new_y);
        
        // 调试日志（可以注释掉）
        ESP_LOGI(TAG, "Dragging: dx=%ld, dy=%ld, new_pos=(%ld,%ld)", 
                 dx, dy, new_x, new_y);
    }
    else if (code == LV_EVENT_RELEASED) {
        is_dragging = false;
        ESP_LOGI(TAG, "=== Drag End ===");
        ESP_LOGI(TAG, "Final window pos: (%ld, %ld)", 
                 lv_obj_get_x(settings_window), 
                 lv_obj_get_y(settings_window));
    }


}

// 设置选项按钮回调
static void settings_option_cb(lv_event_t *e)
{
    settings_page_t page = (settings_page_t)(uintptr_t)lv_event_get_user_data(e);
    ui_settings_navigate_to(page);
}

// 关闭按钮回调
static void close_btn_event_cb(lv_event_t *e)
{
    ui_settings_hide();
}

// 创建设置选项按钮
static lv_obj_t* create_settings_option(lv_obj_t *parent, const char *icon, 
                                         const char *title, const char *desc,
                                         settings_page_t page)
{
    lv_obj_t *btn = lv_btn_create(parent);
    lv_obj_set_size(btn, LV_PCT(100), 70);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0x3A3A3A), 0);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0x4A4A4A), LV_STATE_PRESSED);
    lv_obj_set_style_border_width(btn, 0, 0);
    lv_obj_set_style_radius(btn, 8, 0);
    lv_obj_set_style_pad_all(btn, 12, 0);

    // 图标
    lv_obj_t *icon_label = lv_label_create(btn);
    lv_label_set_text(icon_label, icon);
    lv_obj_set_style_text_color(icon_label, lv_color_white(), 0);
    lv_obj_set_style_text_font(icon_label, &lv_font_montserrat_24, 0);
    lv_obj_align(icon_label, LV_ALIGN_LEFT_MID, 0, 0);

    // 文本容器
    lv_obj_t *text_cont = lv_obj_create(btn);
    lv_obj_set_size(text_cont, LV_PCT(65), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(text_cont, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(text_cont, 0, 0);
    lv_obj_set_style_pad_all(text_cont, 0, 0);
    lv_obj_align(text_cont, LV_ALIGN_LEFT_MID, 40, 0);

    // 标题
    lv_obj_t *title_label = lv_label_create(text_cont);
    lv_label_set_text(title_label, title);
    lv_obj_set_style_text_color(title_label, lv_color_white(), 0);
    lv_obj_set_style_text_font(title_label, &lv_font_montserrat_16, 0);
    lv_obj_align(title_label, LV_ALIGN_TOP_LEFT, 0, 0);

    // 描述
    lv_obj_t *desc_label = lv_label_create(text_cont);
    lv_label_set_text(desc_label, desc);
    lv_obj_set_style_text_color(desc_label, lv_color_hex(0x888888), 0);
    lv_obj_set_style_text_font(desc_label, &lv_font_montserrat_12, 0);
    lv_obj_align(desc_label, LV_ALIGN_BOTTOM_LEFT, 0, 0);

    // 箭头
    lv_obj_t *arrow = lv_label_create(btn);
    lv_label_set_text(arrow, LV_SYMBOL_RIGHT);
    lv_obj_set_style_text_color(arrow, lv_color_white(), 0);
    lv_obj_align(arrow, LV_ALIGN_RIGHT_MID, 0, 0);

    lv_obj_add_event_cb(btn, settings_option_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)page);

    return btn;
}

// 创建主设置页面
static void create_main_page(void)
{
    main_page = lv_obj_create(settings_window);
    lv_obj_set_size(main_page, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(main_page, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(main_page, 0, 0);
    lv_obj_set_style_radius(main_page, 0, 0);
    lv_obj_set_style_pad_all(main_page, 15, 0);

    // 可拖动的标题栏
    lv_obj_t *header = lv_obj_create(main_page);
    lv_obj_set_size(header, LV_PCT(100), 50);
    lv_obj_set_style_bg_color(header, lv_color_hex(0x2C2C2C), 0);
    lv_obj_set_style_border_width(header, 0, 0);
    lv_obj_set_style_radius(header, 8, 0);
    lv_obj_set_style_pad_all(header, 12, 0);
    lv_obj_align(header, LV_ALIGN_TOP_MID, 0, 0);
    
    lv_obj_clear_flag(header, LV_OBJ_FLAG_SCROLLABLE);       // 禁用滚动
    lv_obj_clear_flag(header, LV_OBJ_FLAG_GESTURE_BUBBLE);   // 阻止手势冒泡
    lv_obj_add_flag(header, LV_OBJ_FLAG_CLICKABLE);          // 确保可点击

    // 添加拖动事件
    lv_obj_add_event_cb(header, header_drag_event_cb, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(header, header_drag_event_cb, LV_EVENT_PRESSING, NULL);
    lv_obj_add_event_cb(header, header_drag_event_cb, LV_EVENT_RELEASED, NULL);
    


    // 标题
    lv_obj_t *title = lv_label_create(header);
    lv_label_set_text(title, LV_SYMBOL_SETTINGS " Settings");
    lv_obj_set_style_text_color(title, lv_color_white(), 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
    lv_obj_align(title, LV_ALIGN_LEFT_MID, 0, 0);

    // 关闭按钮
    lv_obj_t *close_btn = lv_btn_create(header);
    lv_obj_set_size(close_btn, 30, 30);
    lv_obj_set_style_bg_color(close_btn, lv_color_hex(0xE74C3C), 0);
    lv_obj_set_style_bg_color(close_btn, lv_color_hex(0xC0392B), LV_STATE_PRESSED);
    lv_obj_set_style_border_width(close_btn, 0, 0);
    lv_obj_set_style_radius(close_btn, 15, 0);
    lv_obj_align(close_btn, LV_ALIGN_RIGHT_MID, 0, 0);

    lv_obj_t *close_icon = lv_label_create(close_btn);
    lv_label_set_text(close_icon, LV_SYMBOL_CLOSE);
    lv_obj_set_style_text_color(close_icon, lv_color_white(), 0);
    lv_obj_center(close_icon);

    lv_obj_add_event_cb(close_btn, close_btn_event_cb, LV_EVENT_CLICKED, NULL);

    // 选项列表容器（带滚动）
    lv_obj_t *options_cont = lv_obj_create(main_page);
    lv_obj_set_size(options_cont, LV_PCT(100), 380);
    lv_obj_set_pos(options_cont, 0, 60);
    lv_obj_set_style_bg_color(options_cont, lv_color_hex(0x2C2C2C), 0);
    lv_obj_set_style_border_width(options_cont, 0, 0);
    lv_obj_set_style_radius(options_cont, 8, 0);
    lv_obj_set_style_pad_all(options_cont, 10, 0);
    lv_obj_set_style_pad_row(options_cont, 10, 0);
    lv_obj_set_flex_flow(options_cont, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scrollbar_mode(options_cont, LV_SCROLLBAR_MODE_AUTO);

    // 创建设置选项
    create_settings_option(options_cont, LV_SYMBOL_IMAGE, 
                          "Display", "Brightness and screen",
                          SETTINGS_DISPLAY);

    create_settings_option(options_cont, LV_SYMBOL_WIFI,
                          "Wi-Fi", "Wireless networks",
                          SETTINGS_WIFI);

    create_settings_option(options_cont, LV_SYMBOL_BLUETOOTH,
                          "Bluetooth", "Paired devices",
                          SETTINGS_BLUETOOTH);
    
    create_settings_option(options_cont, LV_SYMBOL_USB,
                          "USB Devices", "Mouse, keyboard and storage",
                          SETTINGS_USB);
}

lv_obj_t* ui_settings_create(lv_obj_t *parent)
{
    // 创建500x500的窗口（居中显示）
    settings_window = lv_obj_create(parent);
    lv_obj_set_size(settings_window, 500, 500);
    lv_obj_center(settings_window);
    
    lv_obj_clear_flag(settings_window, LV_OBJ_FLAG_SCROLLABLE);  // 禁用滚动
    lv_obj_set_style_max_width(settings_window, 500, 0);   // 固定最大宽度
    lv_obj_set_style_max_height(settings_window, 500, 0);  // 固定最大高度
    lv_obj_set_style_min_width(settings_window, 500, 0);   // 固定最小宽度
    lv_obj_set_style_min_height(settings_window, 500, 0);  // 固定最小高度
    
    // 窗口样式
    lv_obj_set_style_bg_color(settings_window, lv_color_hex(UBUNTU_DARK), 0);
    lv_obj_set_style_border_width(settings_window, 2, 0);
    lv_obj_set_style_border_color(settings_window, lv_color_hex(0x404040), 0);
    lv_obj_set_style_radius(settings_window, 12, 0);
    lv_obj_set_style_shadow_width(settings_window, 30, 0);
    lv_obj_set_style_shadow_color(settings_window, lv_color_black(), 0);
    lv_obj_set_style_shadow_opa(settings_window, LV_OPA_50, 0);
    lv_obj_set_style_pad_all(settings_window, 0, 0);
    
    // 默认隐藏
    lv_obj_add_flag(settings_window, LV_OBJ_FLAG_HIDDEN);

    create_main_page();

    ESP_LOGI(TAG, "Draggable settings window created (500x500)");
    return settings_window;
}

void ui_settings_show(void)
{
    if (settings_window) {
        lv_obj_clear_flag(settings_window, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(settings_window);  // 置顶显示
        ui_settings_navigate_to(SETTINGS_MAIN);
        ESP_LOGI(TAG, "Settings window shown");
    }
}

void ui_settings_hide(void)
{
    if (settings_window) {
        lv_obj_add_flag(settings_window, LV_OBJ_FLAG_HIDDEN);
        current_page = SETTINGS_MAIN;
        ESP_LOGI(TAG, "Settings window hidden");
    }
}

void ui_settings_navigate_to(settings_page_t page)
{
    // 隐藏当前页面
    if (current_subpage) {
        lv_obj_del(current_subpage);
        current_subpage = NULL;
    }
    
    if (main_page) {
        lv_obj_add_flag(main_page, LV_OBJ_FLAG_HIDDEN);
    }

    current_page = page;

    // 显示对应页面
    switch (page) {
        case SETTINGS_MAIN:
            if (main_page) {
                lv_obj_clear_flag(main_page, LV_OBJ_FLAG_HIDDEN);
            }
            break;

        case SETTINGS_DISPLAY:
            current_subpage = settings_display_create(settings_window);
            break;

        case SETTINGS_WIFI:
            current_subpage = settings_wifi_create(settings_window);
            break;

        case SETTINGS_BLUETOOTH:
            current_subpage = settings_bluetooth_create(settings_window);
            break;
        case SETTINGS_USB:
            current_subpage = settings_usb_create(settings_window);
            break;
    }

    ESP_LOGI(TAG, "Navigated to page: %d", page);
}