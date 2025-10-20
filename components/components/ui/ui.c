#include "ui.h"
#include "ui_topbar.h"
#include "ui_dock.h"
#include "ui_desktop.h"
#include "ui_settings.h"
#include "esp_log.h"

static const char *TAG = "UI";

static lv_obj_t *main_screen = NULL;
static lv_obj_t *desktop_area = NULL;
static lv_obj_t *topbar = NULL;
static lv_obj_t *dock = NULL;
static lv_obj_t *settings = NULL;

void ui_init(void)
{
    ESP_LOGI(TAG, "Initializing Ubuntu UI...");

    // 创建主屏幕
    main_screen = lv_scr_act();
    lv_obj_set_style_bg_color(main_screen, lv_color_hex(0x300A24), 0);  // Ubuntu紫色背景

    lv_obj_set_size(main_screen, SCREEN_WIDTH, SCREEN_HEIGHT);
    lv_obj_clear_flag(main_screen, LV_OBJ_FLAG_SCROLLABLE);  // 禁用滚动
    
    // 创建桌面区域（在底层）
    desktop_area = ui_desktop_create(main_screen);
    
    // 创建Dock（左侧）
    dock = ui_dock_create(main_screen);
    
    // 创建顶部栏（最上层）
    topbar = ui_topbar_create(main_screen);
    
    // 创建设置界面（默认隐藏）
    settings = ui_settings_create(main_screen);
    
    ESP_LOGI(TAG, "Ubuntu UI initialized successfully");
}

void ui_deinit(void)
{
    if (main_screen) {
        lv_obj_clean(main_screen);
        main_screen = NULL;
        desktop_area = NULL;
        topbar = NULL;
        dock = NULL;
        settings = NULL;
    }
}

lv_obj_t* ui_get_desktop(void)
{
    return desktop_area;
}

lv_obj_t* ui_get_topbar(void)
{
    return topbar;
}

lv_obj_t* ui_get_dock(void)
{
    return dock;
}

lv_obj_t* ui_get_settings(void)
{
    return settings;
}