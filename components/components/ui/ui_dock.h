#ifndef UI_DOCK_H
#define UI_DOCK_H

#include "lvgl.h"

lv_obj_t* ui_dock_create(lv_obj_t *parent);
void ui_dock_add_app(const char *icon, const char *name);

#endif // UI_DOCK_H