#include "usb_mouse_driver.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "usb/usb_host.h"
#include "usb/hid_host.h"
#include "usb/hid_usage_mouse.h"
#include <string.h>  // ⭐ 添加string.h

static const char *TAG = "USB_MOUSE";

#define MOUSE_EVENT_QUEUE_SIZE 20
#define USB_TASK_STACK_SIZE 4096
#define USB_TASK_PRIORITY 5

// 驱动状态结构
typedef struct {
    QueueHandle_t event_queue;
    hid_host_device_handle_t hid_device;
    usb_mouse_callback_t event_callback;
    usb_device_callback_t device_callback;
    void *event_callback_data;
    void *device_callback_data;
    bool is_connected;
    mouse_device_info_t device_info;  // ⭐ 使用新名称
    TaskHandle_t usb_task_handle;
    SemaphoreHandle_t mutex;
} usb_mouse_driver_t;

static usb_mouse_driver_t s_driver = {0};

/* ========== HID HOST 回调函数 ========== */

/**
 * @brief HID Host接口回调
 * 
 * ⭐ ESP-IDF v5.4 使用新API获取输入数据
 */
static void hid_host_interface_callback(hid_host_device_handle_t hid_device_handle,
                                        const hid_host_interface_event_t event,
                                        void *arg)
{
    uint8_t data[64];
    size_t data_length = 0;
    
    switch (event) {
    case HID_HOST_INTERFACE_EVENT_INPUT_REPORT:
        // ⭐ 使用新API：hid_host_device_get_raw_input_report_data
        esp_err_t ret = hid_host_device_get_raw_input_report_data(hid_device_handle,
                                                                   data,
                                                                   sizeof(data),
                                                                   &data_length);
        
        if (ret != ESP_OK || data_length < 3) {
            break;  // ⭐ 静默失败，不打印日志（减少CPU占用）
        }
        
        // 标准HID鼠标报告格式（Boot Protocol）
        usb_mouse_event_t mouse_event;
        mouse_event.buttons = data[0];
        mouse_event.x = (int8_t)data[1];
        mouse_event.y = (int8_t)data[2];
        mouse_event.wheel = (data_length >= 4) ? (int8_t)data[3] : 0;
        
        // ⭐⭐⭐ 添加限流：忽略零移动事件（减少队列压力）⭐⭐⭐
        static uint8_t last_buttons = 0;
        if (mouse_event.x == 0 && mouse_event.y == 0 && 
            mouse_event.wheel == 0 && mouse_event.buttons == last_buttons) {
            break;  // 没有变化，不发送事件
        }
        last_buttons = mouse_event.buttons;
        
        // 发送到队列
        if (s_driver.event_queue) {
            xQueueSend(s_driver.event_queue, &mouse_event, 0);  // 不阻塞
        }
        
        // 触发回调
        if (s_driver.event_callback) {
            s_driver.event_callback(&mouse_event, s_driver.event_callback_data);
        }
        break;
        
    case HID_HOST_INTERFACE_EVENT_DISCONNECTED:
        ESP_LOGI(TAG, "HID Device disconnected");
        s_driver.is_connected = false;
        s_driver.hid_device = NULL;
        
        if (s_driver.device_callback) {
            s_driver.device_callback(false, NULL, s_driver.device_callback_data);
        }
        break;
        
    case HID_HOST_INTERFACE_EVENT_TRANSFER_ERROR:
        // ⭐ 静默处理传输错误（游戏鼠标可能频繁报错）
        break;
        
    default:
        break;
    }
}

/**
 * @brief HID Host设备事件回调
 */
