#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_log.h"
#include "esp_err.h"
#include "esp_check.h"
#include "esp_memory_utils.h"
#include "esp_event.h"
#include "lvgl.h"
#include "bsp/esp-bsp.h"
#include "bsp/display.h"
#include "bsp_board_extra.h"

// 引入UI模块
#include "ui.h"
#include "ui_settings.h"
#include "settings_wifi.h"
#include "settings_bluetooth.h"
#include "settings_display.h"
#include "ui_topbar.h"


#include "lvgl_mouse_input.h"


static const char *TAG = "MAIN";

// 设置按钮回调函数
static void open_settings_callback(void)
{
    ESP_LOGI(TAG, "Opening settings from topbar");
    ui_settings_show();
}




// // ⭐ 蓝牙初始化任务（异步，不阻塞启动）
// static void bluetooth_init_task(void *arg)
// {
//     ESP_LOGI(TAG, "Bluetooth init task started");
    
//     // ⭐ 等待更长时间让ESP-Hosted完全初始化
//     vTaskDelay(pdMS_TO_TICKS(5000));
    
//     ESP_LOGI(TAG, "Initializing Bluetooth via ESP-Hosted...");
    
//     // 初始化Bluedroid协议栈
//     esp_err_t ret = esp_bluedroid_init();
//     if (ret != ESP_OK) {
//         ESP_LOGE(TAG, "Bluedroid init failed: %s", esp_err_to_name(ret));
//         vTaskDelete(NULL);
//         return;
//     }

//     ret = esp_bluedroid_enable();
//     if (ret != ESP_OK) {
//         ESP_LOGE(TAG, "Bluedroid enable failed: %s", esp_err_to_name(ret));
//         vTaskDelete(NULL);
//         return;
//     }

//     ESP_LOGI(TAG, "Bluetooth initialized successfully");
    
//     // 任务完成，删除自己
//     vTaskDelete(NULL);
// }

void app_main(void)
{
    ESP_LOGI(TAG, "Starting Ubuntu Desktop UI with Settings");

    // 初始化NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // 事件循环必须在WiFi之前创建
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    
    // 添加延迟，等待ESP-Hosted初始化（如果使用远程WiFi）
    ESP_LOGI(TAG, "Waiting for ESP-Hosted to initialize...");
    vTaskDelay(pdMS_TO_TICKS(2000));

    // ⭐ 创建蓝牙初始化任务（后台异步初始化，不阻塞UI）
    //xTaskCreate(bluetooth_init_task, "bt_init", 4096, NULL, 5, NULL);

    // 显示配置
    bsp_display_cfg_t cfg = {
        .lvgl_port_cfg = ESP_LVGL_PORT_INIT_CONFIG(),
        .buffer_size = BSP_LCD_DRAW_BUFF_SIZE,
        .double_buffer = BSP_LCD_DRAW_BUFF_DOUBLE,
        .flags = {
            .buff_dma = true,
            .buff_spiram = false,
            .sw_rotate = false,
        }
    };
    
    bsp_display_start_with_config(&cfg);
    bsp_display_brightness_init();
    bsp_display_backlight_on();

    bsp_display_lock(0);
    ui_init();
    ui_topbar_set_settings_callback(open_settings_callback);
    bsp_display_unlock();

    ESP_LOGI(TAG, "Ubuntu Desktop UI started successfully");

    // WiFi自动连接（现在slave设备应该已经准备好）
    settings_wifi_auto_connect();
    
    // 延迟后更新topbar图标
    vTaskDelay(pdMS_TO_TICKS(100));
    settings_wifi_update_topbar_icon();


    ret = lvgl_mouse_input_init(true);
    if (ret == ESP_OK) {
        ESP_LOGI(TAG, "✓ USB Mouse driver initialized successfully");
        ESP_LOGI(TAG, "");
        ESP_LOGI(TAG, "📌 Features:");
        ESP_LOGI(TAG, "   • Hot-plug support (connect/disconnect anytime)");
        ESP_LOGI(TAG, "   • Custom arrow cursor");
        ESP_LOGI(TAG, "   • Full LVGL integration");
        ESP_LOGI(TAG, "   • Button support (left/right/middle)");
        ESP_LOGI(TAG, "   • Smooth cursor movement");
        ESP_LOGI(TAG, "");
    } else {
        ESP_LOGE(TAG, "✗ Failed to initialize USB Mouse driver!");
        ESP_LOGE(TAG, "   System will continue without mouse support");
    }

    /* ========== 6. 系统就绪 ========== */
    ESP_LOGI(TAG, "========================================");
    ESP_LOGI(TAG, "✓ System initialized successfully!");
    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "💡 Tips:");
    ESP_LOGI(TAG, "   • Click Settings icon (top-right) to configure");
    ESP_LOGI(TAG, "   • Check 'USB Devices' in settings to see mouse info");
    ESP_LOGI(TAG, "   • Move mouse to control the cursor");
    ESP_LOGI(TAG, "   • Click anywhere to interact with UI");
    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "🎉 Ubuntu Desktop UI is now running!");
    ESP_LOGI(TAG, "========================================");

    ESP_LOGI(TAG, "Click Settings icon to open WiFi settings");

    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}


