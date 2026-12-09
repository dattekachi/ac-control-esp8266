#pragma once

#include <TFT_eSPI.h>
#include "Config.h"
#include "Globals.h"

// Modern Color Palette (RGB565)
#define COLOR_BG     0x08A3  // Very dark blue/black
#define COLOR_CARD   0x1125  // Slightly lighter dark for cards
#define COLOR_TEXT   0xFFFF  // White
#define COLOR_DIM    0x7BEF  // Gray for inactive states
#define COLOR_ON     0x15D0  // Emerald Green for ON state
#define COLOR_COOL   0x345F  // Blue
#define COLOR_HEAT   0xFB20  // Orange/Red
#define COLOR_FAN    0x07E0  // Green (or use cyan)
#define COLOR_DRY    0xFDD0  // YellowGrey


class DisplayManager {
public:
    DisplayManager();
    void begin();
    void update();
    void showBootScreen();
    void drawStaticUI();
    void showConfigPortalScreen(const String& apName);
    void showStatusScreen(const char* title, const char* subtitle);
    void wake();

private:
    TFT_eSPI tft;
    TFT_eSprite tempSprite;
    
    ACState lastRenderedState;
    SystemMode lastRenderedSysMode = SYS_NORMAL;
    unsigned long lastLearningDrawMs = 0;
    bool lastTimerActive = false;
    int lastTimerHour = -1;
    int lastTimerMinute = -1;
    bool lastTimerPower = false;
    bool lastTimerRepeat = false;
    String lastIpStr = "";
    unsigned long lastActivityMs = 0;
    uint8_t currentBacklight = 255;
    int lastWifiLevel = -1; // -1=uninitialized, 0=disconnected, 1=weak, 2=med, 3=strong
    unsigned long lastWifiCheckMs = 0;
    unsigned long lastUpdateMs = 0;

    void setBacklight(uint8_t level);
    void updateBacklight();
    void updateTemp();
    void updateWifiIcon(int level);
    void updateModeIcon();
    void updateFanIcon();
    void updatePowerState();
    void updateTimerBar();
    void updateIpBar();
    void drawLearningScreen(int secondsLeft);
};

extern DisplayManager displayManager;