static void hid_host_device_callback(hid_host_device_handle_t hid_device_handle,
                                     const hid_host_driver_event_t event,
                                     void *arg)
{
    hid_host_dev_params_t dev_params;
    
    switch (event) {
    case HID_HOST_DRIVER_EVENT_CONNECTED:
        // 获取设备参数
        ESP_ERROR_CHECK(hid_host_device_get_params(hid_device_handle, &dev_params));
        
        ESP_LOGI(TAG, "HID Device connected:");
        ESP_LOGI(TAG, "  Address: %d", dev_params.addr);
        ESP_LOGI(TAG, "  Interface: %d", dev_params.iface_num);
        ESP_LOGI(TAG, "  Protocol: %s", 
                 (dev_params.proto == HID_PROTOCOL_MOUSE) ? "MOUSE" : "OTHER");
        
        // ⭐⭐⭐ 关键修复1: 只处理第一个鼠标接口 ⭐⭐⭐
        if (dev_params.proto == HID_PROTOCOL_MOUSE) {
            // 检查是否已经有鼠标连接（避免重复处理多个接口）
            if (s_driver.is_connected) {
                ESP_LOGW(TAG, "Mouse already connected, ignoring interface %d", 
                         dev_params.iface_num);
                return;
            }
            
            // ⭐ 使用新API获取设备信息（VID/PID）
            hid_host_dev_info_t dev_info;
            esp_err_t ret = hid_host_get_device_info(hid_device_handle, &dev_info);
            if (ret == ESP_OK) {
                s_driver.device_info.vid = dev_info.VID;
                s_driver.device_info.pid = dev_info.PID;
                s_driver.device_info.is_connected = true;
                
                // 使用 wcstombs 安全地转换宽字符串
                size_t conv_len;
                
                // 转换 Manufacturer
                conv_len = wcstombs(s_driver.device_info.manufacturer,
                                   dev_info.iManufacturer,
                                   sizeof(s_driver.device_info.manufacturer) - 1);
                if (conv_len == (size_t)-1) {
                    strncpy(s_driver.device_info.manufacturer, "Unknown", 
                           sizeof(s_driver.device_info.manufacturer) - 1);
                }
                s_driver.device_info.manufacturer[sizeof(s_driver.device_info.manufacturer) - 1] = '\0';
                
                // 转换 Product
                conv_len = wcstombs(s_driver.device_info.product,
                                   dev_info.iProduct,
                                   sizeof(s_driver.device_info.product) - 1);
                if (conv_len == (size_t)-1) {
                    strncpy(s_driver.device_info.product, "USB Mouse",
                           sizeof(s_driver.device_info.product) - 1);
                }
                s_driver.device_info.product[sizeof(s_driver.device_info.product) - 1] = '\0';
                
                ESP_LOGI(TAG, "  VID: 0x%04X", dev_info.VID);
                ESP_LOGI(TAG, "  PID: 0x%04X", dev_info.PID);
                ESP_LOGI(TAG, "  Manufacturer: %s", s_driver.device_info.manufacturer);
                ESP_LOGI(TAG, "  Product: %s", s_driver.device_info.product);
            } else {
                // 如果获取失败，使用默认值
                snprintf(s_driver.device_info.manufacturer, 
                        sizeof(s_driver.device_info.manufacturer),
                        "Unknown");
                snprintf(s_driver.device_info.product, 
                        sizeof(s_driver.device_info.product),
                        "USB Mouse");
            }
            
            // 打开设备并注册回调
            const hid_host_device_config_t dev_config = {
                .callback = hid_host_interface_callback,
                .callback_arg = NULL
            };
            
            ret = hid_host_device_open(hid_device_handle, &dev_config);
            if (ret != ESP_OK) {
                ESP_LOGE(TAG, "Failed to open HID device: %s", esp_err_to_name(ret));
                return;
            }
            
            // ⭐ 给设备一些时间准备好
            vTaskDelay(pdMS_TO_TICKS(100));
            
            // ⭐⭐⭐ 尝试设置Boot Protocol（游戏鼠标可能不支持）⭐⭐⭐
            ESP_LOGI(TAG, "Attempting to set Boot Protocol...");
            ret = hid_class_request_set_protocol(hid_device_handle, 
                                                 HID_REPORT_PROTOCOL_BOOT);
            
            if (ret == ESP_OK) {
                ESP_LOGI(TAG, "✓ Boot Protocol set successfully");
            } else if (ret == ESP_ERR_TIMEOUT || ret == ESP_ERR_INVALID_ARG) {
                ESP_LOGW(TAG, "⚠ Set protocol failed: %s, continuing anyway...", 
                         esp_err_to_name(ret));
            } else {
                ESP_LOGW(TAG, "⚠ Set protocol failed: %s, continuing anyway...", 
                         esp_err_to_name(ret));
            }
            
            // ⭐⭐⭐ 不管协议设置成功与否，都尝试启动设备 ⭐⭐⭐
            ESP_LOGI(TAG, "Starting HID device...");
            ret = hid_host_device_start(hid_device_handle);
            if (ret != ESP_OK) {
                ESP_LOGE(TAG, "✗ Failed to start HID device: %s", esp_err_to_name(ret));
                hid_host_device_close(hid_device_handle);
                return;
            }
            
            s_driver.hid_device = hid_device_handle;
            s_driver.is_connected = true;
            
            ESP_LOGI(TAG, "✓ Mouse ready for use!");
            
            // 通知UI设备已连接
            if (s_driver.device_callback) {
                s_driver.device_callback(true, &s_driver.device_info, 
                                       s_driver.device_callback_data);
            }
        } else {
            // ⭐⭐⭐ 关键修复2: 完全忽略非鼠标接口 ⭐⭐⭐
            ESP_LOGI(TAG, "Non-mouse interface detected (likely keyboard/RGB), ignoring");
        }
        break;
        
    default:
        break;
    }
}

/* ========== USB任务 ========== */

static void usb_host_task(void *arg)
{
    ESP_LOGI(TAG, "USB Host task started");
    
    while (1) {
        uint32_t event_flags;
        // ⭐ 从20ms增加到50ms，减少CPU占用
        usb_host_lib_handle_events(pdMS_TO_TICKS(50), &event_flags);
        
        if (event_flags & USB_HOST_LIB_EVENT_FLAGS_NO_CLIENTS) {
            ESP_LOGI(TAG, "All clients deregistered");
            usb_host_device_free_all();
        }
        
        if (event_flags & USB_HOST_LIB_EVENT_FLAGS_ALL_FREE) {
            ESP_LOGI(TAG, "All devices freed");
        }
        
        // ⭐⭐⭐ 添加小延迟，让出CPU ⭐⭐⭐
        vTaskDelay(pdMS_TO_TICKS(1));
    }
}

