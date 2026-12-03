#include "ui.h"
#include "app_types.h"
#include "audio_mgr.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static Font g_fontRegular = { 0 };
static Font g_fontBold    = { 0 };

static Font ActiveFont(bool bold) {
    Font f = bold ? g_fontBold : g_fontRegular;
    if (f.texture.id == 0) {
        return GetFontDefault();
    }
    return f;
}

void UiSetFonts(Font regular, Font bold) {
    g_fontRegular = regular;
    g_fontBold    = bold;
}

void UiDrawText(const char *text, float x, float y, float fontSize, Color color) {
    DrawTextEx(ActiveFont(false), text, (Vector2){ x, y }, fontSize, 0.5f, color);
}

void UiDrawTextBold(const char *text, float x, float y, float fontSize, Color color) {
    DrawTextEx(ActiveFont(true), text, (Vector2){ x, y }, fontSize, 0.5f, color);
}

float UiMeasureText(const char *text, float fontSize) {
    return MeasureTextEx(ActiveFont(false), text, fontSize, 0.5f).x;
}

float UiMeasureTextBold(const char *text, float fontSize) {
    return MeasureTextEx(ActiveFont(true), text, fontSize, 0.5f).x;
}

static Color TintShift(Color c, int delta) {
    int r = c.r + delta;
    int g = c.g + delta;
    int b = c.b + delta;
    if (r < 0) r = 0;
    if (r > 255) r = 255;
    if (g < 0) g = 0;
    if (g > 255) g = 255;
    if (b < 0) b = 0;
    if (b > 255) b = 255;
    return (Color){ (unsigned char)r, (unsigned char)g, (unsigned char)b, c.a };
}

static void DrawStar5(Vector2 center, float outerR, float innerR, Color fill, Color outline) {
    const float pi = 3.14159265f;
    Vector2 pts[10];
    for (int i = 0; i < 10; i++) {
        float angle = -pi * 0.5f + i * (pi / 5.0f);
        float r = (i % 2 == 0) ? outerR : innerR;
        pts[i] = (Vector2){ center.x + cosf(angle) * r, center.y + sinf(angle) * r };
    }
    for (int i = 0; i < 10; i++) {
        Vector2 a = pts[i];
        Vector2 b = pts[(i + 1) % 10];
        DrawTriangle(center, b, a, fill);
        DrawLineEx(a, b, 2.0f, outline);
    }
}

void UiDrawTextureCover(Texture2D tex, float dstW, float dstH, Color tint) {
    if (tex.id == 0) return;

    float texRatio = (float)tex.width / (float)tex.height;
    float dstRatio = dstW / dstH;

    Rectangle src = { 0, 0, (float)tex.width, (float)tex.height };
    if (texRatio > dstRatio) {
        float newW = (float)tex.height * dstRatio;
        src.x = ((float)tex.width - newW) * 0.5f;
        src.width = newW;
    } else if (texRatio < dstRatio) {
        float newH = (float)tex.width / dstRatio;
        src.y = ((float)tex.height - newH) * 0.5f;
        src.height = newH;
    }

    Rectangle dst = { 0, 0, dstW, dstH };
    DrawTexturePro(tex, src, dst, (Vector2){ 0, 0 }, 0.0f, tint);
}

