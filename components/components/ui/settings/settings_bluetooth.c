#include "settings_bluetooth.h"
#include "ui_settings.h"
#include "ui.h"
#include "ui_topbar.h"
#include "esp_log.h"
// #include "nvs_flash.h"  // 蓝牙功能已注释
// #include "nvs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include <string.h>
#include <inttypes.h>

// ⭐ ESP-Hosted模式：只需要Bluedroid API (已注释蓝牙功能)
// #include "esp_bt_main.h"
// #include "esp_gap_bt_api.h"
// #include "esp_bt_device.h"

static const char *TAG = "SETTINGS_BLUETOOTH";

// NVS配置 (已注释)
// static const char *NVS_NAMESPACE = "bt_config";
// static const char *NVS_PAIRED_PREFIX = "paired_";

// UI更新类型
typedef enum {
    UI_UPDATE_NONE = 0,
    UI_UPDATE_SCAN_DONE = 1,
    UI_UPDATE_DEVICE_FOUND = 2,
    UI_UPDATE_PAIRED = 3,
    UI_UPDATE_CONNECTED = 4,
    UI_UPDATE_DISCONNECTED = 5,
    UI_UPDATE_PAIRING = 6
} ui_update_type_t;

static ui_update_type_t pending_ui_update = UI_UPDATE_NONE;

// UI组件
static lv_obj_t *bt_page = NULL;
static lv_obj_t *bt_switch = NULL;
static lv_obj_t *bt_list = NULL;
static lv_obj_t *status_label = NULL;
static lv_obj_t *scan_btn = NULL;
static lv_obj_t *password_dialog = NULL;
static lv_obj_t *password_textarea = NULL;
static lv_obj_t *keyboard = NULL;
static lv_timer_t *ui_update_timer = NULL;

// 蓝牙状态
static bool bt_enabled = false;
static bool bt_initialized = false;
static bool bt_scanning = false;

// 设备列表
#define MAX_DEVICES 20
#define ESP_BD_ADDR_LEN 6
#define ESP_BT_GAP_MAX_BDNAME_LEN 248

typedef uint8_t esp_bd_addr_t[ESP_BD_ADDR_LEN];

typedef struct {
    esp_bd_addr_t bda;
    char name[ESP_BT_GAP_MAX_BDNAME_LEN + 1];
    uint32_t cod;
    int8_t rssi;
    bool paired;
    bool connected;
} bt_device_t;

static bt_device_t discovered_devices[MAX_DEVICES];
static int device_count = 0;

// 当前操作的设备
static esp_bd_addr_t connecting_bda;
static char connecting_name[ESP_BT_GAP_MAX_BDNAME_LEN + 1];

// ==================== NVS操作 (已注释) ====================

static void save_paired_device(const esp_bd_addr_t bda, const char *name)
{
    // 蓝牙功能已注释 - 仅UI演示
    /*
    nvs_handle_t nvs_handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to open NVS");
        return;
    }

    char key[32];
    snprintf(key, sizeof(key), "%s%02x%02x%02x", NVS_PAIRED_PREFIX,
             bda[0], bda[1], bda[2]);
    
    char value[300];
    snprintf(value, sizeof(value), "%02x:%02x:%02x:%02x:%02x:%02x | %s",
             bda[0], bda[1], bda[2], bda[3], bda[4], bda[5], name);
    
    nvs_set_str(nvs_handle, key, value);
    nvs_commit(nvs_handle);
    nvs_close(nvs_handle);
    */

    ESP_LOGI(TAG, "[UI ONLY] Simulated save paired device: %s", name);
}

static bool is_device_paired(const esp_bd_addr_t bda)
{
    // 蓝牙功能已注释 - 仅UI演示
    /*
    nvs_handle_t nvs_handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READONLY, &nvs_handle);
    if (err != ESP_OK) {
        return false;
    }

    char key[32];
    snprintf(key, sizeof(key), "%s%02x%02x%02x", NVS_PAIRED_PREFIX,
             bda[0], bda[1], bda[2]);
    
    size_t required_size = 0;
    err = nvs_get_str(nvs_handle, key, NULL, &required_size);
    nvs_close(nvs_handle);
    
    return (err == ESP_OK);
    */
    
    return false; // UI演示模式，默认未配对
}

