#pragma once
#include "djui.h"

void djui_fps_display_update(u32 fps);
u32 djui_fps_display_get_last_fps(void);
void djui_fps_display_render(void);
void djui_fps_display_create(void);
void djui_fps_display_destroy(void);
