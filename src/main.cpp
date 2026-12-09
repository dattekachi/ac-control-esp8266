#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <ESPAsyncWiFiManager.h>
#include <ESP8266mDNS.h>
#include <LittleFS.h>
#include <time.h>
#include <Ticker.h>

#include "Globals.h"
#include "Config.h"
#include "Logger.h"
#include "IRManager.h"
#include "TimerManager.h"
#include "Peripherals.h"
#include "WebManager.h"
#include "DisplayManager.h"


DNSServer dns;
Ticker wifiTicker;

void setup() {
  Serial.begin(115200);
  delay(1000);
  LOG_PRINTLN(F("\n[SYSTEM] Starting AC Control System..."));

  // Initialize TFT display early to show boot screen
  displayManager.begin();

  // Memory optimization: Reserve capacity for global String variables
  currentState.mode.reserve(16);
  currentState.fan.reserve(16);
  currentState.swingv.reserve(16);
  currentState.protocol.reserve(16);
  acTimer.modeStr.reserve(16);
  acTimer.fanStr.reserve(16);
  acTimer.swingvStr.reserve(16);
  acTimer.protocolStr.reserve(16);

  // 1. Initialize Hardware (Pins, IR)
  setupHardware();
  setupIR();

  // 2. Wi-Fi Configuration
  WiFi.mode(WIFI_STA); 
  WiFi.setSleepMode(WIFI_NONE_SLEEP); // Disable sleep mode to prevent Web UI & WebSockets latency
  WiFi.setAutoReconnect(true);        // Ensure auto-reconnection when router restarts
  WiFi.hostname("SmartAC-" + String(ESP.getChipId(), HEX)); // Device hostname shown in Router
  
  if (WiFi.SSID() != "") {
    LOG_PRINT(F("[WIFI] Found existing WiFi config. Connecting to "));
    LOG_PRINTLN(WiFi.SSID());
    
    WiFi.begin();
    
    int timeout = 0;
    while (WiFi.status() != WL_CONNECTED && timeout < 30) {
      delay(500);
      digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));
      timeout++;
    }
    digitalWrite(LED_BUILTIN, HIGH);

    if (WiFi.status() == WL_CONNECTED) {
      for (int i = 0; i < 3; i++) {
        digitalWrite(LED_BUILTIN, LOW);
        delay(100);
        digitalWrite(LED_BUILTIN, HIGH);
        delay(100);
      }
      LOG_PRINT(F("[WIFI] Connected successfully! IP Address: "));
      LOG_PRINTLN(WiFi.localIP());
      
      if (MDNS.begin("ac-control")) {
        LOG_PRINTLN(F("[SYSTEM] mDNS responder started at http://ac-control.local"));
        MDNS.addService("http", "tcp", 80);
      } else {
        LOG_PRINTLN(F("[ERROR] Error setting up mDNS responder!"));
      }
    } else {
      digitalWrite(LED_BUILTIN, LOW);
      delay(1000);
      digitalWrite(LED_BUILTIN, HIGH);
      LOG_PRINTLN(F("[WIFI] Connection failed or timeout! Running offline/reconnecting..."));
    }
    
  } else {
    String apName = "SmartAC_Setup_" + String(ESP.getChipId(), HEX);
    LOG_PRINTLN(String(F("[WIFI] No config. Starting AP '")) + apName + F("' for configuration..."));
    
    wifiTicker.attach(0.2, tickLED);
    displayManager.showConfigPortalScreen(apName);

    AsyncWiFiManager wm(&server, &dns);
    wm.startConfigPortal(apName.c_str());
    
    wifiTicker.detach();
    
    LOG_PRINTLN(F("[WIFI] Network configured successfully. Rebooting..."));
    displayManager.showStatusScreen("WiFi Saved", "Rebooting...");
    delay(2000);
    ESP.restart();
  }

  // 3. Initialize NTP
  configTime(7 * 3600, 0, "pool.ntp.org", "time.nist.gov");
  LOG_PRINTLN(F("[SYSTEM] NTP Time Synchronization started (UTC+7)"));

  // 4. Initialize LittleFS & Restore Timer
  if (LittleFS.begin()) {
    LOG_PRINTLN(F("[SYSTEM] LittleFS mounted successfully."));
    appendLog(String(F("[SYSTEM] Booted. Reset Reason: ")) + ESP.getResetReason());
    loadTimer();
  } else {
    LOG_PRINTLN(F("[ERROR] Failed to mount LittleFS!"));
  }

  // 5. Initialize Web Server & WebSockets
  setupWeb();

  // Draw the main UI after booting is complete
  displayManager.drawStaticUI();
}

void loop() {
  MDNS.update();

  static unsigned long lastRamPrint = 0;
  if (millis() - lastRamPrint > 2 * 60 * 1000) {
    lastRamPrint = millis();
    uint32_t freeRam = ESP.getFreeHeap();
    LOG_PRINTF("[SYSTEM] Free RAM: %d bytes\n", freeRam);
    if (freeRam < 5000) {
      appendLog(String(F("[WARNING] Low RAM: ")) + freeRam + F(" bytes"));
    }
  }

  static bool wasConnected = true;
  bool isConnected = (WiFi.status() == WL_CONNECTED);
  if (isConnected && !wasConnected) {
    appendLog(String(F("[WIFI] Reconnected. IP: ")) + WiFi.localIP().toString());
    wasConnected = true;
  } else if (!isConnected && wasConnected) {
    appendLog(String(F("[WIFI] Disconnected! Dropped from network.")));
    wasConnected = false;
  }

  static unsigned long lastWsCleanup = 0;
  if (millis() - lastWsCleanup >= 1000) {
    lastWsCleanup = millis();
    cleanupWebSockets();
  }

  handleButtonFSM();
  handleSystemModeFSM();
  handleTimerFSM();
  handleIR();
  handleLED();
  processIRSend();

  displayManager.update();
}
