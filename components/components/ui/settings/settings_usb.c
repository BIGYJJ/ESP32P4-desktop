#include "settings_usb.h"
#include "ui_settings.h"
#include "ui.h"
#include "usb_mouse_driver.h"
#include "lvgl_mouse_input.h"
#include "esp_log.h"
#include <stdio.h>

static const char *TAG = "SETTINGS_USB";

static lv_obj_t *usb_page = NULL;
static lv_obj_t *status_label = NULL;
static lv_obj_t *device_info_label = NULL;
static lv_obj_t *cursor_switch = NULL;
static lv_obj_t *test_area = NULL;
static lv_obj_t *cursor_pos_label = NULL;

static lv_timer_t *update_timer = NULL;

// 返回主设置页面
static void back_btn_cb(lv_event_t *e)
{
    ui_settings_navigate_to(SETTINGS_MAIN);
}

// 光标开关切换
static void cursor_switch_cb(lv_event_t *e)
{
    lv_obj_t *sw = lv_event_get_target(e);
    
    if (lv_obj_has_state(sw, LV_STATE_CHECKED)) {
        ESP_LOGI(TAG, "Show cursor enabled");
    } else {
        ESP_LOGI(TAG, "Show cursor disabled");
    }
}

// 定时更新设备状态
static void update_status_timer_cb(lv_timer_t *timer)
{
    if (!status_label || !device_info_label) return;
    
    // 更新连接状态
    bool connected = usb_mouse_is_connected();
    
    if (connected) {
        lv_label_set_text(status_label, "#00ff00 " LV_SYMBOL_OK " Connected#");
        
        // ⭐ 获取设备信息（使用新类型）
        mouse_device_info_t info;
        if (usb_mouse_get_device_info(&info) == ESP_OK) {
            char info_text[256];
            snprintf(info_text, sizeof(info_text),
                    "Vendor ID: 0x%04X\n"
                    "Product ID: 0x%04X\n"
                    "Manufacturer: %s\n"
                    "Product: %s",
                    info.vid, info.pid,
                    info.manufacturer, info.product);
            lv_label_set_text(device_info_label, info_text);
        }
    } else {
        lv_label_set_text(status_label, "#888888 " LV_SYMBOL_CLOSE " No device#");
        lv_label_set_text(device_info_label, "Please connect a USB mouse");
    }
    
    // 更新光标位置显示
    if (cursor_pos_label && connected) {
        lv_coord_t x, y;
        lvgl_mouse_get_position(&x, &y);
        
        char pos_text[64];
        snprintf(pos_text, sizeof(pos_text), "Cursor: (%ld, %ld)", x, y);
        lv_label_set_text(cursor_pos_label, pos_text);
    }
}

