#include "settings_wifi.h"
#include "ui_settings.h"
#include "ui.h"
#include "ui_topbar.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_mac.h"        
#include "nvs_flash.h"
#include "nvs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/timers.h"
#include <string.h>

static const char *TAG = "SETTINGS_WIFI";


static lv_timer_t *ui_update_timer = NULL;

static const char *NVS_NAMESPACE = "wifi_config";
static const char *NVS_SSID_KEY = "ssid";
static const char *NVS_PASSWORD_KEY = "password";


typedef enum {
    UI_UPDATE_NONE = 0,
    UI_UPDATE_SCAN_DONE = 1,
    UI_UPDATE_CONNECTED = 2,
    UI_UPDATE_DISCONNECTED = 3,
    UI_UPDATE_CONNECTING = 4
} ui_update_type_t;

static ui_update_type_t pending_ui_update = UI_UPDATE_NONE;


// WiFi事件标志
#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT      BIT1
#define MAX_RETRY 5

static lv_obj_t *wifi_page = NULL;
static lv_obj_t *wifi_switch = NULL;
static lv_obj_t *wifi_list = NULL;
static lv_obj_t *status_label = NULL;
static lv_obj_t *scan_btn = NULL;
static lv_obj_t *password_dialog = NULL;
static lv_obj_t *password_textarea = NULL;
static lv_obj_t *keyboard = NULL;

static bool wifi_enabled = false;
static bool wifi_initialized = false;
static wifi_status_t wifi_status = WIFI_STATUS_DISCONNECTED;
static EventGroupHandle_t wifi_event_group = NULL;
static esp_netif_t *sta_netif = NULL;

// 当前连接的WiFi信息
static char connected_ssid[33] = {0};
static char connecting_ssid[33] = {0};
static char connecting_password[65] = {0};

// WiFi扫描结果
#define MAX_AP_COUNT 20
static wifi_ap_record_t ap_list[MAX_AP_COUNT];
static uint16_t ap_count = 0;
static int retry_count = 0;




static void ui_update_timer_cb(lv_timer_t *timer)
{
    if (pending_ui_update == UI_UPDATE_NONE) {
        return;
    }

    ui_update_type_t update_type = pending_ui_update;
    pending_ui_update = UI_UPDATE_NONE;

    switch (update_type) {
        case UI_UPDATE_SCAN_DONE:
            ESP_LOGI(TAG, "UI: Updating scan results");
            if (wifi_list) {
                settings_wifi_refresh_list();
            }
            break;

        case UI_UPDATE_CONNECTED:
            ESP_LOGI(TAG, "UI: Updating connected status");
            settings_wifi_update_topbar_icon();
            if (status_label) {
                char status_text[64];
                snprintf(status_text, sizeof(status_text), "Connected to %s", connected_ssid);
                lv_label_set_text(status_label, status_text);
            }
            if (wifi_list) {
                settings_wifi_refresh_list();
            }
            break;

        case UI_UPDATE_DISCONNECTED:
            ESP_LOGI(TAG, "UI: Updating disconnected status");
            settings_wifi_update_topbar_icon();
            if (status_label) {
                lv_label_set_text(status_label, "Disconnected");
            }
            if (wifi_list) {
                settings_wifi_refresh_list();
            }
            break;

        case UI_UPDATE_CONNECTING:
            ESP_LOGI(TAG, "UI: Updating connecting status");
            settings_wifi_update_topbar_icon();
            if (status_label) {
                char status_text[64];
                snprintf(status_text, sizeof(status_text), "Connecting to %s...", connecting_ssid);
                lv_label_set_text(status_label, status_text);
            }
            if (wifi_list) {
                settings_wifi_refresh_list();
            }
            break;

        default:
            break;
    }
}




// WiFi信号强度图标
static const char* get_wifi_signal_icon(int8_t rssi)
{
    if (rssi > -50) return LV_SYMBOL_WIFI;
    else if (rssi > -60) return LV_SYMBOL_WIFI;
    else if (rssi > -70) return LV_SYMBOL_WIFI;
    else return LV_SYMBOL_WIFI;
}