/* BLE GATT Server Example for ESP32-P4 with ESP-Hosted
 * 
 * ESP32-P4 (Host) connects to ESP32-C6 (Slave) via SDIO
 * This code runs on ESP32-P4 and uses C6's Bluetooth through ESP-Hosted
 *
 * This example code is in the Public Domain (or CC0 licensed, at your option.)
 */
// #include <stdio.h>
// #include <string.h>
// #include "freertos/FreeRTOS.h"
// #include "freertos/task.h"
// #include "freertos/event_groups.h"
// #include "esp_system.h"
// #include "esp_log.h"
// #include "nvs_flash.h"

// // ESP-Hosted 需要先初始化
// #include "esp_hosted_api.h"

// // 标准蓝牙API (通过ESP-Hosted转发到C6)
// #include "esp_bt.h"
// #include "esp_gap_ble_api.h"
// #include "esp_gatts_api.h"
// #include "esp_bt_main.h"
// #include "esp_gatt_common_api.h"

// #define GATTS_TAG "BLE_HOSTED"
// #define DEVICE_NAME "ESP-P4-BLE"

// // BLE广播参数
// static uint8_t adv_config_done = 0;
// #define adv_config_flag      (1 << 0)
// #define scan_rsp_config_flag (1 << 1)

// // 广播数据
// static uint8_t adv_data[] = {
//     0x02, 0x01, 0x06,  // Flags
//     0x0C, 0x09, 'E', 'S', 'P', '-', 'P', '4', '-', 'B', 'L', 'E'  // Complete local name
// };

// // 扫描响应数据
// static uint8_t scan_rsp_data[] = {
//     0x02, 0x01, 0x06,  // Flags
// };

// // 广播参数
// static esp_ble_adv_params_t adv_params = {
//     .adv_int_min        = 0x20,
//     .adv_int_max        = 0x40,
//     .adv_type           = ADV_TYPE_IND,
//     .own_addr_type      = BLE_ADDR_TYPE_PUBLIC,
//     .channel_map        = ADV_CHNL_ALL,
//     .adv_filter_policy  = ADV_FILTER_ALLOW_SCAN_ANY_CON_ANY,
// };

// // GATT服务和特征值定义
// #define GATTS_SERVICE_UUID   0x00FF
// #define GATTS_CHAR_UUID      0xFF01
// #define GATTS_NUM_HANDLE     4

// static uint8_t char_value[20] = {0x11, 0x22, 0x33};
// static uint16_t char_handle;

// static esp_gatt_char_prop_t char_property = ESP_GATT_CHAR_PROP_BIT_READ | 
//                                             ESP_GATT_CHAR_PROP_BIT_WRITE | 
//                                             ESP_GATT_CHAR_PROP_BIT_NOTIFY;

// // GATT接口和连接ID
// static uint16_t gatts_if_global;
// static uint16_t conn_id_global;

// // GAP事件处理
// static void gap_event_handler(esp_gap_ble_cb_event_t event, esp_ble_gap_cb_param_t *param)
// {
//     switch (event) {
//     case ESP_GAP_BLE_ADV_DATA_SET_COMPLETE_EVT:
//         adv_config_done &= (~adv_config_flag);
//         if (adv_config_done == 0) {
//             esp_ble_gap_start_advertising(&adv_params);
//         }
//         break;
//     case ESP_GAP_BLE_SCAN_RSP_DATA_SET_COMPLETE_EVT:
//         adv_config_done &= (~scan_rsp_config_flag);
//         if (adv_config_done == 0) {
//             esp_ble_gap_start_advertising(&adv_params);
//         }
//         break;
//     case ESP_GAP_BLE_ADV_START_COMPLETE_EVT:
//         if (param->adv_start_cmpl.status != ESP_BT_STATUS_SUCCESS) {
//             ESP_LOGE(GATTS_TAG, "Advertising start failed");
//         } else {
//             ESP_LOGI(GATTS_TAG, "Advertising started (via ESP-Hosted)");
//         }
//         break;
//     case ESP_GAP_BLE_ADV_STOP_COMPLETE_EVT:
//         ESP_LOGI(GATTS_TAG, "Advertising stopped");
//         break;
//     case ESP_GAP_BLE_UPDATE_CONN_PARAMS_EVT:
//         ESP_LOGI(GATTS_TAG, "Connection params updated: status=%d, conn_int=%d",
//                  param->update_conn_params.status,
//                  param->update_conn_params.conn_int);
//         break;
//     default:
//         break;
//     }
// }