void UiDrawBanner(Rectangle bounds, const char *title) {
    /* 3 bintang emas di atas papan banner */
    float cx = bounds.x + bounds.width * 0.5f;
    float starY = bounds.y - 24.0f;
    DrawStar5((Vector2){ cx - 44.0f, starY + 4.0f }, 12.0f, 5.5f, UI_COL_GOLD_BRIGHT, UI_COL_WOOD_DARK);
    DrawStar5((Vector2){ cx,         starY - 4.0f }, 17.0f, 7.5f, UI_COL_GOLD_BRIGHT, UI_COL_WOOD_DARK);
    DrawStar5((Vector2){ cx + 44.0f, starY + 4.0f }, 12.0f, 5.5f, UI_COL_GOLD_BRIGHT, UI_COL_WOOD_DARK);

    /* Shadow & papan utama */
    Rectangle shadow = { bounds.x, bounds.y + 6.0f, bounds.width, bounds.height };
    DrawRectangleRounded(shadow, 0.22f, 12, Fade(BLACK, 0.45f));
    DrawRectangleRounded(bounds, 0.22f, 12, (Color){ 20, 56, 36, 255 });
    DrawRectangleRoundedLinesEx(bounds, 0.22f, 12, 4.0f, UI_COL_GOLD);

    Rectangle inner = { bounds.x + 6, bounds.y + 6, bounds.width - 12, bounds.height - 12 };
    DrawRectangleRoundedLinesEx(inner, 0.18f, 10, 1.5f, Fade(UI_COL_GOLD_BRIGHT, 0.5f));

    /* 4 baut kecil di tiap sudut */
    float pad = 16.0f;
    DrawCircleV((Vector2){ bounds.x + pad, bounds.y + pad }, 4.0f, (Color){ 150, 160, 155, 255 });
    DrawCircleV((Vector2){ bounds.x + bounds.width - pad, bounds.y + pad }, 4.0f, (Color){ 150, 160, 155, 255 });
    DrawCircleV((Vector2){ bounds.x + pad, bounds.y + bounds.height - pad }, 4.0f, (Color){ 150, 160, 155, 255 });
    DrawCircleV((Vector2){ bounds.x + bounds.width - pad, bounds.y + bounds.height - pad }, 4.0f, (Color){ 150, 160, 155, 255 });

    /* Emblem lingkaran kiri */
    Vector2 emblemCenter = { bounds.x + 76.0f, bounds.y + bounds.height * 0.5f };
    DrawCircleV(emblemCenter, 32.0f, (Color){ 18, 86, 56, 255 });
    DrawCircleLinesV(emblemCenter, 32.0f, UI_COL_GOLD);
    DrawCircleV(emblemCenter, 12.0f, (Color){ 20, 20, 22, 255 });
    DrawCircleV(emblemCenter, 5.5f, WHITE);
    UiDrawTextBold("911", emblemCenter.x - 13.0f, emblemCenter.y - 26.0f, 15.0f, (Color){ 224, 96, 52, 255 });

    /* Teks judul utama */
    float fontSize = 48.0f;
    float tw = UiMeasureTextBold(title, fontSize);
    float tx = bounds.x + 124.0f + (bounds.width - 140.0f - tw) * 0.5f;
    float ty = bounds.y + (bounds.height - fontSize) * 0.5f;
    UiDrawTextBold(title, tx + 2.0f, ty + 3.0f, fontSize, Fade(BLACK, 0.65f));
    UiDrawTextBold(title, tx, ty, fontSize, UI_COL_TEXT_LIGHT);
}

void UiDrawFooter(const char *versionText, const char *teamText) {
    float vw = UiMeasureTextBold(versionText, 24.0f);
    float tw = UiMeasureTextBold(teamText, 20.0f);
    UiDrawTextBold(versionText, VIRTUAL_WIDTH - vw - 26.0f, VIRTUAL_HEIGHT - 56.0f, 24.0f, UI_COL_TEXT_LIGHT);
    UiDrawTextBold(teamText,    VIRTUAL_WIDTH - tw - 26.0f, VIRTUAL_HEIGHT - 30.0f, 20.0f, Fade(UI_COL_TEXT_LIGHT, 0.88f));
}