// 从NVS加载WiFi配置
static bool load_wifi_config(char *ssid, char *password)
{
    nvs_handle_t nvs_handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READONLY, &nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "No saved WiFi config");
        return false;
    }

    size_t ssid_len = 33;
    size_t password_len = 65;
    
    err = nvs_get_str(nvs_handle, NVS_SSID_KEY, ssid, &ssid_len);
    if (err != ESP_OK) {
        nvs_close(nvs_handle);
        return false;
    }

    err = nvs_get_str(nvs_handle, NVS_PASSWORD_KEY, password, &password_len);
    nvs_close(nvs_handle);
    
    if (err != ESP_OK) {
        return false;
    }

    ESP_LOGI(TAG, "Loaded WiFi config: %s", ssid);
    return true;
}

// 保存WiFi配置到NVS
static void save_wifi_config(const char *ssid, const char *password)
{
    nvs_handle_t nvs_handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to open NVS");
        return;
    }

    nvs_set_str(nvs_handle, NVS_SSID_KEY, ssid);
    nvs_set_str(nvs_handle, NVS_PASSWORD_KEY, password);
    nvs_commit(nvs_handle);
    nvs_close(nvs_handle);

    ESP_LOGI(TAG, "Saved WiFi config: %s", ssid);
}

void settings_wifi_destroy(void)
{
    if (ui_update_timer) {
        lv_timer_del(ui_update_timer);
        ui_update_timer = NULL;
    }
    wifi_page = NULL;
    wifi_list = NULL;
    status_label = NULL;
}

// 清除WiFi配置
static void clear_wifi_config(void)
{
    nvs_handle_t nvs_handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &nvs_handle);
    if (err == ESP_OK) {
        nvs_erase_key(nvs_handle, NVS_SSID_KEY);
        nvs_erase_key(nvs_handle, NVS_PASSWORD_KEY);
        nvs_commit(nvs_handle);
        nvs_close(nvs_handle);
        ESP_LOGI(TAG, "Cleared WiFi config");
    }
}

// WiFi事件处理
static void wifi_event_handler(void* arg, esp_event_base_t event_base,
                                int32_t event_id, void* event_data)
{
     if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        ESP_LOGI(TAG, "WiFi started");
    } 
    else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        if (wifi_status == WIFI_STATUS_CONNECTING || wifi_status == WIFI_STATUS_CONNECTED) {
            if (retry_count < MAX_RETRY) {
                esp_wifi_connect();
                retry_count++;
                ESP_LOGI(TAG, "Retry connecting to WiFi... (%d/%d)", retry_count, MAX_RETRY);
            } else {
                if (wifi_event_group) {
                    xEventGroupSetBits(wifi_event_group, WIFI_FAIL_BIT);
                }
                ESP_LOGE(TAG, "Failed to connect to WiFi");
            }
        }
        wifi_status = WIFI_STATUS_DISCONNECTED;
        connected_ssid[0] = 0;
        
        // ⭐ 不直接更新UI，设置标志
        pending_ui_update = UI_UPDATE_DISCONNECTED;
    } 
    else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_SCAN_DONE) {
        ESP_LOGI(TAG, "WiFi scan completed");
        
        // 获取扫描结果
        ap_count = MAX_AP_COUNT;
        ESP_ERROR_CHECK(esp_wifi_scan_get_ap_records(&ap_count, ap_list));
        ESP_LOGI(TAG, "Found %d WiFi networks", ap_count);
        
        // ⭐ 不直接更新UI，设置标志
        pending_ui_update = UI_UPDATE_SCAN_DONE;
    } 
    else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t* event = (ip_event_got_ip_t*) event_data;
        ESP_LOGI(TAG, "Got IP: " IPSTR, IP2STR(&event->ip_info.ip));
        
        retry_count = 0;
        wifi_status = WIFI_STATUS_CONNECTED;
        strcpy(connected_ssid, connecting_ssid);
        
        if (wifi_event_group) {
            xEventGroupSetBits(wifi_event_group, WIFI_CONNECTED_BIT);
        }
        
        // ⭐ 不直接更新UI，设置标志
        pending_ui_update = UI_UPDATE_CONNECTED;
    }
}

