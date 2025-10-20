#include "ui_desktop.h"
#include "ui.h"
#include "esp_log.h"

static const char *TAG = "UI_DESKTOP";
static lv_obj_t *desktop_obj = NULL;

static void desktop_icon_cb(lv_event_t *e)
{
    const char *name = (const char *)lv_event_get_user_data(e);
    ESP_LOGI(TAG, "Desktop icon clicked: %s", name);
    // TODO: 打开文件或应用
}

static void create_desktop_icon(lv_obj_t *parent, const char *icon, const char *name, int x, int y)
{
    // 创建图标容器
    lv_obj_t *icon_cont = lv_obj_create(parent);
    lv_obj_set_size(icon_cont, 80, 100);
    lv_obj_set_pos(icon_cont, x, y);
    lv_obj_set_style_bg_opa(icon_cont, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(icon_cont, 0, 0);
    lv_obj_set_style_pad_all(icon_cont, 0, 0);
    lv_obj_clear_flag(icon_cont, LV_OBJ_FLAG_SCROLLABLE);

    // 创建可点击按钮
    lv_obj_t *btn = lv_btn_create(icon_cont);
    lv_obj_set_size(btn, 64, 64);
    lv_obj_align(btn, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0x505050), 0);
    lv_obj_set_style_bg_opa(btn, LV_OPA_70, 0);
    lv_obj_set_style_border_width(btn, 0, 0);
    lv_obj_set_style_radius(btn, 8, 0);
    
    // 图标
    lv_obj_t *icon_label = lv_label_create(btn);
    lv_label_set_text(icon_label, icon);
    lv_obj_set_style_text_color(icon_label, lv_color_white(), 0);
    lv_obj_set_style_text_font(icon_label, &lv_font_montserrat_28, 0);
    lv_obj_center(icon_label);

    // 名称标签
    lv_obj_t *name_label = lv_label_create(icon_cont);
    lv_label_set_text(name_label, name);
    lv_obj_align(name_label, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_text_color(name_label, lv_color_white(), 0);
    lv_obj_set_style_text_align(name_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(name_label, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(name_label, 80);
    
    // 添加文本阴影效果
    lv_obj_set_style_text_opa(name_label, LV_OPA_90, 0);
    lv_obj_set_style_bg_color(name_label, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(name_label, LV_OPA_40, 0);
    lv_obj_set_style_radius(name_label, 4, 0);
    lv_obj_set_style_pad_all(name_label, 2, 0);

    lv_obj_add_event_cb(btn, desktop_icon_cb, LV_EVENT_CLICKED, (void *)name);
}

lv_obj_t* ui_desktop_create(lv_obj_t *parent)
{
    // 创建桌面区域
    desktop_obj = lv_obj_create(parent);
    lv_obj_set_size(desktop_obj, SCREEN_WIDTH - DOCK_WIDTH, SCREEN_HEIGHT - TOPBAR_HEIGHT);
    lv_obj_set_pos(desktop_obj, DOCK_WIDTH, TOPBAR_HEIGHT);
    
    // Ubuntu渐变紫色背景
    lv_obj_set_style_bg_color(desktop_obj, lv_color_hex(0x300A24), 0);
    lv_obj_set_style_bg_grad_color(desktop_obj, lv_color_hex(UBUNTU_AUBERGINE), 0);
    lv_obj_set_style_bg_grad_dir(desktop_obj, LV_GRAD_DIR_VER, 0);
    
    lv_obj_set_style_border_width(desktop_obj, 0, 0);
    lv_obj_set_style_radius(desktop_obj, 0, 0);
    lv_obj_set_style_pad_all(desktop_obj, 20, 0);
    lv_obj_clear_flag(desktop_obj, LV_OBJ_FLAG_SCROLLABLE);

    // 添加一些示例桌面图标
    create_desktop_icon(desktop_obj, LV_SYMBOL_HOME, "Home", 20, 20);
    create_desktop_icon(desktop_obj, LV_SYMBOL_FILE, "Documents", 120, 20);
    create_desktop_icon(desktop_obj, LV_SYMBOL_IMAGE, "Pictures", 220, 20);
    create_desktop_icon(desktop_obj, LV_SYMBOL_DOWNLOAD, "Downloads", 20, 140);

    // 添加Ubuntu logo/文字（可选）
    lv_obj_t *ubuntu_label = lv_label_create(desktop_obj);
    lv_label_set_text(ubuntu_label, "Ubuntu Desktop");
    lv_obj_align(ubuntu_label, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_text_color(ubuntu_label, lv_color_white(), 0);
    lv_obj_set_style_text_font(ubuntu_label, &lv_font_montserrat_32, 0);
    lv_obj_set_style_text_opa(ubuntu_label, LV_OPA_30, 0);

    return desktop_obj;
}

void ui_desktop_add_icon(const char *icon, const char *name, int x, int y)
{
    if (!desktop_obj) return;
    create_desktop_icon(desktop_obj, icon, name, x, y);
}