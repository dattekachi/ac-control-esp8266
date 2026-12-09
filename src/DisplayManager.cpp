#include "DisplayManager.h"
#include <ESP8266WiFi.h>
#include <time.h>

// FreeFonts are automatically included by TFT_eSPI.h when LOAD_GFXFF is defined in platformio.ini

DisplayManager displayManager;

DisplayManager::DisplayManager() : tft(TFT_eSPI()), tempSprite(TFT_eSprite(&tft)) {
}

void DisplayManager::begin() {
    tft.begin();
    tft.setRotation(0); // Portrait for 1.47" (172x320)
    tft.fillScreen(COLOR_BG);
    
    // Create 1-bit sprite for temperature (reduces RAM from 25KB to 1.5KB)
    tempSprite.setColorDepth(1);
    tempSprite.createSprite(140, 90);
    tempSprite.fillSprite(0);

#ifdef TFT_BL
    if (TFT_BL >= 0) {
        pinMode(TFT_BL, OUTPUT);
        analogWriteRange(255);
        analogWriteFreq(1000);
        currentBacklight = 0; // Force initial PWM write
        setBacklight(TFT_BL_BRIGHT);
    }
#endif
    lastActivityMs = millis();

    showBootScreen();
}

void DisplayManager::setBacklight(uint8_t level) {
#ifdef TFT_BL
    if (TFT_BL < 0 || level == currentBacklight) return;
    currentBacklight = level;
    analogWrite(TFT_BL, level);
#endif
}

void DisplayManager::wake() {
    lastActivityMs = millis();
    setBacklight(TFT_BL_BRIGHT);
}

void DisplayManager::updateBacklight() {
    if (currentSysMode == SYS_LEARNING) {
        setBacklight(TFT_BL_BRIGHT);
        return;
    }

    if (millis() - lastActivityMs >= TFT_DIM_TIMEOUT_MS) {
        time_t now = time(nullptr);
        struct tm* timeinfo = localtime(&now);
        bool isNight = (timeinfo != nullptr && timeinfo->tm_year >= 120 &&
                        (timeinfo->tm_hour >= TFT_NIGHT_START_HOUR || timeinfo->tm_hour < TFT_NIGHT_END_HOUR));
        setBacklight(isNight ? TFT_BL_NIGHT : TFT_BL_DIM);
    } else {
        setBacklight(TFT_BL_BRIGHT);
    }
}

void DisplayManager::showConfigPortalScreen(const String& apName) {
    wake();
    tft.fillScreen(COLOR_BG);
    tft.setTextDatum(MC_DATUM);

    tft.setFreeFont(&FreeSansBold12pt7b);
    tft.setTextColor(COLOR_COOL, COLOR_BG);
    tft.drawString("WiFi Setup", tft.width() / 2, 70);

    tft.setFreeFont(NULL);
    tft.setTextColor(COLOR_DIM, COLOR_BG);
    tft.drawString("Connect to AP:", tft.width() / 2, 125, 2);

    tft.setTextColor(COLOR_TEXT, COLOR_BG);
    tft.drawString(apName, tft.width() / 2, 150, 2);

    tft.setTextColor(COLOR_ON, COLOR_BG);
    tft.drawString("Open: 192.168.4.1", tft.width() / 2, 195, 2);
}

void DisplayManager::showStatusScreen(const char* title, const char* subtitle) {
    wake();
    tft.fillScreen(COLOR_BG);
    tft.setTextDatum(MC_DATUM);

    tft.setFreeFont(&FreeSansBold12pt7b);
    tft.setTextColor(COLOR_TEXT, COLOR_BG);
    tft.drawString(title, tft.width() / 2, tft.height() / 2 - 20);

    tft.setFreeFont(&FreeSansBold9pt7b);
    tft.setTextColor(COLOR_DIM, COLOR_BG);
    tft.drawString(subtitle, tft.width() / 2, tft.height() / 2 + 15);
}

