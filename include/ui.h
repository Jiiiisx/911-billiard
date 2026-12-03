#ifndef UI_H
#define UI_H

#include "raylib.h"
#include <stdbool.h>

/* Palette konsisten sesuai tema 911 Billiard di Figma */
#define UI_COL_FELT_DARK    ((Color){  24,  62,  41, 255 })
#define UI_COL_FELT_MID     ((Color){  34,  92,  58, 255 })
#define UI_COL_WOOD_DARK    ((Color){  56,  33,  19, 255 })
#define UI_COL_WOOD_MID     ((Color){  98,  58,  30, 255 })
#define UI_COL_GOLD         ((Color){ 214, 154,  42, 255 })
#define UI_COL_GOLD_BRIGHT  ((Color){ 245, 191,  72, 255 })
#define UI_COL_BTN_BROWN    ((Color){ 134,  70,  16, 255 })
#define UI_COL_BTN_CREAM    ((Color){ 235, 229, 217, 255 })
#define UI_COL_TEXT_DARK    ((Color){  32,  24,  18, 255 })
#define UI_COL_TEXT_LIGHT   ((Color){ 246, 243, 236, 255 })

typedef enum {
    ICON_GEAR = 0,
    ICON_BACK,
    ICON_TROPHY
} UiIconType;

void UiSetFonts(Font regular, Font bold);
void UiDrawText(const char *text, float x, float y, float fontSize, Color color);
void UiDrawTextBold(const char *text, float x, float y, float fontSize, Color color);
float UiMeasureText(const char *text, float fontSize);
float UiMeasureTextBold(const char *text, float fontSize);

void UiDrawTextureCover(Texture2D tex, float dstW, float dstH, Color tint);
void UiDrawBanner(Rectangle bounds, const char *title);
void UiDrawFooter(const char *versionText, const char *teamText);

bool UiButton(Rectangle bounds, const char *label, Color bgColor, Color textColor,
              Vector2 mouse, int fontSize);
bool UiHotspotButton(Rectangle bounds, float roundness, Vector2 mouse);
bool UiIconButton(Rectangle bounds, UiIconType icon, Vector2 mouse);
bool UiModeCard(Rectangle bounds, const char *titleLine1, const char *titleLine2,
                const char *subtitle, const char *extraLine,
                Color cardColor, Vector2 mouse);

bool UiSlider(Rectangle track, const char *label, float *value,
              float minVal, float maxVal, bool isPercent, Vector2 mouse);
bool UiPillSlider(Rectangle bar, float *value, float minVal, float maxVal,
                  bool isPercent, Vector2 mouse);
void UiTextInput(Rectangle bounds, char *buffer, int maxLen,
                 const char *placeholder, bool *focused, Vector2 mouse);

#endif /* UI_H */