bool UiButton(Rectangle bounds, const char *label, Color bgColor, Color textColor,
              Vector2 mouse, int fontSize) {
    bool hovered = CheckCollisionPointRec(mouse, bounds);
    bool pressed = hovered && IsMouseButtonDown(MOUSE_LEFT_BUTTON);
    bool clicked = hovered && IsMouseButtonReleased(MOUSE_LEFT_BUTTON);

    float yOffset = pressed ? 3.0f : (hovered ? -2.0f : 0.0f);
    Rectangle drawRect = { bounds.x, bounds.y + yOffset, bounds.width, bounds.height };
    Rectangle shadow   = { bounds.x, bounds.y + 5.0f, bounds.width, bounds.height };

    Color fill = bgColor;
    if (pressed)      fill = TintShift(bgColor, -22);
    else if (hovered) fill = TintShift(bgColor, 18);

    DrawRectangleRounded(shadow, 0.25f, 10, Fade(BLACK, 0.40f));
    DrawRectangleRounded(drawRect, 0.25f, 10, fill);
    DrawRectangleRoundedLinesEx(drawRect, 0.25f, 10, hovered ? 2.5f : 1.8f,
                                hovered ? UI_COL_GOLD_BRIGHT : (Color){ 36, 22, 12, 230 });

    float fs = (float)fontSize;
    float tw = UiMeasureTextBold(label, fs);
    float tx = drawRect.x + (drawRect.width - tw) * 0.5f;
    float ty = drawRect.y + (drawRect.height - fs) * 0.5f;
    UiDrawTextBold(label, tx + 1.0f, ty + 1.5f, fs, Fade(BLACK, 0.28f));
    UiDrawTextBold(label, tx, ty, fs, textColor);

    if (clicked) AudioPlayUiClick();
    return clicked;
}

bool UiHotspotButton(Rectangle bounds, float roundness, Vector2 mouse) {
    bool hovered = CheckCollisionPointRec(mouse, bounds);
    bool pressed = hovered && IsMouseButtonDown(MOUSE_LEFT_BUTTON);
    bool clicked = hovered && IsMouseButtonReleased(MOUSE_LEFT_BUTTON);

    if (pressed) {
        DrawRectangleRounded(bounds, roundness, 10, Fade(BLACK, 0.22f));
        DrawRectangleRoundedLinesEx(bounds, roundness, 10, 3.0f, UI_COL_GOLD);
    } else if (hovered) {
        DrawRectangleRounded(bounds, roundness, 10, Fade(WHITE, 0.13f));
        DrawRectangleRoundedLinesEx(bounds, roundness, 10, 3.0f, UI_COL_GOLD_BRIGHT);
    }

    if (clicked) AudioPlayUiClick();
    return clicked;
}

static void DrawGearGlyph(Vector2 c, float r, Color col) {
    const float pi = 3.14159265f;
    for (int i = 0; i < 8; i++) {
        float ang = i * (pi / 4.0f);
        Vector2 p = { c.x + cosf(ang) * r, c.y + sinf(ang) * r };
        DrawCircleV(p, r * 0.28f, col);
    }
    DrawCircleV(c, r * 0.85f, col);
    DrawCircleV(c, r * 0.38f, UI_COL_WOOD_MID);
}

static void DrawBackGlyph(Vector2 c, float s, Color col) {
    DrawLineEx((Vector2){ c.x + s * 0.45f, c.y }, (Vector2){ c.x - s * 0.45f, c.y }, 4.0f, col);
    DrawLineEx((Vector2){ c.x - s * 0.45f, c.y }, (Vector2){ c.x - s * 0.05f, c.y - s * 0.38f }, 4.0f, col);
    DrawLineEx((Vector2){ c.x - s * 0.45f, c.y }, (Vector2){ c.x - s * 0.05f, c.y + s * 0.38f }, 4.0f, col);
}