// ==================== 设备管理 ====================

static const char* get_device_icon(uint32_t cod)
{
    uint32_t major_device = (cod >> 8) & 0x1F;
    uint32_t major_service = (cod >> 13) & 0x7FF;
    
    if (major_device == 0x02) return LV_SYMBOL_CALL;
    if (major_device == 0x04) return LV_SYMBOL_AUDIO;
    if (major_device == 0x05) return LV_SYMBOL_KEYBOARD;
    if (major_service & 0x200) return LV_SYMBOL_AUDIO;
    
    return LV_SYMBOL_BLUETOOTH;
}

static int find_device_index(const esp_bd_addr_t bda)
{
    for (int i = 0; i < device_count; i++) {
        if (memcmp(discovered_devices[i].bda, bda, ESP_BD_ADDR_LEN) == 0) {
            return i;
        }
    }
    return -1;
}

static void add_or_update_device(const esp_bd_addr_t bda, const char *name, 
                                 int8_t rssi, uint32_t cod)
{
    int idx = find_device_index(bda);
    
    if (idx == -1) {
        if (device_count >= MAX_DEVICES) return;
        idx = device_count++;
        memcpy(discovered_devices[idx].bda, bda, ESP_BD_ADDR_LEN);
    }
    
    if (name && strlen(name) > 0) {
        strncpy(discovered_devices[idx].name, name, ESP_BT_GAP_MAX_BDNAME_LEN);
    }
    discovered_devices[idx].rssi = rssi;
    discovered_devices[idx].cod = cod;
    discovered_devices[idx].paired = is_device_paired(bda);
}

// ==================== 添加模拟设备（用于UI演示）====================

static void add_demo_devices(void)
{
    ESP_LOGI(TAG, "[UI ONLY] Adding demo devices for UI demonstration");
    
    device_count = 0;
    
    // 设备1: 蓝牙耳机
    esp_bd_addr_t dev1 = {0x12, 0x34, 0x56, 0x78, 0x9A, 0xBC};
    add_or_update_device(dev1, "Sony WH-1000XM4", -45, 0x240404);
    
    // 设备2: 手机
    esp_bd_addr_t dev2 = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF};
    add_or_update_device(dev2, "iPhone 13 Pro", -52, 0x5A020C);
    
    // 设备3: 蓝牙音箱
    esp_bd_addr_t dev3 = {0x11, 0x22, 0x33, 0x44, 0x55, 0x66};
    add_or_update_device(dev3, "JBL Flip 5", -60, 0x240414);
    
    // 设备4: 键盘
    esp_bd_addr_t dev4 = {0x99, 0x88, 0x77, 0x66, 0x55, 0x44};
    add_or_update_device(dev4, "Logitech K380", -38, 0x2540);
    
    ESP_LOGI(TAG, "[UI ONLY] Added %d demo devices", device_count);
}

// ==================== UI更新定时器 ====================

