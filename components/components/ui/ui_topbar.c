#include "ui_topbar.h"
#include "ui.h"
#include "ui_settings.h"
#include "settings_wifi.h"
#include <stdio.h>
#include <time.h>

static lv_obj_t *topbar_obj = NULL;
static lv_obj_t *time_label = NULL;
static lv_obj_t *wifi_icon = NULL;
static lv_timer_t *time_update_timer = NULL;
static int current_wifi_status = 0; // 0=WIFI_STATUS_DISCONNECTED
static void (*settings_callback)(void) = NULL;

static void activities_btn_cb(lv_event_t *e)
{
    // Activities按钮点击事件
    lv_obj_t *label = lv_event_get_user_data(e);
    // TODO: 显示应用程序概览
}

static void system_icon_cb(lv_event_t *e)
{
    // 系统图标点击 - 打开设置界面
    if (settings_callback) {
        settings_callback();
    } else {
        ui_settings_show();
    }
}

static void update_time_cb(lv_timer_t *timer)
{
    time_t now;
    struct tm timeinfo;
    char time_str[32];
    
    time(&now);
    localtime_r(&now, &timeinfo);
    strftime(time_str, sizeof(time_str), "%a %b %d  %H:%M", &timeinfo);
    
    if (time_label) {
        lv_label_set_text(time_label, time_str);
    }
}