/* ========== 公共API实现 ========== */

esp_err_t usb_mouse_driver_init(void)
{
    if (s_driver.event_queue) {
        ESP_LOGW(TAG, "Driver already initialized");
        return ESP_ERR_INVALID_STATE;
    }
    
    ESP_LOGI(TAG, "Initializing USB Mouse Driver...");
    
    // 创建事件队列
    s_driver.event_queue = xQueueCreate(MOUSE_EVENT_QUEUE_SIZE, sizeof(usb_mouse_event_t));
    if (!s_driver.event_queue) {
        ESP_LOGE(TAG, "Failed to create event queue");
        return ESP_ERR_NO_MEM;
    }
    
    // 创建互斥锁
    s_driver.mutex = xSemaphoreCreateMutex();
    if (!s_driver.mutex) {
        vQueueDelete(s_driver.event_queue);
        return ESP_ERR_NO_MEM;
    }
    
    // 1. 安装USB Host库
    const usb_host_config_t host_config = {
        .skip_phy_setup = false,
        .intr_flags = ESP_INTR_FLAG_LEVEL1,
    };
    
    esp_err_t ret = usb_host_install(&host_config);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "USB Host install failed: %s", esp_err_to_name(ret));
        goto cleanup;
    }
    
    // 2. 创建USB任务
    BaseType_t task_created = xTaskCreate(usb_host_task, 
                                          "usb_host_task",
                                          USB_TASK_STACK_SIZE,
                                          NULL,
                                          USB_TASK_PRIORITY,
                                          &s_driver.usb_task_handle);
    if (task_created != pdPASS) {
        ESP_LOGE(TAG, "Failed to create USB task");
        usb_host_uninstall();
        ret = ESP_ERR_NO_MEM;
        goto cleanup;
    }
    
    // 3. 安装HID Host驱动
    const hid_host_driver_config_t hid_config = {
        .create_background_task = true,
        .task_priority = USB_TASK_PRIORITY - 1,
        .stack_size = 4096,
        .core_id = tskNO_AFFINITY,
        .callback = hid_host_device_callback,
        .callback_arg = NULL
    };
    
    ret = hid_host_install(&hid_config);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "HID Host install failed: %s", esp_err_to_name(ret));
        vTaskDelete(s_driver.usb_task_handle);
        usb_host_uninstall();
        goto cleanup;
    }
    
    ESP_LOGI(TAG, "✓ USB Mouse Driver initialized successfully");
    ESP_LOGI(TAG, "  Waiting for mouse to be connected...");
    
    return ESP_OK;
    
cleanup:
    if (s_driver.event_queue) {
        vQueueDelete(s_driver.event_queue);
        s_driver.event_queue = NULL;
    }
    if (s_driver.mutex) {
        vSemaphoreDelete(s_driver.mutex);
        s_driver.mutex = NULL;
    }
    return ret;
}

esp_err_t usb_mouse_driver_deinit(void)
{
    if (s_driver.hid_device) {
        hid_host_device_close(s_driver.hid_device);
    }
    
    hid_host_uninstall();
    
    if (s_driver.usb_task_handle) {
        vTaskDelete(s_driver.usb_task_handle);
        s_driver.usb_task_handle = NULL;
    }
    
    usb_host_uninstall();
    
    if (s_driver.event_queue) {
        vQueueDelete(s_driver.event_queue);
        s_driver.event_queue = NULL;
    }
    
    if (s_driver.mutex) {
        vSemaphoreDelete(s_driver.mutex);
        s_driver.mutex = NULL;
    }
    
    memset(&s_driver, 0, sizeof(s_driver));
    
    ESP_LOGI(TAG, "USB Mouse Driver deinitialized");
    return ESP_OK;
}

void usb_mouse_register_callback(usb_mouse_callback_t callback, void *user_data)
{
    s_driver.event_callback = callback;
    s_driver.event_callback_data = user_data;
}

void usb_mouse_register_device_callback(usb_device_callback_t callback, void *user_data)
{
    s_driver.device_callback = callback;
    s_driver.device_callback_data = user_data;
}

bool usb_mouse_get_event(usb_mouse_event_t *event)
{
    if (!s_driver.event_queue || !event) {
        return false;
    }
    
    return xQueueReceive(s_driver.event_queue, event, 0) == pdTRUE;
}

bool usb_mouse_is_connected(void)
{
    return s_driver.is_connected;
}

esp_err_t usb_mouse_get_device_info(mouse_device_info_t *info)
{
    if (!info) {
        return ESP_ERR_INVALID_ARG;
    }
    
    if (!s_driver.is_connected) {
        return ESP_ERR_NOT_FOUND;
    }
    
    if (xSemaphoreTake(s_driver.mutex, pdMS_TO_TICKS(100))) {
        memcpy(info, &s_driver.device_info, sizeof(mouse_device_info_t));
        xSemaphoreGive(s_driver.mutex);
        return ESP_OK;
    }
    
    return ESP_ERR_TIMEOUT;
}