static void ui_update_timer_cb(lv_timer_t *timer)
{
    if (pending_ui_update == UI_UPDATE_NONE) {
        return;
    }

    ui_update_type_t update_type = pending_ui_update;
    pending_ui_update = UI_UPDATE_NONE;

    switch (update_type) {
        case UI_UPDATE_SCAN_DONE:
            ESP_LOGI(TAG, "UI: Scan completed");
            bt_scanning = false;
            settings_bluetooth_refresh_list();
            if (status_label) {
                lv_label_set_text_fmt(status_label, "Found %d devices", device_count);
            }
            break;

        case UI_UPDATE_DEVICE_FOUND:
            ESP_LOGI(TAG, "UI: Device found, updating list");
            settings_bluetooth_refresh_list();
            break;

        case UI_UPDATE_PAIRED:
            ESP_LOGI(TAG, "UI: Device paired successfully");
            settings_bluetooth_refresh_list();
            if (status_label) {
                lv_label_set_text_fmt(status_label, "Paired with %s", connecting_name);
            }
            break;

        case UI_UPDATE_CONNECTED:
            ESP_LOGI(TAG, "UI: Device connected");
            settings_bluetooth_refresh_list();
            if (status_label) {
                lv_label_set_text_fmt(status_label, "Connected to %s", connecting_name);
            }
            break;

        case UI_UPDATE_DISCONNECTED:
            ESP_LOGI(TAG, "UI: Device disconnected");
            settings_bluetooth_refresh_list();
            if (status_label) {
                lv_label_set_text(status_label, "Disconnected");
            }
            break;

        case UI_UPDATE_PAIRING:
            ESP_LOGI(TAG, "UI: Pairing in progress");
            if (status_label) {
                lv_label_set_text_fmt(status_label, "Pairing with %s...", connecting_name);
            }
            break;

        default:
            break;
    }
}

// ==================== 蓝牙事件处理 (已注释) ====================

/*
static void bt_gap_cb(esp_bt_gap_cb_event_t event, esp_bt_gap_cb_param_t *param)
{
    // 蓝牙功能已完全注释
    ESP_LOGI(TAG, "[UI ONLY] Bluetooth callback disabled - UI only mode");
}
*/

// ==================== 蓝牙初始化 (已注释) ====================

static void bt_init(void)
{
    if (bt_initialized) return;

    ESP_LOGI(TAG, "[UI ONLY] Bluetooth init disabled - UI only mode");
    
    // 蓝牙功能已注释
    /*
    ESP_LOGI(TAG, "Registering Bluetooth callbacks");
    
    esp_err_t ret = esp_bt_gap_register_callback(bt_gap_cb);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "GAP callback register failed: %s", esp_err_to_name(ret));
        return;
    }

    ret = esp_bt_gap_set_device_name("ESP32-P4 Device");
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "Set device name failed: %s", esp_err_to_name(ret));
    }

    ret = esp_bt_gap_set_scan_mode(ESP_BT_CONNECTABLE, ESP_BT_GENERAL_DISCOVERABLE);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "Set scan mode failed: %s", esp_err_to_name(ret));
    }

    esp_bt_io_cap_t iocap = ESP_BT_IO_CAP_IO;
    esp_bt_gap_set_security_param(ESP_BT_SP_IOCAP_MODE, &iocap, sizeof(uint8_t));
    */

    bt_initialized = true;
    ESP_LOGI(TAG, "[UI ONLY] Bluetooth init simulated");
}

// ==================== PIN对话框 ====================

static void pin_connect_btn_cb(lv_event_t *e);
static void pin_cancel_btn_cb(lv_event_t *e);

static void close_pin_dialog(void)
{
    if (password_dialog) {
        lv_obj_del(password_dialog);
        password_dialog = NULL;
        password_textarea = NULL;
        keyboard = NULL;
    }
}

