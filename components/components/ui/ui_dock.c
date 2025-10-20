#include "ui_dock.h"
#include "ui.h"
#include "ui_settings.h"
#include "esp_log.h"

static const char *TAG = "UI_DOCK";
static lv_obj_t *dock_obj = NULL;

typedef struct {
    const char *icon;
    const char *name;
    bool is_settings;
} app_info_t;

static const app_info_t apps[] = {
    {LV_SYMBOL_HOME, "Files", false},
    {LV_SYMBOL_SETTINGS, "Settings", true},
    {LV_SYMBOL_IMAGE, "Photos", false},
    {LV_SYMBOL_VIDEO, "Videos", false},
    {LV_SYMBOL_AUDIO, "Music", false},
    {LV_SYMBOL_EDIT, "Text Editor", false},
    {LV_SYMBOL_WIFI, "Network", false},
    {LV_SYMBOL_USB, "Storage", false},
};

static void app_btn_cb(lv_event_t *e)
{
    app_info_t *app = (app_info_t *)lv_event_get_user_data(e);
    ESP_LOGI(TAG, "App clicked: %s", app->name);
    
    // 如果是设置按钮，打开设置界面
    if (app->is_settings) {
        ui_settings_show();
    } else {
        // TODO: 启动其他应用程序
    }
}

static lv_obj_t* create_app_icon(lv_obj_t *parent, const app_info_t *app)
{
    // 创建应用按钮
    lv_obj_t *btn = lv_btn_create(parent);
    lv_obj_set_size(btn, DOCK_WIDTH - 8, DOCK_WIDTH - 8);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0x404040), 0);
    lv_obj_set_style_bg_color(btn, lv_color_hex(UBUNTU_ORANGE), LV_STATE_PRESSED);
    lv_obj_set_style_border_width(btn, 0, 0);
    lv_obj_set_style_radius(btn, 8, 0);
    lv_obj_set_style_shadow_width(btn, 2, 0);
    lv_obj_set_style_shadow_color(btn, lv_color_black(), 0);
    lv_obj_set_style_shadow_ofs_y(btn, 2, 0);

    // 图标标签
    lv_obj_t *icon_label = lv_label_create(btn);
    lv_label_set_text(icon_label, app->icon);
    lv_obj_set_style_text_color(icon_label, lv_color_white(), 0);
    lv_obj_set_style_text_font(icon_label, &lv_font_montserrat_24, 0);
    lv_obj_center(icon_label);

    lv_obj_add_event_cb(btn, app_btn_cb, LV_EVENT_CLICKED, (void *)app);

    return btn;
}

lv_obj_t* ui_dock_create(lv_obj_t *parent)
{
    // 创建Dock容器
    dock_obj = lv_obj_create(parent);
    lv_obj_set_size(dock_obj, DOCK_WIDTH, SCREEN_HEIGHT - TOPBAR_HEIGHT);
    lv_obj_set_pos(dock_obj, 0, TOPBAR_HEIGHT);
    lv_obj_set_style_bg_color(dock_obj, lv_color_hex(UBUNTU_SIDEBAR), 0);
    lv_obj_set_style_border_width(dock_obj, 0, 0);
    lv_obj_set_style_radius(dock_obj, 0, 0);
    lv_obj_set_style_pad_all(dock_obj, 4, 0);
    lv_obj_set_style_pad_row(dock_obj, 8, 0);
    
    // 设置flex布局（垂直排列）
    lv_obj_set_flex_flow(dock_obj, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(dock_obj, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    // 添加应用图标
    for (int i = 0; i < sizeof(apps) / sizeof(apps[0]); i++) {
        create_app_icon(dock_obj, &apps[i]);
    }

    // 在底部添加显示应用程序按钮
    lv_obj_t *show_apps_btn = lv_btn_create(dock_obj);
    lv_obj_set_size(show_apps_btn, DOCK_WIDTH - 8, DOCK_WIDTH - 8);
    lv_obj_set_style_bg_color(show_apps_btn, lv_color_hex(0x404040), 0);
    lv_obj_set_style_border_width(show_apps_btn, 0, 0);
    lv_obj_set_style_radius(show_apps_btn, 8, 0);
    
    // 添加9个小点代表应用网格
    lv_obj_t *grid_icon = lv_obj_create(show_apps_btn);
    lv_obj_set_size(grid_icon, 30, 30);
    lv_obj_center(grid_icon);
    lv_obj_set_style_bg_opa(grid_icon, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(grid_icon, 0, 0);
    lv_obj_set_style_pad_all(grid_icon, 0, 0);
    
    for (int i = 0; i < 9; i++) {
        lv_obj_t *dot = lv_obj_create(grid_icon);
        lv_obj_set_size(dot, 6, 6);
        lv_obj_set_pos(dot, (i % 3) * 10, (i / 3) * 10);
        lv_obj_set_style_bg_color(dot, lv_color_white(), 0);
        lv_obj_set_style_border_width(dot, 0, 0);
        lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    }

    return dock_obj;
}

void ui_dock_add_app(const char *icon, const char *name)
{
    // 动态添加应用（可选功能）
    if (!dock_obj) return;
    
    app_info_t app = {icon, name, false};
    create_app_icon(dock_obj, &app);
}