// 创建信息卡片
static lv_obj_t* create_info_card(lv_obj_t *parent, const char *title)
{
    lv_obj_t *card = lv_obj_create(parent);
    lv_obj_set_size(card, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_color(card, lv_color_hex(0x3A3A3A), 0);
    lv_obj_set_style_border_width(card, 0, 0);
    lv_obj_set_style_radius(card, 8, 0);
    lv_obj_set_style_pad_all(card, 15, 0);
    
    // 标题
    lv_obj_t *title_label = lv_label_create(card);
    lv_label_set_text(title_label, title);
    lv_obj_set_style_text_color(title_label, lv_color_white(), 0);
    lv_obj_set_style_text_font(title_label, &lv_font_montserrat_14, 0);
    lv_obj_align(title_label, LV_ALIGN_TOP_LEFT, 0, 0);
    
    return card;
}

lv_obj_t* settings_usb_create(lv_obj_t *parent)
{
    usb_page = lv_obj_create(parent);
    lv_obj_set_size(usb_page, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(usb_page, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(usb_page, 0, 0);
    lv_obj_set_style_pad_all(usb_page, 15, 0);

    /* ========== 标题栏 ========== */
    lv_obj_t *header = lv_obj_create(usb_page);
    lv_obj_set_size(header, LV_PCT(100), 50);
    lv_obj_set_style_bg_color(header, lv_color_hex(0x2C2C2C), 0);
    lv_obj_set_style_border_width(header, 0, 0);
    lv_obj_set_style_radius(header, 8, 0);
    lv_obj_set_style_pad_all(header, 12, 0);
    lv_obj_align(header, LV_ALIGN_TOP_MID, 0, 0);

    // 返回按钮
    lv_obj_t *back_btn = lv_btn_create(header);
    lv_obj_set_size(back_btn, 30, 30);
    lv_obj_set_style_bg_color(back_btn, lv_color_hex(0x404040), 0);
    lv_obj_set_style_border_width(back_btn, 0, 0);
    lv_obj_set_style_radius(back_btn, 15, 0);
    lv_obj_align(back_btn, LV_ALIGN_LEFT_MID, 0, 0);

    lv_obj_t *back_icon = lv_label_create(back_btn);
    lv_label_set_text(back_icon, LV_SYMBOL_LEFT);
    lv_obj_set_style_text_color(back_icon, lv_color_white(), 0);
    lv_obj_center(back_icon);

    lv_obj_add_event_cb(back_btn, back_btn_cb, LV_EVENT_CLICKED, NULL);

    // 标题
    lv_obj_t *title = lv_label_create(header);
    lv_label_set_text(title, LV_SYMBOL_USB " USB Devices");
    lv_obj_set_style_text_color(title, lv_color_white(), 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
    lv_obj_align(title, LV_ALIGN_LEFT_MID, 45, 0);

    /* ========== 内容区域 ========== */
    lv_obj_t *content = lv_obj_create(usb_page);
    lv_obj_set_size(content, LV_PCT(100), 380);
    lv_obj_set_pos(content, 0, 60);
    lv_obj_set_style_bg_color(content, lv_color_hex(0x2C2C2C), 0);
    lv_obj_set_style_border_width(content, 0, 0);
    lv_obj_set_style_radius(content, 8, 0);
    lv_obj_set_style_pad_all(content, 10, 0);
    lv_obj_set_style_pad_row(content, 10, 0);
    lv_obj_set_flex_flow(content, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scrollbar_mode(content, LV_SCROLLBAR_MODE_AUTO);

    /* ========== 连接状态卡片 ========== */
    lv_obj_t *status_card = create_info_card(content, "Connection Status");
    
    status_label = lv_label_create(status_card);
    lv_label_set_text(status_label, "#888888 " LV_SYMBOL_CLOSE " No device#");
    lv_obj_set_style_text_color(status_label, lv_color_white(), 0);
    lv_obj_set_style_text_color(status_label, lv_color_hex(0x00ff00), 0);
    lv_obj_set_pos(status_label, 0, 30);

    /* ========== 设备信息卡片 ========== */
    lv_obj_t *info_card = create_info_card(content, "Device Information");
    
    device_info_label = lv_label_create(info_card);
    lv_label_set_text(device_info_label, "Please connect a USB mouse");
    lv_obj_set_style_text_color(device_info_label, lv_color_hex(0xAAAAAA), 0);
    lv_obj_set_style_text_font(device_info_label, &lv_font_montserrat_12, 0);
    lv_obj_set_pos(device_info_label, 0, 30);

    /* ========== 光标设置卡片 ========== */
    lv_obj_t *cursor_card = create_info_card(content, "Cursor Settings");
    
    lv_obj_t *cursor_cont = lv_obj_create(cursor_card);
    lv_obj_set_size(cursor_cont, LV_PCT(100), 40);
    lv_obj_set_pos(cursor_cont, 0, 30);
    lv_obj_set_style_bg_opa(cursor_cont, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(cursor_cont, 0, 0);
    lv_obj_set_style_pad_all(cursor_cont, 0, 0);
    
    lv_obj_t *cursor_label = lv_label_create(cursor_cont);
    lv_label_set_text(cursor_label, "Show Cursor");
    lv_obj_set_style_text_color(cursor_label, lv_color_white(), 0);
    lv_obj_align(cursor_label, LV_ALIGN_LEFT_MID, 0, 0);
    
    cursor_switch = lv_switch_create(cursor_cont);
    lv_obj_add_state(cursor_switch, LV_STATE_CHECKED);
    lv_obj_align(cursor_switch, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_add_event_cb(cursor_switch, cursor_switch_cb, LV_EVENT_VALUE_CHANGED, NULL);

    /* ========== 光标位置显示 ========== */
    cursor_pos_label = lv_label_create(cursor_card);
    lv_label_set_text(cursor_pos_label, "Cursor: (0, 0)");
    lv_obj_set_style_text_color(cursor_pos_label, lv_color_hex(0x888888), 0);
    lv_obj_set_style_text_font(cursor_pos_label, &lv_font_montserrat_12, 0);
    lv_obj_set_pos(cursor_pos_label, 0, 75);

    /* ========== 测试区域 ========== */
    lv_obj_t *test_card = create_info_card(content, "Mouse Test Area");
    
    test_area = lv_obj_create(test_card);
    lv_obj_set_size(test_area, LV_PCT(100), 80);
    lv_obj_set_pos(test_area, 0, 30);
    lv_obj_set_style_bg_color(test_area, lv_color_hex(0x505050), 0);
    lv_obj_set_style_border_width(test_area, 2, 0);
    lv_obj_set_style_border_color(test_area, lv_color_hex(UBUNTU_ORANGE), 0);
    lv_obj_set_style_radius(test_area, 4, 0);
    
    lv_obj_t *test_hint = lv_label_create(test_area);
    lv_label_set_text(test_hint, "Move mouse over this area to test");
    lv_obj_set_style_text_color(test_hint, lv_color_hex(0xAAAAAA), 0);
    lv_obj_center(test_hint);

    /* ========== 启动定时器更新状态 ========== */
    update_timer = lv_timer_create(update_status_timer_cb, 500, NULL);
    update_status_timer_cb(update_timer);

    ESP_LOGI(TAG, "USB settings page created");
    return usb_page;
}

void settings_usb_delete(void)
{
    if (update_timer) {
        lv_timer_del(update_timer);
        update_timer = NULL;
    }
    
    if (usb_page) {
        lv_obj_del(usb_page);
        usb_page = NULL;
    }
    
    status_label = NULL;
    device_info_label = NULL;
    cursor_switch = NULL;
    test_area = NULL;
    cursor_pos_label = NULL;
}