static void show_pin_dialog(const char *device_name, const esp_bd_addr_t bda)
{
    memcpy(connecting_bda, bda, ESP_BD_ADDR_LEN);
    strncpy(connecting_name, device_name, ESP_BT_GAP_MAX_BDNAME_LEN);

    password_dialog = lv_obj_create(lv_scr_act());
    lv_obj_set_size(password_dialog, SCREEN_WIDTH - 40, 500);
    lv_obj_center(password_dialog);
    lv_obj_set_style_bg_color(password_dialog, lv_color_hex(0x2C2C2C), 0);
    lv_obj_set_style_border_width(password_dialog, 2, 0);
    lv_obj_set_style_border_color(password_dialog, lv_color_hex(UBUNTU_ORANGE), 0);
    lv_obj_set_style_radius(password_dialog, 12, 0);
    lv_obj_set_style_pad_all(password_dialog, 20, 0);

    lv_obj_t *title = lv_label_create(password_dialog);
    lv_label_set_text_fmt(title, "Pair with %s", device_name);
    lv_obj_set_style_text_color(title, lv_color_white(), 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 0);

    password_textarea = lv_textarea_create(password_dialog);
    lv_obj_set_size(password_textarea, LV_PCT(100), 50);
    lv_obj_set_pos(password_textarea, 0, 40);
    lv_textarea_set_placeholder_text(password_textarea, "Enter PIN (default: 0000)");
    lv_textarea_set_password_mode(password_textarea, true);
    lv_textarea_set_one_line(password_textarea, true);
    lv_textarea_set_text(password_textarea, "0000");
    lv_obj_set_style_bg_color(password_textarea, lv_color_hex(0x404040), 0);
    lv_obj_set_style_text_color(password_textarea, lv_color_white(), 0);
    lv_obj_set_style_border_color(password_textarea, lv_color_hex(UBUNTU_ORANGE), LV_STATE_FOCUSED);

    keyboard = lv_keyboard_create(password_dialog);
    lv_obj_set_size(keyboard, LV_PCT(100), 250);
    lv_obj_set_pos(keyboard, 0, 100);
    lv_keyboard_set_textarea(keyboard, password_textarea);
    lv_obj_set_style_bg_color(keyboard, lv_color_hex(0x3A3A3A), 0);
    lv_obj_set_style_bg_color(keyboard, lv_color_hex(UBUNTU_ORANGE), LV_PART_ITEMS | LV_STATE_PRESSED);

    lv_obj_t *btn_cont = lv_obj_create(password_dialog);
    lv_obj_set_size(btn_cont, LV_PCT(100), 60);
    lv_obj_align_to(btn_cont, keyboard, LV_ALIGN_OUT_BOTTOM_MID, 0, 10);
    lv_obj_set_style_bg_opa(btn_cont, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(btn_cont, 0, 0);
    lv_obj_set_style_pad_all(btn_cont, 0, 0);
    lv_obj_set_flex_flow(btn_cont, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(btn_cont, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t *cancel_btn = lv_btn_create(btn_cont);
    lv_obj_set_size(cancel_btn, 150, 50);
    lv_obj_set_style_bg_color(cancel_btn, lv_color_hex(0x505050), 0);
    lv_obj_set_style_border_width(cancel_btn, 0, 0);
    lv_obj_set_style_radius(cancel_btn, 8, 0);

    lv_obj_t *cancel_label = lv_label_create(cancel_btn);
    lv_label_set_text(cancel_label, "Cancel");
    lv_obj_set_style_text_color(cancel_label, lv_color_white(), 0);
    lv_obj_center(cancel_label);

    lv_obj_add_event_cb(cancel_btn, pin_cancel_btn_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t *pair_btn = lv_btn_create(btn_cont);
    lv_obj_set_size(pair_btn, 150, 50);
    lv_obj_set_style_bg_color(pair_btn, lv_color_hex(UBUNTU_ORANGE), 0);
    lv_obj_set_style_border_width(pair_btn, 0, 0);
    lv_obj_set_style_radius(pair_btn, 8, 0);

    lv_obj_t *pair_label = lv_label_create(pair_btn);
    lv_label_set_text(pair_label, "Pair");
    lv_obj_set_style_text_color(pair_label, lv_color_white(), 0);
    lv_obj_center(pair_label);

    lv_obj_add_event_cb(pair_btn, pin_connect_btn_cb, LV_EVENT_CLICKED, NULL);
}

static void pin_connect_btn_cb(lv_event_t *e)
{
    const char *pin = lv_textarea_get_text(password_textarea);
    ESP_LOGI(TAG, "[UI ONLY] Simulated pairing with PIN: %s", pin);
    
    // 蓝牙功能已注释
    // pending_ui_update = UI_UPDATE_PAIRING;
    // esp_bt_gap_start_discovery(ESP_BT_INQ_MODE_GENERAL_INQUIRY, 10, 0);
    
    // UI演示：模拟配对成功
    int idx = find_device_index(connecting_bda);
    if (idx >= 0) {
        discovered_devices[idx].paired = true;
        save_paired_device(connecting_bda, connecting_name);
    }
    pending_ui_update = UI_UPDATE_PAIRED;
    
    close_pin_dialog();
}

static void pin_cancel_btn_cb(lv_event_t *e)
{
    close_pin_dialog();
}

// ==================== UI创建 ====================

static void bt_device_clicked_cb(lv_event_t *e)
{
    bt_device_t *device = (bt_device_t *)lv_event_get_user_data(e);
    ESP_LOGI(TAG, "[UI ONLY] Bluetooth device clicked: %s", device->name);
    
    if (device->paired) {
        if (device->connected) {
            ESP_LOGI(TAG, "[UI ONLY] Simulated disconnect from: %s", device->name);
            device->connected = false;
            strncpy(connecting_name, device->name, ESP_BT_GAP_MAX_BDNAME_LEN);
            pending_ui_update = UI_UPDATE_DISCONNECTED;
        } else {
            ESP_LOGI(TAG, "[UI ONLY] Simulated connect to paired device: %s", device->name);
            device->connected = true;
            strncpy(connecting_name, device->name, ESP_BT_GAP_MAX_BDNAME_LEN);
            pending_ui_update = UI_UPDATE_CONNECTED;
        }
    } else {
        show_pin_dialog(device->name, device->bda);
    }
}

static void create_bt_device_item(bt_device_t *device)
{
    if (!bt_list) return;

    lv_obj_t *item = lv_btn_create(bt_list);
    lv_obj_set_size(item, LV_PCT(100), 70);
    
    if (device->connected) {
        lv_obj_set_style_bg_color(item, lv_color_hex(0x0E5A8A), 0);
        lv_obj_set_style_bg_color(item, lv_color_hex(0x1A6BA8), LV_STATE_PRESSED);
    } else if (device->paired) {
        lv_obj_set_style_bg_color(item, lv_color_hex(0x3A5A3A), 0);
        lv_obj_set_style_bg_color(item, lv_color_hex(0x4A6A4A), LV_STATE_PRESSED);
    } else {
        lv_obj_set_style_bg_color(item, lv_color_hex(0x3A3A3A), 0);
        lv_obj_set_style_bg_color(item, lv_color_hex(0x4A4A4A), LV_STATE_PRESSED);
    }
    
    lv_obj_set_style_border_width(item, 0, 0);
    lv_obj_set_style_radius(item, 8, 0);
    lv_obj_set_style_pad_all(item, 12, 0);

    lv_obj_t *device_icon = lv_label_create(item);
    lv_label_set_text(device_icon, get_device_icon(device->cod));
    lv_obj_set_style_text_color(device_icon, lv_color_white(), 0);
    lv_obj_set_style_text_font(device_icon, &lv_font_montserrat_24, 0);
    lv_obj_align(device_icon, LV_ALIGN_LEFT_MID, 0, 0);

    lv_obj_t *info_cont = lv_obj_create(item);
    lv_obj_set_size(info_cont, LV_PCT(60), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(info_cont, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(info_cont, 0, 0);
    lv_obj_set_style_pad_all(info_cont, 0, 0);
    lv_obj_align(info_cont, LV_ALIGN_LEFT_MID, 40, 0);

    lv_obj_t *name_label = lv_label_create(info_cont);
    lv_label_set_text(name_label, device->name);
    lv_obj_set_style_text_color(name_label, lv_color_white(), 0);
    lv_obj_set_style_text_font(name_label, &lv_font_montserrat_16, 0);
    lv_obj_align(name_label, LV_ALIGN_TOP_LEFT, 0, 0);

    char addr_str[18];
    snprintf(addr_str, sizeof(addr_str), "%02X:%02X:%02X:%02X:%02X:%02X",
             device->bda[0], device->bda[1], device->bda[2],
             device->bda[3], device->bda[4], device->bda[5]);
    
    lv_obj_t *addr_label = lv_label_create(info_cont);
    lv_label_set_text(addr_label, addr_str);
    lv_obj_set_style_text_color(addr_label, lv_color_hex(0x888888), 0);
    lv_obj_set_style_text_font(addr_label, &lv_font_montserrat_12, 0);
    lv_obj_align(addr_label, LV_ALIGN_BOTTOM_LEFT, 0, 0);

    if (device->connected) {
        lv_obj_t *status_label = lv_label_create(item);
        lv_label_set_text(status_label, LV_SYMBOL_OK " Connected");
        lv_obj_set_style_text_color(status_label, lv_color_white(), 0);
        lv_obj_set_style_text_font(status_label, &lv_font_montserrat_14, 0);
        lv_obj_align(status_label, LV_ALIGN_RIGHT_MID, 0, 0);
    } else if (device->paired) {
        lv_obj_t *paired_label = lv_label_create(item);
        lv_label_set_text(paired_label, "Paired");
        lv_obj_set_style_text_color(paired_label, lv_color_hex(UBUNTU_ORANGE), 0);
        lv_obj_set_style_text_font(paired_label, &lv_font_montserrat_14, 0);
        lv_obj_align(paired_label, LV_ALIGN_RIGHT_MID, 0, 0);
    }

    lv_obj_add_event_cb(item, bt_device_clicked_cb, LV_EVENT_CLICKED, device);
}

void settings_bluetooth_refresh_list(void)
{
    if (!bt_list) return;

    lv_obj_clean(bt_list);

    if (!bt_enabled) {
        lv_obj_t *empty_label = lv_label_create(bt_list);
        lv_label_set_text(empty_label, "Bluetooth is turned off");
        lv_obj_set_style_text_color(empty_label, lv_color_hex(0x888888), 0);
        lv_obj_center(empty_label);
        return;
    }

    if (device_count == 0) {
        lv_obj_t *empty_label = lv_label_create(bt_list);
        lv_label_set_text(empty_label, "No devices found\nTap Scan to search");
        lv_obj_set_style_text_color(empty_label, lv_color_hex(0x888888), 0);
        lv_obj_set_style_text_align(empty_label, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_center(empty_label);
        return;
    }

    for (int i = 0; i < device_count; i++) {
        create_bt_device_item(&discovered_devices[i]);
    }

    ESP_LOGI(TAG, "Bluetooth device list updated, found %d devices", device_count);
}

static void bt_switch_cb(lv_event_t *e)
{
    lv_obj_t *sw = lv_event_get_target(e);
    bool checked = lv_obj_has_state(sw, LV_STATE_CHECKED);
    
    settings_bluetooth_enable(checked);
    
    if (scan_btn) {
        if (checked) {
            lv_obj_clear_state(scan_btn, LV_STATE_DISABLED);
        } else {
            lv_obj_add_state(scan_btn, LV_STATE_DISABLED);
        }
    }
}

static void scan_btn_cb(lv_event_t *e)
{
    if (!bt_enabled) return;
    
    ESP_LOGI(TAG, "[UI ONLY] Starting simulated Bluetooth scan...");
    settings_bluetooth_scan();
    
    if (status_label) {
        lv_label_set_text(status_label, "Scanning...");
    }
}

static void back_btn_cb(lv_event_t *e)
{
    ui_settings_navigate_to(SETTINGS_MAIN);
}

lv_obj_t* settings_bluetooth_create(lv_obj_t *parent)
{
    bt_page = lv_obj_create(parent);
    lv_obj_set_size(bt_page, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(bt_page, lv_color_hex(UBUNTU_DARK), 0);
    lv_obj_set_style_border_width(bt_page, 0, 0);
    lv_obj_set_style_radius(bt_page, 0, 0);
    lv_obj_set_style_pad_all(bt_page, 20, 0);

    lv_obj_t *header = lv_obj_create(bt_page);
    lv_obj_set_size(header, LV_PCT(100), 60);
    lv_obj_set_style_bg_color(header, lv_color_hex(0x2C2C2C), 0);
    lv_obj_set_style_border_width(header, 0, 0);
    lv_obj_set_style_radius(header, 8, 0);
    lv_obj_set_style_pad_all(header, 15, 0);
    lv_obj_align(header, LV_ALIGN_TOP_MID, 0, 0);

    lv_obj_t *back_btn = lv_btn_create(header);
    lv_obj_set_size(back_btn, 40, 40);
    lv_obj_set_style_bg_color(back_btn, lv_color_hex(0x404040), 0);
    lv_obj_set_style_border_width(back_btn, 0, 0);
    lv_obj_set_style_radius(back_btn, 20, 0);
    lv_obj_align(back_btn, LV_ALIGN_LEFT_MID, 0, 0);

    lv_obj_t *back_icon = lv_label_create(back_btn);
    lv_label_set_text(back_icon, LV_SYMBOL_LEFT);
    lv_obj_set_style_text_color(back_icon, lv_color_white(), 0);
    lv_obj_center(back_icon);

    lv_obj_add_event_cb(back_btn, back_btn_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t *title = lv_label_create(header);
    lv_label_set_text(title, LV_SYMBOL_BLUETOOTH " Bluetooth");
    lv_obj_set_style_text_color(title, lv_color_white(), 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_24, 0);
    lv_obj_align(title, LV_ALIGN_CENTER, 0, 0);

    lv_obj_t *switch_cont = lv_obj_create(bt_page);
    lv_obj_set_size(switch_cont, LV_PCT(100), 60);
    lv_obj_set_pos(switch_cont, 0, 70);
    lv_obj_set_style_bg_color(switch_cont, lv_color_hex(0x2C2C2C), 0);
    lv_obj_set_style_border_width(switch_cont, 0, 0);
    lv_obj_set_style_radius(switch_cont, 8, 0);
    lv_obj_set_style_pad_all(switch_cont, 15, 0);

    lv_obj_t *bt_label = lv_label_create(switch_cont);
    lv_label_set_text(bt_label, "Bluetooth");
    lv_obj_set_style_text_color(bt_label, lv_color_white(), 0);
    lv_obj_set_style_text_font(bt_label, &lv_font_montserrat_18, 0);
    lv_obj_align(bt_label, LV_ALIGN_LEFT_MID, 0, 0);

    bt_switch = lv_switch_create(switch_cont);
    lv_obj_align(bt_switch, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_set_style_bg_color(bt_switch, lv_color_hex(UBUNTU_ORANGE), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_add_event_cb(bt_switch, bt_switch_cb, LV_EVENT_VALUE_CHANGED, NULL);

    if (bt_enabled) {
        lv_obj_add_state(bt_switch, LV_STATE_CHECKED);
    }

    status_label = lv_label_create(bt_page);
    lv_label_set_text(status_label, bt_enabled ? "Ready to scan" : "Bluetooth is off");
    lv_obj_set_style_text_color(status_label, lv_color_hex(0x888888), 0);
    lv_obj_set_style_text_font(status_label, &lv_font_montserrat_14, 0);
    lv_obj_set_pos(status_label, 0, 145);

    scan_btn = lv_btn_create(bt_page);
    lv_obj_set_size(scan_btn, LV_PCT(100), 50);
    lv_obj_set_pos(scan_btn, 0, 175);
    lv_obj_set_style_bg_color(scan_btn, lv_color_hex(UBUNTU_ORANGE), 0);
    lv_obj_set_style_border_width(scan_btn, 0, 0);
    lv_obj_set_style_radius(scan_btn, 8, 0);

    lv_obj_t *scan_label = lv_label_create(scan_btn);
    lv_label_set_text(scan_label, LV_SYMBOL_REFRESH " Scan for Devices");
    lv_obj_set_style_text_color(scan_label, lv_color_white(), 0);
    lv_obj_set_style_text_font(scan_label, &lv_font_montserrat_16, 0);
    lv_obj_center(scan_label);

    lv_obj_add_event_cb(scan_btn, scan_btn_cb, LV_EVENT_CLICKED, NULL);

    if (!bt_enabled) {
        lv_obj_add_state(scan_btn, LV_STATE_DISABLED);
    }

    bt_list = lv_obj_create(bt_page);
    lv_obj_set_size(bt_list, LV_PCT(100), SCREEN_HEIGHT - 400);
    lv_obj_set_pos(bt_list, 0, 240);
    lv_obj_set_style_bg_color(bt_list, lv_color_hex(0x2C2C2C), 0);
    lv_obj_set_style_border_width(bt_list, 0, 0);
    lv_obj_set_style_radius(bt_list, 8, 0);
    lv_obj_set_style_pad_all(bt_list, 10, 0);
    lv_obj_set_style_pad_row(bt_list, 8, 0);
    lv_obj_set_flex_flow(bt_list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scrollbar_mode(bt_list, LV_SCROLLBAR_MODE_AUTO);

    settings_bluetooth_refresh_list();

    if (ui_update_timer == NULL) {
        ui_update_timer = lv_timer_create(ui_update_timer_cb, 100, NULL);
    }

    ESP_LOGI(TAG, "Bluetooth settings page created (UI ONLY MODE)");

    return bt_page;
}

// ==================== 公共API ====================

void settings_bluetooth_enable(bool enable)
{
    bt_enabled = enable;
    
    ESP_LOGI(TAG, "[UI ONLY] Bluetooth %s (simulated)", enable ? "enabled" : "disabled");
    
    if (enable) {
        // 蓝牙功能已注释 - 仅初始化UI
        bt_init();
        
        if (status_label) {
            lv_label_set_text(status_label, "Bluetooth enabled (UI only)");
        }
        
        // UI演示：自动加载演示设备
        add_demo_devices();
        pending_ui_update = UI_UPDATE_SCAN_DONE;
    } else {
        // 蓝牙功能已注释
        // esp_bt_gap_cancel_discovery();
        
        device_count = 0;
        if (status_label) {
            lv_label_set_text(status_label, "Bluetooth is off");
        }
    }
    
    settings_bluetooth_refresh_list();
}

bool settings_bluetooth_is_enabled(void)
{
    return bt_enabled;
}

void settings_bluetooth_scan(void)
{
    if (!bt_enabled || !bt_initialized) {
        ESP_LOGW(TAG, "[UI ONLY] Bluetooth is not enabled");
        return;
    }
    
    if (bt_scanning) {
        ESP_LOGI(TAG, "[UI ONLY] Already scanning");
        return;
    }
    
    ESP_LOGI(TAG, "[UI ONLY] Starting simulated Bluetooth scan");
    
    // 蓝牙功能已注释
    /*
    device_count = 0;
    
    esp_err_t ret = esp_bt_gap_start_discovery(ESP_BT_INQ_MODE_GENERAL_INQUIRY, 10, 0);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Start discovery failed: %s", esp_err_to_name(ret));
        if (status_label) {
            lv_label_set_text(status_label, "Scan failed");
        }
    } else {
        bt_scanning = true;
    }
    */
    
    // UI演示：模拟扫描
    bt_scanning = true;
    device_count = 0;
    
    // 模拟扫描延迟后添加设备
    add_demo_devices();
    
    // 延迟触发扫描完成
    bt_scanning = false;
    pending_ui_update = UI_UPDATE_SCAN_DONE;
}

void settings_bluetooth_destroy(void)
{
    if (ui_update_timer) {
        lv_timer_del(ui_update_timer);
        ui_update_timer = NULL;
    }
    bt_page = NULL;
    bt_list = NULL;
    status_label = NULL;
    scan_btn = NULL;
    
    ESP_LOGI(TAG, "[UI ONLY] Bluetooth settings destroyed");
}