static void DrawTrophyGlyph(Vector2 c, float s, Color col) {
    DrawRectangleRounded((Rectangle){ c.x - s * 0.38f, c.y - s * 0.48f, s * 0.76f, s * 0.52f }, 0.45f, 8, col);
    DrawRectangle((int)(c.x - s * 0.12f), (int)(c.y + s * 0.02f), (int)(s * 0.24f), (int)(s * 0.28f), col);
    DrawRectangleRounded((Rectangle){ c.x - s * 0.34f, c.y + s * 0.26f, s * 0.68f, s * 0.18f }, 0.4f, 6, col);
    DrawCircleLines((int)(c.x - s * 0.44f), (int)(c.y - s * 0.25f), s * 0.16f, col);
    DrawCircleLines((int)(c.x + s * 0.44f), (int)(c.y - s * 0.25f), s * 0.16f, col);
}

bool UiIconButton(Rectangle bounds, UiIconType icon, Vector2 mouse) {
    bool hovered = CheckCollisionPointRec(mouse, bounds);
    bool pressed = hovered && IsMouseButtonDown(MOUSE_LEFT_BUTTON);
    bool clicked = hovered && IsMouseButtonReleased(MOUSE_LEFT_BUTTON);

    float yOff = pressed ? 2.0f : (hovered ? -2.0f : 0.0f);
    Rectangle r = { bounds.x, bounds.y + yOff, bounds.width, bounds.height };

    DrawRectangleRounded((Rectangle){ bounds.x, bounds.y + 4.0f, bounds.width, bounds.height },
                         0.25f, 8, Fade(BLACK, 0.45f));
    DrawRectangleRounded(r, 0.25f, 8, hovered ? TintShift(UI_COL_WOOD_MID, 18) : UI_COL_WOOD_MID);
    DrawRectangleRoundedLinesEx(r, 0.25f, 8, hovered ? 2.5f : 2.0f,
                                hovered ? UI_COL_GOLD_BRIGHT : UI_COL_WOOD_DARK);

    Vector2 center = { r.x + r.width * 0.5f, r.y + r.height * 0.5f };
    Color glyphCol = hovered ? UI_COL_GOLD_BRIGHT : UI_COL_BTN_CREAM;

    if (icon == ICON_GEAR) {
        DrawGearGlyph(center, r.width * 0.26f, glyphCol);
    } else if (icon == ICON_BACK) {
        DrawBackGlyph(center, r.width * 0.52f, glyphCol);
    } else if (icon == ICON_TROPHY) {
        DrawTrophyGlyph(center, r.width * 0.50f, glyphCol);
    }

    if (clicked) AudioPlayUiClick();
    return clicked;
}

bool UiModeCard(Rectangle bounds, const char *titleLine1, const char *titleLine2,
                const char *subtitle, const char *extraLine,
                Color cardColor, Vector2 mouse) {
    bool cardHover = CheckCollisionPointRec(mouse, bounds);
    float lift = cardHover ? -4.0f : 0.0f;

    Rectangle r = { bounds.x, bounds.y + lift, bounds.width, bounds.height };
    DrawRectangleRounded((Rectangle){ bounds.x, bounds.y + 8.0f, bounds.width, bounds.height },
                         0.08f, 10, Fade(BLACK, 0.42f));
    DrawRectangleRounded(r, 0.08f, 10, cardHover ? TintShift(cardColor, 10) : cardColor);
    DrawRectangleRoundedLinesEx(r, 0.08f, 10, cardHover ? 2.5f : 1.5f,
                                cardHover ? UI_COL_GOLD_BRIGHT : (Color){ 20, 14, 10, 210 });

    float tx = r.x + 26.0f;
    float ty = r.y + 24.0f;
    UiDrawTextBold(titleLine1, tx, ty, 34.0f, UI_COL_TEXT_LIGHT);
    if (titleLine2 != NULL && titleLine2[0] != '\0') {
        UiDrawTextBold(titleLine2, tx, ty + 36.0f, 34.0f, UI_COL_TEXT_LIGHT);
    }

    float subY = ty + 84.0f;
    DrawCircle((int)(tx + 10.0f), (int)(subY + 10.0f), 10.0f, Fade(WHITE, 0.18f));
    DrawCircleLines((int)(tx + 10.0f), (int)(subY + 10.0f), 10.0f, Fade(WHITE, 0.75f));
    UiDrawTextBold("8", tx + 6.0f, subY + 2.0f, 15.0f, UI_COL_TEXT_LIGHT);
    UiDrawText(subtitle, tx + 28.0f, subY, 19.0f, Fade(UI_COL_TEXT_LIGHT, 0.90f));

    if (extraLine != NULL && extraLine[0] != '\0') {
        UiDrawText(extraLine, tx, subY + 26.0f, 18.0f, Fade(UI_COL_TEXT_LIGHT, 0.75f));
    }

    Rectangle btnPlay = { r.x + 26.0f, r.y + r.height - 64.0f, 138.0f, 40.0f };
    return UiButton(btnPlay, "Play", UI_COL_GOLD, UI_COL_TEXT_DARK, mouse, 22);
}

