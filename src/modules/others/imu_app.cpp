#include "imu_app.h"

#if HAS_BMI270

#include "core/display.h"
#include "core/ui/ui.h"
#include "core/ui/ui_i18n.h"
#include "modules/imu/imu.h"
#include <math.h>

/*
 * Live BMI270 viewer for the Cardputer ADV: accel (g) and gyro (dps) readouts
 * refreshed at ~10 Hz next to a bubble level that follows the gravity projection
 * on the accelerometer's X/Y axes.  Leaving the app suspends the sensor so it
 * does not keep drawing power behind the menu (a later read wakes it again).
 */

namespace {

constexpr float LEVEL_FULL_SCALE_G = 0.5f; // 0.5 g of tilt moves the dot to the rim
constexpr int LEVEL_DOT_R = 5;
constexpr int VALUE_GAP = 12; // label width before a value starts
constexpr int REFRESH_MS = 100;

struct Screen {
    int levelCx;
    int levelCy;
    int levelR;
    int accX;     // accelerometer column
    int gyrX;     // gyroscope column
    int headerY;
    int rowY[3];  // one row per axis
};

Screen layout() {
    const int top = 4 + UI_FONT_MED + 4;             // below the title line
    const int bottom = tftHeight - UI_HINTBAR_H - 4; // above the hint line
    const int readoutW = 118;                        // room for two value columns

    Screen s;
    int r = (bottom - top) / 2 - 2;
    const int leftW = tftWidth - readoutW - UI_PAD * 2;
    if (r > leftW / 2 - 4) r = leftW / 2 - 4;
    if (r < 8) r = 8;
    s.levelCx = UI_PAD + leftW / 2;
    s.levelCy = (top + bottom) / 2;
    s.levelR = r;

    s.accX = tftWidth - UI_PAD - readoutW;
    s.gyrX = s.accX + readoutW / 2;
    s.headerY = top + 6;
    for (int i = 0; i < 3; i++) s.rowY[i] = s.headerY + 18 + i * 18;
    return s;
}

void drawTitle(bool sensorTag) {
    uiDrawText("IMU", UI_PAD, 4, UI_FONT_MED, bruceConfig.priColor, uiBg());
    if (sensorTag)
        uiDrawText("BMI270", tftWidth - UI_PAD, 6, UI_FONT_SMALL, uiMuted(), uiBg(), UI_ALIGN_RIGHT);
}

// Target mark at the centre of the level; the arms stay clear of where the
// resting dot sits so the mark reads as a cross even while the dot is centred.
void drawCentreMark(const Screen &s) {
    const uint16_t target = getComplementaryColor2(bruceConfig.priColor);
    const int inner = LEVEL_DOT_R + 2, len = 6;
    tft.drawFastHLine(s.levelCx - inner - len, s.levelCy, len, target);
    tft.drawFastHLine(s.levelCx + inner + 1, s.levelCy, len, target);
    tft.drawFastVLine(s.levelCx, s.levelCy - inner - len, len, target);
    tft.drawFastVLine(s.levelCx, s.levelCy + inner + 1, len, target);
}

void drawLevel(const Screen &s) {
    tft.fillCircle(s.levelCx, s.levelCy, s.levelR, uiBgAlt());
    tft.drawCircle(s.levelCx, s.levelCy, s.levelR, uiBgSel());
    // Cardinal ticks just inside the rim: the dot never reaches them.
    tft.drawFastVLine(s.levelCx, s.levelCy - s.levelR + 1, 4, uiDim());
    tft.drawFastVLine(s.levelCx, s.levelCy + s.levelR - 4, 4, uiDim());
    tft.drawFastHLine(s.levelCx - s.levelR + 1, s.levelCy, 4, uiDim());
    tft.drawFastHLine(s.levelCx + s.levelR - 4, s.levelCy, 4, uiDim());
    drawCentreMark(s);
}

void drawReadoutChrome(const Screen &s) {
    uiDrawText("ACC (g)", s.accX, s.headerY, UI_FONT_SMALL, uiMuted(), uiBg());
    uiDrawText("GYR (dps)", s.gyrX, s.headerY, UI_FONT_SMALL, uiMuted(), uiBg());
    const char *axis[3] = {"X", "Y", "Z"};
    for (int i = 0; i < 3; i++) {
        uiDrawText(axis[i], s.accX, s.rowY[i], UI_FONT_SMALL, uiDim(), uiBg());
        uiDrawText(axis[i], s.gyrX, s.rowY[i], UI_FONT_SMALL, uiDim(), uiBg());
    }
}

// Move the bubble; only the dot area is repainted, so the level chrome can stay
// on the glass untouched.  ax/ay are in g along the accelerometer's X/Y axes.
void drawBubble(const Screen &s, float ax, float ay, int &lastX, int &lastY) {
    tft.fillCircle(lastX, lastY, LEVEL_DOT_R + 1, uiBgAlt()); // erase the previous dot
    drawCentreMark(s);                                        // the eraser may have cut into it

    const int travel = s.levelR - LEVEL_DOT_R - 8;
    int dx = constrain((int)(ax / LEVEL_FULL_SCALE_G * travel), -travel, travel);
    int dy = constrain((int)(ay / LEVEL_FULL_SCALE_G * travel), -travel, travel);
    const float len = sqrtf((float)dx * dx + (float)dy * dy);
    if (len > travel) { // keep the dot inside the rim on diagonal tilts
        dx = (int)(dx * travel / len);
        dy = (int)(dy * travel / len);
    }

    lastX = s.levelCx + dx;
    lastY = s.levelCy + dy;
    tft.fillCircle(lastX, lastY, LEVEL_DOT_R, bruceConfig.priColor);
}

// Both values are formatted into fixed-width fields so every repaint lands on
// exactly the same pixels as the previous one - no clearing, no flicker.
void refresh(const Screen &s, int &lastX, int &lastY) {
    char buf[16];
    float ax, ay, az;
    if (imuReadAccel(ax, ay, az)) {
        snprintf(buf, sizeof(buf), "%+7.3f", ax);
        uiDrawText(buf, s.accX + VALUE_GAP, s.rowY[0], UI_FONT_SMALL, uiText(), uiBg());
        snprintf(buf, sizeof(buf), "%+7.3f", ay);
        uiDrawText(buf, s.accX + VALUE_GAP, s.rowY[1], UI_FONT_SMALL, uiText(), uiBg());
        snprintf(buf, sizeof(buf), "%+7.3f", az);
        uiDrawText(buf, s.accX + VALUE_GAP, s.rowY[2], UI_FONT_SMALL, uiText(), uiBg());
        drawBubble(s, ax, ay, lastX, lastY);
    }

    float gx, gy, gz;
    if (imuReadGyro(gx, gy, gz)) {
        snprintf(buf, sizeof(buf), "%+7.1f", gx);
        uiDrawText(buf, s.gyrX + VALUE_GAP, s.rowY[0], UI_FONT_SMALL, uiText(), uiBg());
        snprintf(buf, sizeof(buf), "%+7.1f", gy);
        uiDrawText(buf, s.gyrX + VALUE_GAP, s.rowY[1], UI_FONT_SMALL, uiText(), uiBg());
        snprintf(buf, sizeof(buf), "%+7.1f", gz);
        uiDrawText(buf, s.gyrX + VALUE_GAP, s.rowY[2], UI_FONT_SMALL, uiText(), uiBg());
    }
}

// Esc (or a "Main Menu" request from deeper menus) closes the app; flag it so
// the enclosing menu loops unwind as well.
bool exitRequested() {
    if (!check(EscPress) && !returnToMenu) return false;
    returnToMenu = true;
    return true;
}

// The driver note says the first read after the sensors are enabled can come
// back as all zeros (there is no data-ready gating), so drop one sample.
void dropFirstSample() {
    delay(15);
    float x, y, z;
    imuReadAccel(x, y, z);
}

} // namespace

void imu_app() {
    const bool ready = imuInit(); // one-time detection, ~0.2 s on first use per boot

    tft.fillScreen(uiBg());
    drawTitle(ready);

    if (!ready) {
        uiStrip(uiTranslate("BMI270 not detected"), uiText(), uiBgAlt());
        uiHintBar(uiTranslate("Press ESC to exit"));
        while (true) {
            InputHandler();
            if (exitRequested()) break;
            wakeUpScreen();
            delay(50);
        }
        imuSuspend();
        tft.fillScreen(uiBg());
        return;
    }

    dropFirstSample();

    const Screen s = layout();
    drawLevel(s);
    drawReadoutChrome(s);

    int lastX = s.levelCx, lastY = s.levelCy;
    float ax, ay, az;
    if (imuReadAccel(ax, ay, az)) drawBubble(s, ax, ay, lastX, lastY);
    uiHintBar(uiTranslate("Press ESC to exit"));

    while (true) {
        InputHandler();
        if (exitRequested()) break;
        wakeUpScreen();
        refresh(s, lastX, lastY);
        delay(REFRESH_MS);
    }

    imuSuspend();
    tft.fillScreen(uiBg());
}

#endif