void DisplayManager::drawLearningScreen(int secondsLeft) {
    if (lastRenderedSysMode != SYS_LEARNING) {
        tft.fillScreen(COLOR_BG);
        tft.setTextDatum(MC_DATUM);

        tft.setFreeFont(&FreeSansBold12pt7b);
        tft.setTextColor(COLOR_HEAT, COLOR_BG);
        tft.drawString("IR LEARNING", tft.width() / 2, 85);

        tft.setFreeFont(NULL);
        tft.setTextColor(COLOR_DIM, COLOR_BG);
        tft.drawString("Point remote", tft.width() / 2, 135, 2);
        tft.drawString("& press button", tft.width() / 2, 158, 2);
    }

    // Refresh only the countdown region to avoid full-screen flicker
    tft.fillRect(20, 195, tft.width() - 40, 40, COLOR_BG);
    tft.setFreeFont(&FreeSansBold12pt7b);
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(COLOR_TEXT, COLOR_BG);
    tft.drawString(String(secondsLeft) + "s", tft.width() / 2, 215);
}

void DisplayManager::showBootScreen() {
    tft.fillScreen(COLOR_BG);
    tft.setTextColor(COLOR_TEXT, COLOR_BG);
    tft.setFreeFont(&FreeSansBold12pt7b);
    tft.setTextDatum(MC_DATUM);
    tft.drawString("Smart AC", tft.width() / 2, tft.height() / 2 - 20);
    
    tft.setFreeFont(&FreeSansBold9pt7b);
    tft.setTextColor(COLOR_DIM, COLOR_BG);
    tft.drawString("Booting...", tft.width() / 2, tft.height() / 2 + 15);
}

void DisplayManager::drawStaticUI() {
    wake();
    tft.fillScreen(COLOR_BG);
    
    // Force initial draw of all components
    lastWifiLevel = -1; // Will be immediately updated in update()
    lastIpStr = "";
    updatePowerState();
    updateModeIcon();
    updateFanIcon();
    updateTemp();
    updateTimerBar();
    updateIpBar();
    
    lastRenderedState = currentState;
    lastRenderedSysMode = SYS_NORMAL;
}

void DisplayManager::update() {
    // Limit update rate
    if (millis() - lastUpdateMs < 200) return;
    lastUpdateMs = millis();

    updateBacklight();

    // Handle IR Learning screen overlay
    if (currentSysMode == SYS_LEARNING) {
        unsigned long elapsed = millis() - learningStartTime;
        unsigned long remaining = (elapsed < LEARNING_TIMEOUT) ? (LEARNING_TIMEOUT - elapsed) : 0;
        int secLeft = (int)((remaining + 999) / 1000);

        if (lastRenderedSysMode != SYS_LEARNING) {
            wake();
            drawLearningScreen(secLeft);
            lastRenderedSysMode = SYS_LEARNING;
            lastLearningDrawMs = millis();
        } else if (millis() - lastLearningDrawMs >= 500) {
            drawLearningScreen(secLeft);
            lastLearningDrawMs = millis();
        }
        return;
    } else if (lastRenderedSysMode == SYS_LEARNING) {
        drawStaticUI();
        return;
    }

    // Update WiFi Icon based on RSSI and IP bar every 2 seconds
    if (millis() - lastWifiCheckMs > 2000) {
        lastWifiCheckMs = millis();
        int currentLevel = 0;
        String currentIp = "Offline";
        if (WiFi.status() == WL_CONNECTED) {
            long rssi = WiFi.RSSI();
            if (rssi > -60) currentLevel = 3;
            else if (rssi > -75) currentLevel = 2;
            else currentLevel = 1;
            currentIp = WiFi.localIP().toString();
        }
        if (currentLevel != lastWifiLevel) {
            lastWifiLevel = currentLevel;
            updateWifiIcon(currentLevel);
        }
        if (currentIp != lastIpStr) {
            updateIpBar();
        }
    }

    bool stateChanged = false;
    if (currentState.power != lastRenderedState.power) stateChanged = true;
    if (currentState.temp != lastRenderedState.temp) stateChanged = true;
    if (currentState.mode != lastRenderedState.mode) stateChanged = true;
    if (currentState.fan != lastRenderedState.fan) stateChanged = true;
    if (currentState.swingv != lastRenderedState.swingv) stateChanged = true;

    if (stateChanged) {
        wake();
        updatePowerState();
        updateTemp();
        updateModeIcon();
        updateFanIcon();
        
        lastRenderedState = currentState;
    }

    bool timerChanged = (acTimer.active != lastTimerActive ||
                         acTimer.targetHour != lastTimerHour ||
                         acTimer.targetMinute != lastTimerMinute ||
                         acTimer.power != lastTimerPower ||
                         acTimer.repeatDaily != lastTimerRepeat);
    if (timerChanged) {
        wake();
        updateTimerBar();
    }
}