// 初始化WiFi
static void wifi_init(void)
{
    if (wifi_initialized) return;

    wifi_event_group = xEventGroupCreate();

    ESP_ERROR_CHECK(esp_netif_init());
    
    esp_err_t ret = esp_event_loop_create_default();
    if (ret != ESP_OK && ret != ESP_ERR_INVALID_STATE) {
        ESP_ERROR_CHECK(ret);
    }
    
    // ⭐ 关键修改1：检查netif是否已存在
    if (sta_netif == NULL) {
        sta_netif = esp_netif_create_default_wifi_sta();
    }

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    // ⭐ 关键修改2：提前设置标志，避免MAC检查失败时重复初始化
    wifi_initialized = true;

    // MAC地址检查
    uint8_t mac[6];
    int retry = 0;
    const int max_retry = 10;
    
    while (retry < max_retry) {
        ret = esp_wifi_get_mac(WIFI_IF_STA, mac);
        if (ret == ESP_OK && (mac[0] != 0 || mac[1] != 0 || mac[2] != 0)) {
            ESP_LOGI(TAG, "WiFi MAC: %02x:%02x:%02x:%02x:%02x:%02x",
                     mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
            break;
        }
        
        ESP_LOGW(TAG, "Waiting for remote WiFi to be ready... (retry %d/%d)", 
                 retry + 1, max_retry);
        vTaskDelay(pdMS_TO_TICKS(500));
        retry++;
    }
    
    if (retry >= max_retry) {
        ESP_LOGE(TAG, "Failed to get MAC address, but WiFi stack is initialized");
        // 不要return，继续注册事件处理器
    }

    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, 
                                               &wifi_event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, 
                                               &wifi_event_handler, NULL));

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    
    ESP_LOGI(TAG, "WiFi initialized successfully");
}

// 连接WiFi
static void wifi_connect(const char *ssid, const char *password)
{
    if (!wifi_enabled) return;

    wifi_status = WIFI_STATUS_CONNECTING;
    retry_count = 0;
    strcpy(connecting_ssid, ssid);
    strcpy(connecting_password, password);

    wifi_config_t wifi_config = {0};
    strncpy((char *)wifi_config.sta.ssid, ssid, sizeof(wifi_config.sta.ssid) - 1);
    strncpy((char *)wifi_config.sta.password, password, sizeof(wifi_config.sta.password) - 1);
    wifi_config.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
    wifi_config.sta.pmf_cfg.capable = true;
    wifi_config.sta.pmf_cfg.required = false;

    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_connect());

    ESP_LOGI(TAG, "Connecting to WiFi: %s", ssid);
    
    // 保存WiFi配置
    save_wifi_config(ssid, password);
    
    // ⭐ 设置UI更新标志
    pending_ui_update = UI_UPDATE_CONNECTING;
}

// 断开WiFi
static void wifi_disconnect(void)
{
    esp_wifi_disconnect();
    wifi_status = WIFI_STATUS_DISCONNECTED;
    connected_ssid[0] = 0;
    
    ESP_LOGI(TAG, "WiFi disconnected");
    
    if (status_label) {
        lv_label_set_text(status_label, "Disconnected");
    }
    
    settings_wifi_update_topbar_icon();
    
    // 刷新列表
    if (wifi_list) {
        settings_wifi_refresh_list();
    }
}

// 关闭密码对话框
static void close_password_dialog(void)
{
    if (password_dialog) {
        lv_obj_del(password_dialog);
        password_dialog = NULL;
        password_textarea = NULL;
        keyboard = NULL;
    }
}

// 连接按钮回调
static void connect_btn_cb(lv_event_t *e)
{
    const char *ssid = (const char *)lv_event_get_user_data(e);
    const char *password = lv_textarea_get_text(password_textarea);
    
    ESP_LOGI(TAG, "Connecting to WiFi: %s", ssid);
    
    wifi_connect(ssid, password);
    close_password_dialog();
}

// 取消按钮回调
static void cancel_btn_cb(lv_event_t *e)
{
    close_password_dialog();
}

