idf_component_register(
    SRCS 
        "ui.c"
        "ui_topbar.c"
        "ui_dock.c"
        "ui_desktop.c"
        "ui_settings.c"
        "lvgl_mouse_input.c"
        "settings/settings_display.c"
        "settings/settings_wifi.c"
        "settings/settings_bluetooth.c"
        "settings/settings_usb.c"
    INCLUDE_DIRS 
        "."
        "settings"
    REQUIRES 
        lvgl__lvgl
        esp_lvgl_port
        bsp_extra
        esp_wifi
        esp_event
        nvs_flash
        usb_driver
        
)



