#include "settings_display.h"
#include "ui_settings.h"
#include "ui.h"
#include "esp_log.h"
#include "bsp/display.h"


static const char *TAG = "SETTINGS_DISPLAY";

static lv_obj_t *display_page = NULL;
static lv_obj_t *brightness_slider = NULL;
static lv_obj_t *brightness_value_label = NULL;
static lv_obj_t *brightness_overlay = NULL;  // 用于软件模拟亮度
static uint8_t current_brightness = 80;

// 软件模拟亮度调节（覆盖黑色半透明层）
static void simulate_brightness(uint8_t brightness)
{
    if (!brightness_overlay) {
        // 创建全屏黑色覆盖层
        lv_obj_t *screen = lv_scr_act();
        brightness_overlay = lv_obj_create(screen);
        lv_obj_set_size(brightness_overlay, SCREEN_WIDTH, SCREEN_HEIGHT);
        lv_obj_set_pos(brightness_overlay, 0, 0);
        lv_obj_set_style_bg_color(brightness_overlay, lv_color_black(), 0);
        lv_obj_set_style_border_width(brightness_overlay, 0, 0);
        lv_obj_set_style_radius(brightness_overlay, 0, 0);
        lv_obj_add_flag(brightness_overlay, LV_OBJ_FLAG_CLICKABLE);  // 阻止点击穿透
        lv_obj_move_background(brightness_overlay);
    }
    
    // 亮度0-100转换为透明度100-0 (亮度越高，黑色越透明)
    uint8_t opacity = 100 - brightness;
    lv_opa_t opa = (lv_opa_t)((opacity * 255) / 100);
    lv_obj_set_style_bg_opa(brightness_overlay, opa, 0);
    
    ESP_LOGI(TAG, "Simulated brightness: %d%% (opacity: %d)", brightness, opacity);
}

// 亮度滑块变化回调
static void brightness_slider_cb(lv_event_t *e)
{
    lv_obj_t *slider = lv_event_get_target(e);
    int32_t value = lv_slider_get_value(slider);
    
    current_brightness = (uint8_t)value;
    
    // 更新显示的亮度值
    char buf[8];
    lv_snprintf(buf, sizeof(buf), "%d%%", current_brightness);
    lv_label_set_text(brightness_value_label, buf);
    
    // 尝试硬件调节
  
    bsp_display_brightness_set(current_brightness);
    ESP_LOGI(TAG, "Hardware brightness set to: %d%%", current_brightness);
  
}

// 返回按钮回调
static void back_btn_cb(lv_event_t *e)
{
    ui_settings_navigate_to(SETTINGS_MAIN);
}

// 亮度预设按钮
static void brightness_preset_cb(lv_event_t *e)
{
    uint8_t preset = (uint8_t)(uintptr_t)lv_event_get_user_data(e);
    settings_display_set_brightness(preset);
    ESP_LOGI(TAG, "Brightness preset: %d%%", preset);
}