lv_obj_t* ui_topbar_create(lv_obj_t *parent)
{
    // 创建顶部栏容器
    topbar_obj = lv_obj_create(parent);
    lv_obj_set_size(topbar_obj, SCREEN_WIDTH, TOPBAR_HEIGHT);
    lv_obj_set_pos(topbar_obj, 0, 0);
    lv_obj_set_style_bg_color(topbar_obj, lv_color_hex(UBUNTU_DARK), 0);
    lv_obj_set_style_border_width(topbar_obj, 0, 0);
    lv_obj_set_style_radius(topbar_obj, 0, 0);
    lv_obj_set_style_pad_all(topbar_obj, 0, 0);
    lv_obj_clear_flag(topbar_obj, LV_OBJ_FLAG_SCROLLABLE);

    // Activities 按钮（左侧）
    lv_obj_t *activities_btn = lv_btn_create(topbar_obj);
    lv_obj_set_size(activities_btn, 90, TOPBAR_HEIGHT - 4);
    lv_obj_set_pos(activities_btn, 8, 2);
    lv_obj_set_style_bg_color(activities_btn, lv_color_hex(UBUNTU_DARK), 0);
    lv_obj_set_style_bg_color(activities_btn, lv_color_hex(0x404040), LV_STATE_PRESSED);
    lv_obj_set_style_border_width(activities_btn, 0, 0);
    lv_obj_set_style_radius(activities_btn, 4, 0);
    lv_obj_set_style_shadow_width(activities_btn, 0, 0);

    lv_obj_t *activities_label = lv_label_create(activities_btn);
    lv_label_set_text(activities_label, "Activities");
    lv_obj_set_style_text_color(activities_label, lv_color_white(), 0);
    lv_obj_center(activities_label);
    
    lv_obj_add_event_cb(activities_btn, activities_btn_cb, LV_EVENT_CLICKED, activities_label);

    // 时间显示（中间）
    time_label = lv_label_create(topbar_obj);
    lv_label_set_text(time_label, "Mon Jan 13  14:30");
    lv_obj_set_style_text_color(time_label, lv_color_white(), 0);
    lv_obj_align(time_label, LV_ALIGN_TOP_MID, 0, 8);

    // 系统图标区域（右侧）
    lv_obj_t *system_icons = lv_obj_create(topbar_obj);
    lv_obj_set_size(system_icons, 180, TOPBAR_HEIGHT);
    lv_obj_align(system_icons, LV_ALIGN_TOP_RIGHT, 0, 0);
    lv_obj_set_style_bg_opa(system_icons, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(system_icons, 0, 0);
    lv_obj_set_style_pad_all(system_icons, 0, 0);
    lv_obj_set_flex_flow(system_icons, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(system_icons, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    // WiFi图标按钮（可点击打开设置）
    lv_obj_t *wifi_btn = lv_btn_create(system_icons);
    lv_obj_set_size(wifi_btn, 40, TOPBAR_HEIGHT - 4);
    lv_obj_set_style_bg_opa(wifi_btn, LV_OPA_TRANSP, 0);
    lv_obj_set_style_bg_color(wifi_btn, lv_color_hex(0x404040), LV_STATE_PRESSED);
    lv_obj_set_style_border_width(wifi_btn, 0, 0);
    lv_obj_set_style_radius(wifi_btn, 4, 0);
    lv_obj_set_style_shadow_width(wifi_btn, 0, 0);

    wifi_icon = lv_label_create(wifi_btn);
    lv_label_set_text(wifi_icon, LV_SYMBOL_WIFI);  // 默认断开状态
    lv_obj_set_style_text_color(wifi_icon, lv_color_hex(0x888888), 0);
    lv_obj_center(wifi_icon);

    lv_obj_add_event_cb(wifi_btn, system_icon_cb, LV_EVENT_CLICKED, NULL);

    // 音量图标按钮
    lv_obj_t *volume_btn = lv_btn_create(system_icons);
    lv_obj_set_size(volume_btn, 40, TOPBAR_HEIGHT - 4);
    lv_obj_set_style_bg_opa(volume_btn, LV_OPA_TRANSP, 0);
    lv_obj_set_style_bg_color(volume_btn, lv_color_hex(0x404040), LV_STATE_PRESSED);
    lv_obj_set_style_border_width(volume_btn, 0, 0);
    lv_obj_set_style_radius(volume_btn, 4, 0);
    lv_obj_set_style_shadow_width(volume_btn, 0, 0);

    lv_obj_t *volume_icon = lv_label_create(volume_btn);
    lv_label_set_text(volume_icon, LV_SYMBOL_VOLUME_MAX);
    lv_obj_set_style_text_color(volume_icon, lv_color_white(), 0);
    lv_obj_center(volume_icon);

    lv_obj_add_event_cb(volume_btn, system_icon_cb, LV_EVENT_CLICKED, NULL);

    // 设置图标按钮
    lv_obj_t *settings_btn = lv_btn_create(system_icons);
    lv_obj_set_size(settings_btn, 40, TOPBAR_HEIGHT - 4);
    lv_obj_set_style_bg_opa(settings_btn, LV_OPA_TRANSP, 0);
    lv_obj_set_style_bg_color(settings_btn, lv_color_hex(0x404040), LV_STATE_PRESSED);
    lv_obj_set_style_border_width(settings_btn, 0, 0);
    lv_obj_set_style_radius(settings_btn, 4, 0);
    lv_obj_set_style_shadow_width(settings_btn, 0, 0);

    lv_obj_t *settings_icon = lv_label_create(settings_btn);
    lv_label_set_text(settings_icon, LV_SYMBOL_SETTINGS);
    lv_obj_set_style_text_color(settings_icon, lv_color_white(), 0);
    lv_obj_center(settings_icon);

    lv_obj_add_event_cb(settings_btn, system_icon_cb, LV_EVENT_CLICKED, NULL);

    // 电源图标按钮
    lv_obj_t *power_btn = lv_btn_create(system_icons);
    lv_obj_set_size(power_btn, 40, TOPBAR_HEIGHT - 4);
    lv_obj_set_style_bg_opa(power_btn, LV_OPA_TRANSP, 0);
    lv_obj_set_style_bg_color(power_btn, lv_color_hex(0x404040), LV_STATE_PRESSED);
    lv_obj_set_style_border_width(power_btn, 0, 0);
    lv_obj_set_style_radius(power_btn, 4, 0);
    lv_obj_set_style_shadow_width(power_btn, 0, 0);

    lv_obj_t *power_icon = lv_label_create(power_btn);
    lv_label_set_text(power_icon, LV_SYMBOL_POWER);
    lv_obj_set_style_text_color(power_icon, lv_color_white(), 0);
    lv_obj_center(power_icon);

    lv_obj_add_event_cb(power_btn, system_icon_cb, LV_EVENT_CLICKED, NULL);

    // 启动定时器更新时间（每秒更新）
    time_update_timer = lv_timer_create(update_time_cb, 1000, NULL);
    update_time_cb(time_update_timer);  // 立即更新一次

    return topbar_obj;
}

void ui_topbar_update_time(const char *time_str)
{
    if (time_label) {
        lv_label_set_text(time_label, time_str);
    }
}

void ui_topbar_update_wifi_status(int status)
{
    if (!wifi_icon) return;

    current_wifi_status = status;

    switch (status) {
        case WIFI_STATUS_DISCONNECTED:
            // 未连接 - 灰色图标
            lv_label_set_text(wifi_icon, LV_SYMBOL_WIFI);
            lv_obj_set_style_text_color(wifi_icon, lv_color_hex(0x888888), 0);
            break;

        case WIFI_STATUS_CONNECTING:
            // 连接中 - 橙色图标
            lv_label_set_text(wifi_icon, LV_SYMBOL_WIFI);
            lv_obj_set_style_text_color(wifi_icon, lv_color_hex(UBUNTU_ORANGE), 0);
            break;

        case WIFI_STATUS_CONNECTED:
            // 已连接 - 白色图标
            lv_label_set_text(wifi_icon, LV_SYMBOL_WIFI);
            lv_obj_set_style_text_color(wifi_icon, lv_color_white(), 0);
            break;
    }
}

void ui_topbar_set_settings_callback(void (*callback)(void))
{
    settings_callback = callback;
}