bool UiSlider(Rectangle track, const char *label, float *value,
              float minVal, float maxVal, bool isPercent, Vector2 mouse) {
    bool changed = false;

    UiDrawTextBold(label, track.x, track.y - 32.0f, 24.0f, UI_COL_TEXT_LIGHT);

    Rectangle hitArea = { track.x - 10.0f, track.y - 10.0f, track.width + 20.0f, track.height + 20.0f };
    if (CheckCollisionPointRec(mouse, hitArea) && IsMouseButtonDown(MOUSE_LEFT_BUTTON)) {
        float t = (mouse.x - track.x) / track.width;
        if (t < 0.0f) t = 0.0f;
        if (t > 1.0f) t = 1.0f;
        *value = minVal + t * (maxVal - minVal);
        changed = true;
    }

    float norm = (*value - minVal) / (maxVal - minVal);
    if (norm < 0.0f) norm = 0.0f;
    if (norm > 1.0f) norm = 1.0f;

    DrawRectangleRounded(track, 0.5f, 8, (Color){ 32, 22, 16, 220 });
    DrawRectangleRoundedLinesEx(track, 0.5f, 8, 2.0f, UI_COL_WOOD_DARK);

    if (norm > 0.01f) {
        Rectangle fillRect = { track.x, track.y, track.width * norm, track.height };
        DrawRectangleRounded(fillRect, 0.5f, 8, UI_COL_BTN_CREAM);
    }

    float knobX = track.x + track.width * norm;
    float knobY = track.y + track.height * 0.5f;
    DrawCircleV((Vector2){ knobX, knobY }, track.height * 0.68f, UI_COL_GOLD_BRIGHT);
    DrawCircleLinesV((Vector2){ knobX, knobY }, track.height * 0.68f, UI_COL_WOOD_DARK);

    char valBuf[32];
    if (isPercent) {
        snprintf(valBuf, sizeof(valBuf), "%d%%", (int)roundf(*value));
    } else {
        snprintf(valBuf, sizeof(valBuf), "%.1f", *value);
    }
    float vw = UiMeasureTextBold(valBuf, 22.0f);
    UiDrawTextBold(valBuf, track.x + track.width - vw, track.y - 30.0f, 22.0f, UI_COL_GOLD_BRIGHT);

    return changed;
}