lv_obj_t* settings_display_create(lv_obj_t *parent)
{

    esp_err_t ret = bsp_display_brightness_init();
    if (ret == ESP_OK) {
        ret = bsp_display_backlight_on();  // 打开背光
        if (ret == ESP_OK) {
            ESP_LOGI(TAG, "Hardware brightness control initialized");
        }
    }

    display_page = lv_obj_create(parent);
    lv_obj_set_size(display_page, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(display_page, lv_color_hex(UBUNTU_DARK), 0);
    lv_obj_set_style_border_width(display_page, 0, 0);
    lv_obj_set_style_radius(display_page, 0, 0);
    lv_obj_set_style_pad_all(display_page, 15, 0);

    // 标题栏
    lv_obj_t *header = lv_obj_create(display_page);
    lv_obj_set_size(header, LV_PCT(100), 50);
    lv_obj_set_style_bg_color(header, lv_color_hex(0x2C2C2C), 0);
    lv_obj_set_style_border_width(header, 0, 0);
    lv_obj_set_style_radius(header, 8, 0);
    lv_obj_set_style_pad_all(header, 12, 0);
    lv_obj_align(header, LV_ALIGN_TOP_MID, 0, 0);

    // 返回按钮
    lv_obj_t *back_btn = lv_btn_create(header);
    lv_obj_set_size(back_btn, 35, 35);
    lv_obj_set_style_bg_color(back_btn, lv_color_hex(0x404040), 0);
    lv_obj_set_style_border_width(back_btn, 0, 0);
    lv_obj_set_style_radius(back_btn, 18, 0);
    lv_obj_align(back_btn, LV_ALIGN_LEFT_MID, 0, 0);

    lv_obj_t *back_icon = lv_label_create(back_btn);
    lv_label_set_text(back_icon, LV_SYMBOL_LEFT);
    lv_obj_set_style_text_color(back_icon, lv_color_white(), 0);
    lv_obj_center(back_icon);

    lv_obj_add_event_cb(back_btn, back_btn_cb, LV_EVENT_CLICKED, NULL);

    // 标题
    lv_obj_t *title = lv_label_create(header);
    lv_label_set_text(title, LV_SYMBOL_IMAGE " Display");
    lv_obj_set_style_text_color(title, lv_color_white(), 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
    lv_obj_align(title, LV_ALIGN_CENTER, 0, 0);

    // 内容区域
    lv_obj_t *content = lv_obj_create(display_page);
    lv_obj_set_size(content, LV_PCT(100), 400);
    lv_obj_set_pos(content, 0, 60);
    lv_obj_set_style_bg_color(content, lv_color_hex(0x2C2C2C), 0);
    lv_obj_set_style_border_width(content, 0, 0);
    lv_obj_set_style_radius(content, 8, 0);
    lv_obj_set_style_pad_all(content, 20, 0);

    // 亮度设置区域
    lv_obj_t *brightness_cont = lv_obj_create(content);
    lv_obj_set_size(brightness_cont, LV_PCT(100), 140);
    lv_obj_set_style_bg_color(brightness_cont, lv_color_hex(0x3A3A3A), 0);
    lv_obj_set_style_border_width(brightness_cont, 0, 0);
    lv_obj_set_style_radius(brightness_cont, 8, 0);
    lv_obj_set_style_pad_all(brightness_cont, 18, 0);
    lv_obj_align(brightness_cont, LV_ALIGN_TOP_MID, 0, 0);

    // 亮度图标和标签
    lv_obj_t *brightness_icon = lv_label_create(brightness_cont);
    lv_label_set_text(brightness_icon, LV_SYMBOL_IMAGE);
    lv_obj_set_style_text_color(brightness_icon, lv_color_white(), 0);
    lv_obj_set_style_text_font(brightness_icon, &lv_font_montserrat_20, 0);
    lv_obj_align(brightness_icon, LV_ALIGN_TOP_LEFT, 0, 0);

    lv_obj_t *brightness_label = lv_label_create(brightness_cont);
    lv_label_set_text(brightness_label, "Brightness");
    lv_obj_set_style_text_color(brightness_label, lv_color_white(), 0);
    lv_obj_set_style_text_font(brightness_label, &lv_font_montserrat_16, 0);
    lv_obj_align(brightness_label, LV_ALIGN_TOP_LEFT, 35, 3);

    // 亮度值显示
    brightness_value_label = lv_label_create(brightness_cont);
    char buf[8];
    lv_snprintf(buf, sizeof(buf), "%d%%", current_brightness);
    lv_label_set_text(brightness_value_label, buf);
    lv_obj_set_style_text_color(brightness_value_label, lv_color_hex(UBUNTU_ORANGE), 0);
    lv_obj_set_style_text_font(brightness_value_label, &lv_font_montserrat_18, 0);
    lv_obj_align(brightness_value_label, LV_ALIGN_TOP_RIGHT, 0, 3);

    // 亮度滑块
    brightness_slider = lv_slider_create(brightness_cont);
    lv_obj_set_size(brightness_slider, LV_PCT(100), 12);
    lv_obj_set_pos(brightness_slider, 0, 45);
    lv_slider_set_range(brightness_slider, 10, 100);  // 最低10%
    lv_slider_set_value(brightness_slider, current_brightness, LV_ANIM_OFF);
    
    lv_obj_set_style_bg_color(brightness_slider, lv_color_hex(0x505050), 0);
    lv_obj_set_style_bg_color(brightness_slider, lv_color_hex(UBUNTU_ORANGE), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(brightness_slider, lv_color_white(), LV_PART_KNOB);
    lv_obj_set_style_border_width(brightness_slider, 0, 0);
    lv_obj_set_style_radius(brightness_slider, 6, 0);
    
    lv_obj_add_event_cb(brightness_slider, brightness_slider_cb, LV_EVENT_VALUE_CHANGED, NULL);

    // 亮度快速预设按钮
    lv_obj_t *preset_cont = lv_obj_create(brightness_cont);
    lv_obj_set_size(preset_cont, LV_PCT(100), 35);
    lv_obj_align(preset_cont, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_bg_opa(preset_cont, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(preset_cont, 0, 0);
    lv_obj_set_style_pad_all(preset_cont, 0, 0);
    lv_obj_set_flex_flow(preset_cont, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(preset_cont, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    const char *preset_labels[] = {"25%", "50%", "75%", "100%"};
    uint8_t preset_values[] = {25, 50, 75, 100};

    for (int i = 0; i < 4; i++) {
        lv_obj_t *preset_btn = lv_btn_create(preset_cont);
        lv_obj_set_size(preset_btn, 60, 30);
        lv_obj_set_style_bg_color(preset_btn, lv_color_hex(0x505050), 0);
        lv_obj_set_style_bg_color(preset_btn, lv_color_hex(UBUNTU_ORANGE), LV_STATE_PRESSED);
        lv_obj_set_style_border_width(preset_btn, 0, 0);
        lv_obj_set_style_radius(preset_btn, 5, 0);

        lv_obj_t *label = lv_label_create(preset_btn);
        lv_label_set_text(label, preset_labels[i]);
        lv_obj_set_style_text_color(label, lv_color_white(), 0);
        lv_obj_set_style_text_font(label, &lv_font_montserrat_12, 0);
        lv_obj_center(label);

        lv_obj_add_event_cb(preset_btn, brightness_preset_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)preset_values[i]);
    }

    // 提示文本
    lv_obj_t *hint = lv_label_create(content);
    lv_label_set_text(hint, "Drag slider or tap preset buttons\n"
                           "Software simulation if hardware not supported");
    lv_obj_set_style_text_color(hint, lv_color_hex(0x888888), 0);
    lv_obj_set_style_text_font(hint, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_align(hint, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(hint, LV_ALIGN_TOP_MID, 0, 160);

    ESP_LOGI(TAG, "Display settings page created");

    // 立即应用当前亮度
    #ifndef CONFIG_BSP_DISPLAY_BRIGHTNESS_LEDC
        simulate_brightness(current_brightness);
    #endif

    return display_page;
}

void settings_display_set_brightness(uint8_t brightness)
{
    if (brightness < 10) brightness = 10;
    if (brightness > 100) brightness = 100;
    
    current_brightness = brightness;
    
    if (brightness_slider) {
        lv_slider_set_value(brightness_slider, brightness, LV_ANIM_ON);
    }
    
    if (brightness_value_label) {
        char buf[8];
        lv_snprintf(buf, sizeof(buf), "%d%%", brightness);
        lv_label_set_text(brightness_value_label, buf);
    }
    
   
    bsp_display_brightness_set(brightness);
    
    
    ESP_LOGI(TAG, "Brightness set to: %d%%", brightness);
}

uint8_t settings_display_get_brightness(void)
{
    return current_brightness;
}