void DisplayManager::updateWifiIcon(int level) {
    int x = tft.width() - 25;
    int y = 20;
    
    // Clear background
    tft.fillRoundRect(x - 15, y - 15, 35, 30, 5, COLOR_BG);
    
    if (level > 0) {
        // Draw 3 Wi-Fi arcs (centered at 180 degrees to point UP)
        // Level 3 (Strong)
        if (level >= 3) tft.drawArc(x, y, 12, 10, 135, 225, COLOR_TEXT, COLOR_BG);
        else tft.drawArc(x, y, 12, 10, 135, 225, COLOR_DIM, COLOR_BG);
        
        // Level 2 (Medium)
        if (level >= 2) tft.drawArc(x, y, 8, 6, 135, 225, COLOR_TEXT, COLOR_BG);
        else tft.drawArc(x, y, 8, 6, 135, 225, COLOR_DIM, COLOR_BG);
        
        // Level 1 (Weak - Solid pie slice "pizza" shape)
        tft.drawArc(x, y, 4, 0, 135, 225, COLOR_TEXT, COLOR_BG);
    } else {
        // Draw an 'X' or disconnected icon
        tft.drawLine(x - 5, y - 5, x + 5, y + 5, COLOR_HEAT);
        tft.drawLine(x + 5, y - 5, x - 5, y + 5, COLOR_HEAT);
    }
}

void DisplayManager::updatePowerState() {
    // Clear the top-left area
    tft.fillRect(5, 5, 55, 30, COLOR_BG);
    
    tft.setFreeFont(&FreeSansBold9pt7b);
    tft.setTextDatum(ML_DATUM); // Middle Left alignment
    
    if (currentState.power) {
        tft.setTextColor(COLOR_ON);
        tft.drawString("ON", 10, 20);
    } else {
        tft.setTextColor(COLOR_DIM);
        tft.drawString("OFF", 10, 20);
    }
}

void DisplayManager::updateTemp() {
    tempSprite.fillSprite(0);
    tempSprite.setTextDatum(MC_DATUM);

    if (!currentState.power) {
        tempSprite.setTextColor(1, 0);
        tempSprite.setFreeFont(&FreeSansBold24pt7b);
        tempSprite.drawString("--", tempSprite.width()/2, tempSprite.height()/2 - 10);
        tempSprite.setBitmapColor(COLOR_DIM, COLOR_BG);
    } else {
        uint16_t color = COLOR_TEXT;
        if (currentState.mode == "cool") color = COLOR_COOL;
        else if (currentState.mode == "heat") color = COLOR_HEAT;
        else if (currentState.mode == "fan") color = COLOR_FAN;
        else if (currentState.mode == "dry") color = COLOR_DRY;

        tempSprite.setTextColor(1, 0);
        
        // Draw huge temperature number using built-in Font 8 (75px)
        tempSprite.setFreeFont(NULL);
        String tempNum = String(currentState.temp);
        // Center the number perfectly since degree C is removed
        tempSprite.drawString(tempNum, tempSprite.width()/2, tempSprite.height()/2 + 4, 8);
        
        tempSprite.setBitmapColor(color, COLOR_BG);
    }
    
    // Push sprite slightly lower for balance
    tempSprite.pushSprite((tft.width() - tempSprite.width()) / 2, 85);
}

