#ifndef UI_DESKTOP_H
#define UI_DESKTOP_H

#include "lvgl.h"

lv_obj_t* ui_desktop_create(lv_obj_t *parent);
void ui_desktop_add_icon(const char *icon, const char *name, int x, int y);

#endif // UI_DESKTOP_H