// // GATTS事件处理
// static void gatts_event_handler(esp_gatts_cb_event_t event, esp_gatt_if_t gatts_if, 
//                                 esp_ble_gatts_cb_param_t *param)
// {
//     switch (event) {
//     case ESP_GATTS_REG_EVT:
//         ESP_LOGI(GATTS_TAG, "GATT server registered, app_id=%d", param->reg.app_id);
//         gatts_if_global = gatts_if;
        
//         // 设置设备名称
//         esp_ble_gap_set_device_name(DEVICE_NAME);
        
//         // 配置广播数据
//         esp_ble_gap_config_adv_data_raw(adv_data, sizeof(adv_data));
//         adv_config_done |= adv_config_flag;
        
//         // 配置扫描响应数据
//         esp_ble_gap_config_scan_rsp_data_raw(scan_rsp_data, sizeof(scan_rsp_data));
//         adv_config_done |= scan_rsp_config_flag;
        
//         // 创建服务
//         esp_ble_gatts_create_service(gatts_if, &(esp_gatt_srvc_id_t){
//             .is_primary = true,
//             .id = {
//                 .inst_id = 0,
//                 .uuid = {
//                     .len = ESP_UUID_LEN_16,
//                     .uuid = {.uuid16 = GATTS_SERVICE_UUID},
//                 }
//             }
//         }, GATTS_NUM_HANDLE);
//         break;
        
//     case ESP_GATTS_CREATE_EVT:
//         ESP_LOGI(GATTS_TAG, "Service created, handle=%d", param->create.service_handle);
        
//         esp_ble_gatts_start_service(param->create.service_handle);
        
//         // 添加特征值
//         esp_ble_gatts_add_char(param->create.service_handle,
//                                &(esp_bt_uuid_t){
//                                    .len = ESP_UUID_LEN_16,
//                                    .uuid = {.uuid16 = GATTS_CHAR_UUID},
//                                },
//                                ESP_GATT_PERM_READ | ESP_GATT_PERM_WRITE,
//                                char_property,
//                                &(esp_attr_value_t){
//                                    .attr_max_len = sizeof(char_value),
//                                    .attr_len = sizeof(char_value),
//                                    .attr_value = char_value,
//                                },
//                                NULL);
//         break;
        
//     case ESP_GATTS_ADD_CHAR_EVT:
//         ESP_LOGI(GATTS_TAG, "Characteristic added, attr_handle=%d", 
//                  param->add_char.attr_handle);
//         char_handle = param->add_char.attr_handle;
//         break;
        
//     case ESP_GATTS_CONNECT_EVT:
//         ESP_LOGI(GATTS_TAG, "Client connected, conn_id=%d, remote "ESP_BD_ADDR_STR"",
//                  param->connect.conn_id,
//                  ESP_BD_ADDR_HEX(param->connect.remote_bda));
//         conn_id_global = param->connect.conn_id;
//         break;
        
//     case ESP_GATTS_DISCONNECT_EVT:
//         ESP_LOGI(GATTS_TAG, "Client disconnected, restarting advertising");
//         esp_ble_gap_start_advertising(&adv_params);
//         break;
        
//     case ESP_GATTS_READ_EVT:
//         ESP_LOGI(GATTS_TAG, "Read request, handle=%d", param->read.handle);
        
//         esp_gatt_rsp_t rsp;
//         memset(&rsp, 0, sizeof(esp_gatt_rsp_t));
//         rsp.attr_value.handle = param->read.handle;
//         rsp.attr_value.len = sizeof(char_value);
//         memcpy(rsp.attr_value.value, char_value, sizeof(char_value));
//         esp_ble_gatts_send_response(gatts_if, param->read.conn_id, 
//                                     param->read.trans_id, ESP_GATT_OK, &rsp);
//         break;
        
