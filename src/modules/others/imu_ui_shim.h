#pragma once
// Minimal stand-ins for the ui* helpers the IMU viewer was written against
// (Qwara-chan's private core/ui layer). Built on tft + bruceConfig theme colors.
#include "core/display.h"

#define UI_FONT_SMALL FP
#define UI_FONT_MED FM
#define UI_PAD BORDER_PAD_X
#define UI_HINTBAR_H (LH * FP + 6)
#define UI_ALIGN_LEFT 0
#define UI_ALIGN_RIGHT 1

// RGB565 blend: alpha/255 of fg over bg.
static inline uint16_t uiBlend565(uint8_t alpha, uint16_t fg, uint16_t bg) {
    const uint32_t a = alpha, ia = 255 - alpha;
    const uint32_t r = (((fg >> 11) & 0x1F) * a + ((bg >> 11) & 0x1F) * ia) / 255;
    const uint32_t g = (((fg >> 5) & 0x3F) * a + ((bg >> 5) & 0x3F) * ia) / 255;
    const uint32_t b = ((fg & 0x1F) * a + (bg & 0x1F) * ia) / 255;
    return (uint16_t)((r << 11) | (g << 5) | b);
}

static inline uint16_t uiBg() { return bruceConfig.bgColor; }
static inline uint16_t uiBgAlt() { return uiBlend565(40, bruceConfig.priColor, bruceConfig.bgColor); }
static inline uint16_t uiBgSel() { return uiBlend565(110, bruceConfig.priColor, bruceConfig.bgColor); }
static inline uint16_t uiDim() { return TFT_DARKGREY; }
static inline uint16_t uiMuted() { return TFT_LIGHTGREY; }
static inline uint16_t uiText() { return bruceConfig.secColor; }
static inline const char *uiTranslate(const char *s) { return s; }

static inline void uiDrawText(
    const char *text, int x, int y, uint8_t size, uint16_t fg, uint16_t bg, int align = UI_ALIGN_LEFT
) {
    tft.setTextSize(size);
    tft.setTextColor(fg, bg);
    if (align == UI_ALIGN_RIGHT) tft.drawRightString(text, x, y, 1);
    else tft.drawString(text, x, y, 1);
}

static inline void uiStrip(const char *text, uint16_t fg, uint16_t bg) {
    const int h = LH * FM + 8;
    const int y = (tftHeight - h) / 2;
    tft.fillRect(0, y, tftWidth, h, bg);
    tft.setTextSize(FM);
    tft.setTextColor(fg, bg);
    tft.drawCentreString(text, tftWidth / 2, y + 4, 1);
}

static inline void uiHintBar(const char *text) {
    const int y = tftHeight - UI_HINTBAR_H;
    tft.fillRect(0, y, tftWidth, UI_HINTBAR_H, uiBg());
    tft.setTextSize(FP);
    tft.setTextColor(uiMuted(), uiBg());
    tft.drawCentreString(text, tftWidth / 2, y + 3, 1);
}