bool UiPillSlider(Rectangle bar, float *value, float minVal, float maxVal,
                  bool isPercent, Vector2 mouse) {
    bool changed = false;
    Rectangle hitArea = { bar.x - 6.0f, bar.y - 6.0f, bar.width + 12.0f, bar.height + 12.0f };
    bool hovered = CheckCollisionPointRec(mouse, hitArea);
    bool dragging = hovered && IsMouseButtonDown(MOUSE_LEFT_BUTTON);

    if (dragging) {
        float t = (mouse.x - bar.x) / bar.width;
        if (t < 0.0f) t = 0.0f;
        if (t > 1.0f) t = 1.0f;
        float raw = minVal + t * (maxVal - minVal);
        *value = roundf(raw);
        changed = true;
    }

    float norm = (*value - minVal) / (maxVal - minVal);
    if (norm < 0.0f) norm = 0.0f;
    if (norm > 1.0f) norm = 1.0f;

    /* Track pill gelap menutupi bar statis dari gambar Figma */
    DrawRectangleRounded(bar, 0.90f, 16, (Color){ 25, 25, 25, 255 });

    /* Fill bar abu-abu terang sesuai proporsi nilai */
    float fillW = bar.width * norm;
    if (fillW > 2.0f) {
        if (fillW < bar.height * 0.75f) fillW = bar.height * 0.75f;
        Rectangle fillRect = { bar.x + 1.5f, bar.y + 1.5f, fillW - 3.0f, bar.height - 3.0f };
        DrawRectangleRounded(fillRect, 0.90f, 16,
                             dragging ? (Color){ 238, 238, 238, 255 } : (Color){ 218, 218, 218, 255 });
    }

    /* Outline: hitam normal, emas menyala saat hover/drag */
    DrawRectangleRoundedLinesEx(bar, 0.90f, 16, hovered ? 2.5f : 2.0f,
                                hovered ? UI_COL_GOLD_BRIGHT : BLACK);

    /* Nilai angka di tengah bar dengan Poppins Bold */
    char valBuf[32];
    if (isPercent) {
        snprintf(valBuf, sizeof(valBuf), "%d%%", (int)roundf(*value));
    } else {
        snprintf(valBuf, sizeof(valBuf), "%d", (int)roundf(*value));
    }
    float fontSize = 22.0f;
    float tw = UiMeasureTextBold(valBuf, fontSize);
    float tx = bar.x + (bar.width - tw) * 0.5f;
    float ty = bar.y + (bar.height - fontSize) * 0.5f;
    Color textCol = (norm >= 0.48f) ? (Color){ 18, 18, 18, 255 } : UI_COL_TEXT_LIGHT;
    UiDrawTextBold(valBuf, tx, ty, fontSize, textCol);

    return changed;
}

void UiTextInput(Rectangle bounds, char *buffer, int maxLen,
                 const char *placeholder, bool *focused, Vector2 mouse) {
    if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
        *focused = CheckCollisionPointRec(mouse, bounds);
    }

    if (*focused) {
        int key = GetCharPressed();
        while (key > 0) {
            int len = (int)strlen(buffer);
            if (key >= 32 && key <= 125 && len < maxLen - 1) {
                buffer[len] = (char)key;
                buffer[len + 1] = '\0';
            }
            key = GetCharPressed();
        }
        if (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) {
            int len = (int)strlen(buffer);
            if (len > 0) {
                buffer[len - 1] = '\0';
            }
        }
    }

    DrawRectangleRounded(bounds, 0.22f, 8, (Color){ 24, 34, 28, 240 });
    DrawRectangleRoundedLinesEx(bounds, 0.22f, 8, *focused ? 2.5f : 1.5f,
                                *focused ? UI_COL_GOLD_BRIGHT : Fade(UI_COL_GOLD, 0.55f));

    float fs = 22.0f;
    float tx = bounds.x + 14.0f;
    float ty = bounds.y + (bounds.height - fs) * 0.5f;

    if (buffer[0] == '\0') {
        UiDrawText(placeholder, tx, ty, fs, Fade(UI_COL_TEXT_LIGHT, 0.45f));
    } else {
        UiDrawText(buffer, tx, ty, fs, UI_COL_TEXT_LIGHT);
    }

    if (*focused && ((int)(GetTime() * 2.0) % 2 == 0)) {
        float cw = UiMeasureText(buffer, fs);
        DrawRectangle((int)(tx + cw + 2.0f), (int)ty + 2, 2, (int)fs - 4, UI_COL_GOLD_BRIGHT);
    }
}