//     case ESP_GATTS_WRITE_EVT:
//         ESP_LOGI(GATTS_TAG, "Write request, len=%d", param->write.len);
        
//         if (param->write.len <= sizeof(char_value)) {
//             memcpy(char_value, param->write.value, param->write.len);
//             ESP_LOGI(GATTS_TAG, "Received data:");
//             ESP_LOG_BUFFER_HEX(GATTS_TAG, char_value, param->write.len);
//         }
        
//         if (param->write.need_rsp) {
//             esp_ble_gatts_send_response(gatts_if, param->write.conn_id, 
//                                        param->write.trans_id, ESP_GATT_OK, NULL);
//         }
//         break;
        
//     default:
//         break;
//     }
// }

// void ble_init(void)
// {
//     esp_err_t ret;
    
//     ESP_LOGI(GATTS_TAG, "Initializing Bluetooth via ESP-Hosted");
    
//     // 释放经典蓝牙内存（仅使用BLE）
//     ESP_ERROR_CHECK(esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT));
    
//     // 初始化蓝牙控制器（通过ESP-Hosted SDIO到C6）
//     esp_bt_controller_config_t bt_cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
//     ret = esp_bt_controller_init(&bt_cfg);
//     if (ret) {
//         ESP_LOGE(GATTS_TAG, "BT controller init failed: %s", esp_err_to_name(ret));
//         return;
//     }
    
//     // 使能蓝牙控制器（BLE模式）
//     ret = esp_bt_controller_enable(ESP_BT_MODE_BLE);
//     if (ret) {
//         ESP_LOGE(GATTS_TAG, "BT controller enable failed: %s", esp_err_to_name(ret));
//         return;
//     }
    
//     // 初始化Bluedroid协议栈
//     ret = esp_bluedroid_init();
//     if (ret) {
//         ESP_LOGE(GATTS_TAG, "Bluedroid init failed: %s", esp_err_to_name(ret));
//         return;
//     }
    
//     ret = esp_bluedroid_enable();
//     if (ret) {
//         ESP_LOGE(GATTS_TAG, "Bluedroid enable failed: %s", esp_err_to_name(ret));
//         return;
//     }
    
//     // 注册GAP回调
//     ret = esp_ble_gap_register_callback(gap_event_handler);
//     if (ret) {
//         ESP_LOGE(GATTS_TAG, "GAP register failed: %s", esp_err_to_name(ret));
//         return;
//     }
    
//     // 注册GATTS回调
//     ret = esp_ble_gatts_register_callback(gatts_event_handler);
//     if (ret) {
//         ESP_LOGE(GATTS_TAG, "GATTS register failed: %s", esp_err_to_name(ret));
//         return;
//     }
    
//     // 注册应用
//     ret = esp_ble_gatts_app_register(0);
//     if (ret) {
//         ESP_LOGE(GATTS_TAG, "GATTS app register failed: %s", esp_err_to_name(ret));
//         return;
//     }
    
//     // 设置MTU
//     esp_err_t local_mtu_ret = esp_ble_gatt_set_local_mtu(500);
//     if (local_mtu_ret) {
//         ESP_LOGE(GATTS_TAG, "Set local MTU failed: %s", esp_err_to_name(local_mtu_ret));
//     }
    
//     ESP_LOGI(GATTS_TAG, "BLE GATT Server initialized via ESP-Hosted");
// }

// void app_main(void)
// {
//     esp_err_t ret;
    
//     // 初始化NVS
//     ret = nvs_flash_init();
//     if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
//         ESP_ERROR_CHECK(nvs_flash_erase());
//         ret = nvs_flash_init();
//     }
//     ESP_ERROR_CHECK(ret);
    
//     ESP_LOGI(GATTS_TAG, "ESP32-P4 + ESP32-C6 (ESP-Hosted) BLE Demo");
    
//     /* 
//      * 注意：ESP-Hosted需要先初始化SDIO通信
//      * 这部分通常在menuconfig中配置，或者需要调用：
//      * - esp_hosted_init() 或类似的初始化函数
//      * 
//      * 请参考你的ESP-Hosted版本的初始化步骤
//      */
    
//     // 初始化蓝牙（通过ESP-Hosted）
//     ble_init();
    
//     ESP_LOGI(GATTS_TAG, "System ready - BLE advertising started");
//     ESP_LOGI(GATTS_TAG, "You can now scan for '%s' using BLE scanner app", DEVICE_NAME);
// }