// 显示密码输入对话框
static void show_password_dialog(const char *ssid)
{
    // 创建对话框背景
    password_dialog = lv_obj_create(lv_scr_act());
    lv_obj_set_size(password_dialog, SCREEN_WIDTH - 40, 500);
    lv_obj_center(password_dialog);
    lv_obj_set_style_bg_color(password_dialog, lv_color_hex(0x2C2C2C), 0);
    lv_obj_set_style_border_width(password_dialog, 2, 0);
    lv_obj_set_style_border_color(password_dialog, lv_color_hex(UBUNTU_ORANGE), 0);
    lv_obj_set_style_radius(password_dialog, 12, 0);
    lv_obj_set_style_pad_all(password_dialog, 20, 0);

    // 标题
    lv_obj_t *title = lv_label_create(password_dialog);
    lv_label_set_text_fmt(title, "Connect to %s", ssid);
    lv_obj_set_style_text_color(title, lv_color_white(), 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 0);

    // 密码输入框
    password_textarea = lv_textarea_create(password_dialog);
    lv_obj_set_size(password_textarea, LV_PCT(100), 50);
    lv_obj_set_pos(password_textarea, 0, 40);
    lv_textarea_set_placeholder_text(password_textarea, "Enter password");
    lv_textarea_set_password_mode(password_textarea, true);
    lv_textarea_set_one_line(password_textarea, true);
    lv_obj_set_style_bg_color(password_textarea, lv_color_hex(0x404040), 0);
    lv_obj_set_style_text_color(password_textarea, lv_color_white(), 0);
    lv_obj_set_style_border_color(password_textarea, lv_color_hex(UBUNTU_ORANGE), LV_STATE_FOCUSED);

    // ⭐⭐⭐ 键盘 - 在密码框下方 ⭐⭐⭐
    keyboard = lv_keyboard_create(password_dialog);
    lv_obj_set_size(keyboard, LV_PCT(100), 250);
    lv_obj_set_pos(keyboard, 0, 10);  // 键盘在密码框下面
    lv_keyboard_set_textarea(keyboard, password_textarea);
    lv_obj_set_style_bg_color(keyboard, lv_color_hex(0x3A3A3A), 0);
    lv_obj_set_style_bg_color(keyboard, lv_color_hex(UBUNTU_ORANGE), LV_PART_ITEMS | LV_STATE_PRESSED);

    // ⭐⭐⭐ 按钮容器 - 放在键盘下方，使用相对位置 ⭐⭐⭐
    lv_obj_t *btn_cont = lv_obj_create(password_dialog);
    lv_obj_set_size(btn_cont, LV_PCT(100), 60);
    lv_obj_align_to(btn_cont, keyboard, LV_ALIGN_OUT_BOTTOM_MID, 0, 10); // ✅ 关键：紧跟键盘下方
    lv_obj_set_style_bg_opa(btn_cont, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(btn_cont, 0, 0);
    lv_obj_set_style_pad_all(btn_cont, 0, 0);
    lv_obj_set_flex_flow(btn_cont, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(btn_cont, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    // 取消按钮
    lv_obj_t *cancel_btn = lv_btn_create(btn_cont);
    lv_obj_set_size(cancel_btn, 150, 50);
    lv_obj_set_style_bg_color(cancel_btn, lv_color_hex(0x505050), 0);
    lv_obj_set_style_border_width(cancel_btn, 0, 0);
    lv_obj_set_style_radius(cancel_btn, 8, 0);

    lv_obj_t *cancel_label = lv_label_create(cancel_btn);
    lv_label_set_text(cancel_label, "Cancel");
    lv_obj_set_style_text_color(cancel_label, lv_color_white(), 0);
    lv_obj_center(cancel_label);

    lv_obj_add_event_cb(cancel_btn, cancel_btn_cb, LV_EVENT_CLICKED, NULL);

    // 连接按钮
    lv_obj_t *connect_btn = lv_btn_create(btn_cont);
    lv_obj_set_size(connect_btn, 150, 50);
    lv_obj_set_style_bg_color(connect_btn, lv_color_hex(UBUNTU_ORANGE), 0);
    lv_obj_set_style_border_width(connect_btn, 0, 0);
    lv_obj_set_style_radius(connect_btn, 8, 0);

    lv_obj_t *connect_label = lv_label_create(connect_btn);
    lv_label_set_text(connect_label, "Connect");
    lv_obj_set_style_text_color(connect_label, lv_color_white(), 0);
    lv_obj_center(connect_label);

    // 需要复制SSID因为回调中会用到
    static char ssid_copy[64];
    strncpy(ssid_copy, ssid, sizeof(ssid_copy) - 1);
    lv_obj_add_event_cb(connect_btn, connect_btn_cb, LV_EVENT_CLICKED, ssid_copy);

    
}

// WiFi AP点击回调
static void wifi_ap_clicked_cb(lv_event_t *e)
{
    wifi_ap_record_t *ap = (wifi_ap_record_t *)lv_event_get_user_data(e);
    
    // 检查是否是当前连接的WiFi
    if (wifi_status == WIFI_STATUS_CONNECTED && 
        strcmp((char *)ap->ssid, connected_ssid) == 0) {
        // 断开连接
        ESP_LOGI(TAG, "Disconnecting from: %s", ap->ssid);
        wifi_disconnect();
        clear_wifi_config();
        return;
    }
    
    ESP_LOGI(TAG, "WiFi AP clicked: %s (secured: %d)", ap->ssid, ap->authmode != WIFI_AUTH_OPEN);
    
    // 如果是开放网络，直接连接
    if (ap->authmode == WIFI_AUTH_OPEN) {
        wifi_connect((char *)ap->ssid, "");
    } else {
        // 显示密码输入对话框
        show_password_dialog((char *)ap->ssid);
    }
}

// 创建WiFi列表项
static void create_wifi_ap_item(wifi_ap_record_t *ap)
{
    if (!wifi_list) return;

    bool is_connected = (wifi_status == WIFI_STATUS_CONNECTED && 
                        strcmp((char *)ap->ssid, connected_ssid) == 0);
    
    bool is_connecting = (wifi_status == WIFI_STATUS_CONNECTING && 
                         strcmp((char *)ap->ssid, connecting_ssid) == 0);

    lv_obj_t *item = lv_btn_create(wifi_list);
    lv_obj_set_size(item, LV_PCT(100), 60);
    
    // 已连接的WiFi显示蓝色，连接中显示橙色
    if (is_connected) {
        lv_obj_set_style_bg_color(item, lv_color_hex(0x0E5A8A), 0);
        lv_obj_set_style_bg_color(item, lv_color_hex(0x1A6BA8), LV_STATE_PRESSED);
    } else if (is_connecting) {
        lv_obj_set_style_bg_color(item, lv_color_hex(0x8A5A0E), 0);
        lv_obj_set_style_bg_color(item, lv_color_hex(0xA86B1A), LV_STATE_PRESSED);
    } else {
        lv_obj_set_style_bg_color(item, lv_color_hex(0x3A3A3A), 0);
        lv_obj_set_style_bg_color(item, lv_color_hex(0x4A4A4A), LV_STATE_PRESSED);
    }
    
    lv_obj_set_style_border_width(item, 0, 0);
    lv_obj_set_style_radius(item, 8, 0);
    lv_obj_set_style_pad_all(item, 12, 0);

    // 信号强度图标
    lv_obj_t *signal_icon = lv_label_create(item);
    lv_label_set_text(signal_icon, get_wifi_signal_icon(ap->rssi));
    lv_obj_set_style_text_color(signal_icon, lv_color_white(), 0);
    lv_obj_set_style_text_font(signal_icon, &lv_font_montserrat_20, 0);
    lv_obj_align(signal_icon, LV_ALIGN_LEFT_MID, 0, 0);

    // SSID名称
    lv_obj_t *ssid_label = lv_label_create(item);
    lv_label_set_text(ssid_label, (char *)ap->ssid);
    lv_obj_set_style_text_color(ssid_label, lv_color_white(), 0);
    lv_obj_set_style_text_font(ssid_label, &lv_font_montserrat_16, 0);
    lv_obj_align(ssid_label, LV_ALIGN_LEFT_MID, 35, 0);

    // 状态标签或加密图标
    if (is_connected) {
        lv_obj_t *connected_label = lv_label_create(item);
        lv_label_set_text(connected_label, LV_SYMBOL_OK " Connected");
        lv_obj_set_style_text_color(connected_label, lv_color_white(), 0);
        lv_obj_set_style_text_font(connected_label, &lv_font_montserrat_14, 0);
        lv_obj_align(connected_label, LV_ALIGN_RIGHT_MID, 0, 0);
    } else if (is_connecting) {
        lv_obj_t *connecting_label = lv_label_create(item);
        lv_label_set_text(connecting_label, "Connecting...");
        lv_obj_set_style_text_color(connecting_label, lv_color_white(), 0);
        lv_obj_set_style_text_font(connecting_label, &lv_font_montserrat_14, 0);
        lv_obj_align(connecting_label, LV_ALIGN_RIGHT_MID, 0, 0);
    } else if (ap->authmode != WIFI_AUTH_OPEN) {
        lv_obj_t *lock_icon = lv_label_create(item);
        lv_label_set_text(lock_icon, LV_SYMBOL_LOCK);
        lv_obj_set_style_text_color(lock_icon, lv_color_hex(0xAAAAAA), 0);
        lv_obj_align(lock_icon, LV_ALIGN_RIGHT_MID, 0, 0);
    }

    lv_obj_add_event_cb(item, wifi_ap_clicked_cb, LV_EVENT_CLICKED, ap);
}

// 刷新WiFi列表（在LVGL任务中调用）
void settings_wifi_refresh_list(void)
{
    if (!wifi_list) return;

    // 清空现有列表
    lv_obj_clean(wifi_list);

    if (!wifi_enabled) {
        lv_obj_t *empty_label = lv_label_create(wifi_list);
        lv_label_set_text(empty_label, "WiFi is turned off");
        lv_obj_set_style_text_color(empty_label, lv_color_hex(0x888888), 0);
        lv_obj_center(empty_label);
        return;
    }

    if (ap_count == 0) {
        lv_obj_t *empty_label = lv_label_create(wifi_list);
        lv_label_set_text(empty_label, "No networks found\nTap Scan to search");
        lv_obj_set_style_text_color(empty_label, lv_color_hex(0x888888), 0);
        lv_obj_set_style_text_align(empty_label, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_center(empty_label);
        return;
    }

    // 添加WiFi列表项
    for (int i = 0; i < ap_count; i++) {
        create_wifi_ap_item(&ap_list[i]);
    }

    if (status_label) {
        if (wifi_status == WIFI_STATUS_CONNECTED) {
            char status_text[64];
            snprintf(status_text, sizeof(status_text), "Connected to %s", connected_ssid);
            lv_label_set_text(status_label, status_text);
        } else {
            lv_label_set_text_fmt(status_label, "Found %d networks", ap_count);
        }
    }

    ESP_LOGI(TAG, "WiFi list refreshed, found %d APs", ap_count);
}

// WiFi开关回调
static void wifi_switch_cb(lv_event_t *e)
{
    lv_obj_t *sw = lv_event_get_target(e);
    bool checked = lv_obj_has_state(sw, LV_STATE_CHECKED);
    
    settings_wifi_enable(checked);
    
    // 更新扫描按钮状态
    if (scan_btn) {
        if (checked) {
            lv_obj_clear_state(scan_btn, LV_STATE_DISABLED);
        } else {
            lv_obj_add_state(scan_btn, LV_STATE_DISABLED);
        }
    }
}

// 扫描按钮回调
static void scan_btn_cb(lv_event_t *e)
{
    if (!wifi_enabled) return;
    
    ESP_LOGI(TAG, "Starting WiFi scan...");
    settings_wifi_scan();
    
    if (status_label) {
        lv_label_set_text(status_label, "Scanning...");
    }
}

// 返回按钮回调
static void back_btn_cb(lv_event_t *e)
{
    ui_settings_navigate_to(SETTINGS_MAIN);
}

lv_obj_t* settings_wifi_create(lv_obj_t *parent)
{
    wifi_page = lv_obj_create(parent);
    lv_obj_set_size(wifi_page, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(wifi_page, lv_color_hex(UBUNTU_DARK), 0);
    lv_obj_set_style_border_width(wifi_page, 0, 0);
    lv_obj_set_style_radius(wifi_page, 0, 0);
    lv_obj_set_style_pad_all(wifi_page, 20, 0);

    // 标题栏
    lv_obj_t *header = lv_obj_create(wifi_page);
    lv_obj_set_size(header, LV_PCT(100), 60);
    lv_obj_set_style_bg_color(header, lv_color_hex(0x2C2C2C), 0);
    lv_obj_set_style_border_width(header, 0, 0);
    lv_obj_set_style_radius(header, 8, 0);
    lv_obj_set_style_pad_all(header, 15, 0);
    lv_obj_align(header, LV_ALIGN_TOP_MID, 0, 0);

    // 返回按钮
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

    // 标题
    lv_obj_t *title = lv_label_create(header);
    lv_label_set_text(title, LV_SYMBOL_WIFI " Wi-Fi");
    lv_obj_set_style_text_color(title, lv_color_white(), 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_24, 0);
    lv_obj_align(title, LV_ALIGN_CENTER, 0, 0);

    // WiFi开关
    lv_obj_t *switch_cont = lv_obj_create(wifi_page);
    lv_obj_set_size(switch_cont, LV_PCT(100), 60);
    lv_obj_set_pos(switch_cont, 0, 70);
    lv_obj_set_style_bg_color(switch_cont, lv_color_hex(0x2C2C2C), 0);
    lv_obj_set_style_border_width(switch_cont, 0, 0);
    lv_obj_set_style_radius(switch_cont, 8, 0);
    lv_obj_set_style_pad_all(switch_cont, 15, 0);

    lv_obj_t *wifi_label = lv_label_create(switch_cont);
    lv_label_set_text(wifi_label, "Wi-Fi");
    lv_obj_set_style_text_color(wifi_label, lv_color_white(), 0);
    lv_obj_set_style_text_font(wifi_label, &lv_font_montserrat_18, 0);
    lv_obj_align(wifi_label, LV_ALIGN_LEFT_MID, 0, 0);

    wifi_switch = lv_switch_create(switch_cont);
    lv_obj_align(wifi_switch, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_set_style_bg_color(wifi_switch, lv_color_hex(UBUNTU_ORANGE), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_add_event_cb(wifi_switch, wifi_switch_cb, LV_EVENT_VALUE_CHANGED, NULL);

    if (wifi_enabled) {
        lv_obj_add_state(wifi_switch, LV_STATE_CHECKED);
    }

    // 状态标签
    status_label = lv_label_create(wifi_page);
    lv_label_set_text(status_label, wifi_enabled ? "Ready to scan" : "WiFi is off");
    lv_obj_set_style_text_color(status_label, lv_color_hex(0x888888), 0);
    lv_obj_set_style_text_font(status_label, &lv_font_montserrat_14, 0);
    lv_obj_set_pos(status_label, 0, 145);

    // 扫描按钮
    scan_btn = lv_btn_create(wifi_page);
    lv_obj_set_size(scan_btn, LV_PCT(100), 50);
    lv_obj_set_pos(scan_btn, 0, 175);
    lv_obj_set_style_bg_color(scan_btn, lv_color_hex(UBUNTU_ORANGE), 0);
    lv_obj_set_style_border_width(scan_btn, 0, 0);
    lv_obj_set_style_radius(scan_btn, 8, 0);

    lv_obj_t *scan_label = lv_label_create(scan_btn);
    lv_label_set_text(scan_label, LV_SYMBOL_REFRESH " Scan for Networks");
    lv_obj_set_style_text_color(scan_label, lv_color_white(), 0);
    lv_obj_set_style_text_font(scan_label, &lv_font_montserrat_16, 0);
    lv_obj_center(scan_label);

    lv_obj_add_event_cb(scan_btn, scan_btn_cb, LV_EVENT_CLICKED, NULL);

    if (!wifi_enabled) {
        lv_obj_add_state(scan_btn, LV_STATE_DISABLED);
    }

    // WiFi列表容器
    wifi_list = lv_obj_create(wifi_page);
    lv_obj_set_size(wifi_list, LV_PCT(100), SCREEN_HEIGHT - 400);
    lv_obj_set_pos(wifi_list, 0, 240);
    lv_obj_set_style_bg_color(wifi_list, lv_color_hex(0x2C2C2C), 0);
    lv_obj_set_style_border_width(wifi_list, 0, 0);
    lv_obj_set_style_radius(wifi_list, 8, 0);
    lv_obj_set_style_pad_all(wifi_list, 10, 0);
    lv_obj_set_style_pad_row(wifi_list, 8, 0);
    lv_obj_set_flex_flow(wifi_list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scrollbar_mode(wifi_list, LV_SCROLLBAR_MODE_AUTO);

    // 初始化WiFi列表
    settings_wifi_refresh_list();

    if (ui_update_timer == NULL) {
        ui_update_timer = lv_timer_create(ui_update_timer_cb, 100, NULL);
    }

    ESP_LOGI(TAG, "WiFi settings page created");

    return wifi_page;
}

void settings_wifi_enable(bool enable)
{
    wifi_enabled = enable;
    
    ESP_LOGI(TAG, "WiFi %s", enable ? "enabled" : "disabled");
    
    if (enable) {
        wifi_init();
        esp_wifi_start();
        
        wifi_status = WIFI_STATUS_DISCONNECTED;
        if (status_label) {
            lv_label_set_text(status_label, "WiFi enabled");
        }
        
        // 尝试自动连接保存的WiFi
        char saved_ssid[33] = {0};
        char saved_password[65] = {0};
        if (load_wifi_config(saved_ssid, saved_password)) {
            ESP_LOGI(TAG, "Auto-connecting to saved WiFi: %s", saved_ssid);
            wifi_connect(saved_ssid, saved_password);
        } else {
            // 没有保存的WiFi，自动扫描
            settings_wifi_scan();
        }
    } else {
        esp_wifi_stop();
        wifi_status = WIFI_STATUS_DISCONNECTED;
        connected_ssid[0] = 0;
        if (status_label) {
            lv_label_set_text(status_label, "WiFi is off");
        }
    }
    
    settings_wifi_refresh_list();
    settings_wifi_update_topbar_icon();
}

bool settings_wifi_is_enabled(void)
{
    return wifi_enabled;
}

void settings_wifi_scan(void)
{
    if (!wifi_enabled) {
        ESP_LOGW(TAG, "WiFi is not enabled, cannot scan");
        return;
    }
    
    ESP_LOGI(TAG, "Starting WiFi scan...");
    
    wifi_scan_config_t scan_config = {
        .ssid = NULL,
        .bssid = NULL,
        .channel = 0,
        .show_hidden = true,  // 显示隐藏的SSID
        .scan_type = WIFI_SCAN_TYPE_ACTIVE,  // 主动扫描
        .scan_time = {
            .active = {
                .min = 100,  // 每个信道最少扫描100ms
                .max = 300   // 每个信道最多扫描300ms
            }
        }
    };
    
    esp_err_t ret = esp_wifi_scan_start(&scan_config, false);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start WiFi scan: %s", esp_err_to_name(ret));
        
        if (status_label) {
            lv_label_set_text(status_label, "Scan failed");
        }
    }
}

wifi_status_t settings_wifi_get_status(void)
{
    return wifi_status;
}

void settings_wifi_update_topbar_icon(void)
{
    // 更新顶部栏的WiFi图标
    ui_topbar_update_wifi_status((int)wifi_status);
}

// 开机自动连接WiFi（从main.c调用）
void settings_wifi_auto_connect(void)
{
    ESP_LOGI(TAG, "Auto-connect on boot");
    
    // 初始化WiFi
    wifi_init();
    
    // 加载保存的WiFi配置
    char saved_ssid[33] = {0};
    char saved_password[65] = {0};
    
    if (load_wifi_config(saved_ssid, saved_password)) {
        ESP_LOGI(TAG, "Found saved WiFi config, enabling WiFi...");
        wifi_enabled = true;
        esp_wifi_start();
        wifi_connect(saved_ssid, saved_password);
    } else {
        ESP_LOGI(TAG, "No saved WiFi config");
    }
}