void DisplayManager::updateModeIcon() {
    // Mode Card (Left)
    tft.fillRoundRect(10, 220, 72, 70, 8, COLOR_CARD);
    tft.setFreeFont(&FreeSansBold9pt7b);
    tft.setTextDatum(MC_DATUM);
    
    if (!currentState.power) {
        tft.setTextColor(COLOR_DIM);
        tft.drawString("MODE", 46, 240);
        tft.drawString("--", 46, 270);
    } else {
        String modeStr = currentState.mode;
        modeStr.toUpperCase();
        
        tft.setTextColor(COLOR_DIM);
        tft.drawString("MODE", 46, 240);
        tft.setTextColor(COLOR_TEXT); // White
        tft.drawString(modeStr, 46, 270);
    }
}

void DisplayManager::updateFanIcon() {
    // Fan Card (Right)
    tft.fillRoundRect(90, 220, 72, 70, 8, COLOR_CARD);
    tft.setFreeFont(&FreeSansBold9pt7b);
    tft.setTextDatum(MC_DATUM);
    
    if (!currentState.power) {
        tft.setTextColor(COLOR_DIM);
        tft.drawString("FAN", 126, 240);
        tft.drawString("--", 126, 270);
    } else {
        tft.setTextColor(COLOR_DIM);
        tft.drawString("FAN", 126, 240);
        
        tft.setTextColor(COLOR_TEXT);
        String fanStr = currentState.fan;
        fanStr.toUpperCase();
        if (fanStr == "HIGH") fanStr = "HI";
        if (fanStr == "LOW") fanStr = "LO";
        if (fanStr == "MEDIUM") fanStr = "MED";
        if (fanStr == "AUTO") fanStr = "AUTO";
        
        tft.drawString(fanStr, 126, 270);
    }
}

void DisplayManager::updateTimerBar() {
    tft.fillRect(0, 182, tft.width(), 28, COLOR_BG);

    if (acTimer.active && acTimer.targetHour >= 0) {
        tft.fillRoundRect(16, 184, 140, 24, 12, COLOR_CARD);
        char buf[24];
        snprintf(buf, sizeof(buf), "%s %02d:%02d%s",
                 acTimer.power ? "ON" : "OFF",
                 acTimer.targetHour,
                 acTimer.targetMinute,
                 acTimer.repeatDaily ? " [R]" : "");

        tft.setFreeFont(NULL);
        tft.setTextDatum(MC_DATUM);
        tft.setTextColor(acTimer.power ? COLOR_ON : COLOR_HEAT, COLOR_CARD);
        tft.drawString(buf, tft.width() / 2, 196, 2);
    }

    lastTimerActive = acTimer.active;
    lastTimerHour = acTimer.targetHour;
    lastTimerMinute = acTimer.targetMinute;
    lastTimerPower = acTimer.power;
    lastTimerRepeat = acTimer.repeatDaily;
}

void DisplayManager::updateIpBar() {
    tft.fillRect(0, 296, tft.width(), 24, COLOR_BG);
    bool connected = (WiFi.status() == WL_CONNECTED);
    String ipText = connected ? WiFi.localIP().toString() : String("Offline");

    tft.setFreeFont(NULL);
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(connected ? COLOR_DIM : COLOR_HEAT, COLOR_BG);
    tft.drawString(ipText, tft.width() / 2, 307, 2);

    lastIpStr = ipText;
}
