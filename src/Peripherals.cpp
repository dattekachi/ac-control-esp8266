#include "Peripherals.h"
#include "Globals.h"
#include "WebManager.h"
#include <ESP8266WiFi.h>
#include <ESPAsyncWiFiManager.h>
#include "IRManager.h"
#include "DisplayManager.h"

extern DNSServer dns;

void tickLED() {
  digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));
}

void setupHardware() {
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, HIGH); // Initial LED OFF
  
  pinMode(kButtonPin, INPUT_PULLUP);
}

void handleQuickToggle() {
  // Update centralized state first
  currentState.power = !currentState.power;

  if (currentState.power) {
    LOG_PRINTF("[BUTTON] Quick AC Toggle: POWER ON (%dC, %s, %s Fan)\n", currentState.temp, currentState.mode.c_str(), currentState.fan.c_str());
  } else {
    LOG_PRINTLN("[BUTTON] Quick AC Toggle: POWER OFF");
  }

  // Load into IR library and flag for sending
  ac.next.protocol = strToDecodeType(currentState.protocol.c_str()); 
  ac.next.power = currentState.power;
  ac.next.celsius = true;
  ac.next.degrees = currentState.temp;
  ac.next.mode = getAcMode(currentState.mode);
  ac.next.fanspeed = getAcFan(currentState.fan);
  ac.next.swingv = getAcSwingV(currentState.swingv);
  ac.next.swingh = stdAc::swingh_t::kOff;
  requestAcSend = true;

  // Report changes to all Web UIs immediately
  broadcastState();
}

void handleTempChange(int delta) {
  // Auto turn on power if it was off
  if (!currentState.power) {
    currentState.power = true;
  }
  
  currentState.temp += delta;
  if (currentState.temp > AC_TEMP_MAX) currentState.temp = AC_TEMP_MIN;
  if (currentState.temp < AC_TEMP_MIN) currentState.temp = AC_TEMP_MAX;

  LOG_PRINTF("[BUTTON] Temp Changed: %dC\n", currentState.temp);

  // Load into IR library and flag for sending
  ac.next.protocol = strToDecodeType(currentState.protocol.c_str()); 
  ac.next.power = currentState.power;
  ac.next.celsius = true;
  ac.next.degrees = currentState.temp;
  ac.next.mode = getAcMode(currentState.mode);
  ac.next.fanspeed = getAcFan(currentState.fan);
  ac.next.swingv = getAcSwingV(currentState.swingv);
  ac.next.swingh = stdAc::swingh_t::kOff;
  requestAcSend = true;

  broadcastState();
}

void handleButtonFSM() {
  bool reading = (digitalRead(kButtonPin) == LOW);
  unsigned long currentMillis = millis();

  static bool isPressed = false;
  static unsigned long btnPressTime = 0;
  static unsigned long btnReleaseTime = 0;
  static int clickCount = 0;
  static bool hold2sTriggered = false;
  static bool hold5sTriggered = false;
  static bool hold10sTriggered = false;

  if (reading && !isPressed) {
    // Button just pressed
    isPressed = true;
    btnPressTime = currentMillis;
    hold2sTriggered = false;
    hold5sTriggered = false;
    hold10sTriggered = false;
    displayManager.wake();
  } 
  else if (!reading && isPressed) {
    // Button just released
    isPressed = false;
    unsigned long duration = currentMillis - btnPressTime;
    
    // Only count as a click if it was a short press (less than 1 second) and no long press was triggered
    if (duration > 20 && duration < 1000 && !hold2sTriggered) {
      clickCount++;
      btnReleaseTime = currentMillis;
    }
  }

  // Handle Long Press Events while button is held
  if (isPressed) {
    unsigned long holdTime = currentMillis - btnPressTime;
    
    if (holdTime > 2000 && holdTime < 5000 && !hold2sTriggered) {
      hold2sTriggered = true;
      handleQuickToggle(); // 2s Hold -> Power ON/OFF
    }
    else if (holdTime > 5000 && holdTime < 10000 && !hold5sTriggered) {
      hold5sTriggered = true;
      currentSysMode = SYS_LEARNING;
      learningStartTime = currentMillis;
      LOG_PRINTLN("\n[SYSTEM] ENTERED LEARNING MODE (10 SECONDS)");
    }
    else if (holdTime > 10000 && !hold10sTriggered) {
      hold10sTriggered = true;
      LOG_PRINTLN("\n[SYSTEM] HELD 10 SECONDS - RESETTING WIFI & REBOOTING");
      displayManager.showStatusScreen("WiFi Reset", "Rebooting...");
      AsyncWiFiManager wm(&server, &dns);
      wm.resetSettings();
      delay(2000);
      ESP.restart();
    }
  }

  // Handle Click Timeouts (Decide Single or Double Click)
  if (!isPressed && clickCount > 0) {
    if (currentMillis - btnReleaseTime > 300) { // 300ms window for multi-clicks
      if (clickCount == 1) {
        handleTempChange(-1); // Single click -> Decrease Temp
      } else if (clickCount >= 2) {
        handleTempChange(1);  // Double click -> Increase Temp
      }
      clickCount = 0; // Reset
    }
  }
}

void handleSystemModeFSM() {
  if (currentSysMode == SYS_LEARNING) {
    if (millis() - learningStartTime > LEARNING_TIMEOUT) {
      currentSysMode = SYS_NORMAL;
      LOG_PRINTLN("\n[SYSTEM] LEARNING TIMEOUT. Returning to normal mode.\n");
    }
  }
}

void handleLED() {
  unsigned long currentMillis = millis();

  // 1. Highest priority: Quick flash (IR send/receive)
  if (currentLedState == LED_FLASH) {
    digitalWrite(LED_BUILTIN, LOW); // LOW = ON (ESP8266)
    if (currentMillis - ledFlashTimer > 50) { // 50ms flash
      currentLedState = LED_IDLE;
    }
    return;
  }

  // 2. Learning mode (Solid ON)
  if (currentSysMode == SYS_LEARNING) {
    digitalWrite(LED_BUILTIN, LOW);
    return;
  }

  // 3. WiFi disconnected (1Hz blink)
  if (WiFi.status() != WL_CONNECTED) {
    if ((currentMillis / 500) % 2 == 0) {
      digitalWrite(LED_BUILTIN, LOW);
    } else {
      digitalWrite(LED_BUILTIN, HIGH);
    }
    return;
  }

  // Default: Normal (OFF)
  digitalWrite(LED_BUILTIN, HIGH);
}
