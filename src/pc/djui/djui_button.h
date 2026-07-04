#pragma once
#include "djui.h"

struct DjuiButton {
    struct DjuiBase base;
    struct DjuiRect* rect;
    struct DjuiText* text;
    struct DjuiText* rightText;
    struct DjuiImage* rightIcon;
    u8 style;
    bool highlighted;
};

enum DjuiButtonStyle {
    DJUI_BUTTON_STYLE_NORMAL,
    DJUI_BUTTON_STYLE_BACK,
};

void djui_button_set_style(struct DjuiButton* button, enum DjuiButtonStyle style);
void djui_button_set_highlighted(struct DjuiButton* button, bool highlighted);
void djui_button_set_right_text(struct DjuiButton* button, const char* message, bool starIcon);

struct DjuiButton* djui_button_create(struct DjuiBase* parent, const char* message, enum DjuiButtonStyle style, void (*on_click)(struct DjuiBase*));
struct DjuiButton* djui_button_left_create(struct DjuiBase* parent, const char* message, enum DjuiButtonStyle style, void (*on_click)(struct DjuiBase*));
struct DjuiButton* djui_button_right_create(struct DjuiBase* parent, const char* message, enum DjuiButtonStyle style, void (*on_click)(struct DjuiBase*));
