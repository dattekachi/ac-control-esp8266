#include "TimerManager.h"
#include "Globals.h"
#include "IRManager.h"
#include "WebManager.h"
#include <LittleFS.h>
#include <ArduinoJson.h>
#include <time.h>

// Save timer config to LittleFS
void saveTimer() {
  StaticJsonDocument<256> doc;
  doc["active"]   = acTimer.active;
  doc["hour"]     = acTimer.targetHour;
  doc["minute"]   = acTimer.targetMinute;
  doc["repeat"]   = acTimer.repeatDaily;
  doc["power"]    = acTimer.power;
  doc["temp"]     = acTimer.temp;
  doc["protocol"] = acTimer.protocolStr;
  doc["mode"]     = acTimer.modeStr;
  doc["fan"]      = acTimer.fanStr;
  doc["swingv"]   = acTimer.swingvStr;
  File f = LittleFS.open("/timer.json", "w");
  if (f) { serializeJson(doc, f); f.close(); }
}

// Restore timer config from LittleFS on boot
void loadTimer() {
  if (!LittleFS.exists("/timer.json")) return;
  File f = LittleFS.open("/timer.json", "r");
  if (!f) return;
  StaticJsonDocument<256> doc;
  DeserializationError err = deserializeJson(doc, f);
  f.close();
  if (err) return;
  acTimer.active       = doc["active"]   | false;
  acTimer.targetHour   = doc["hour"]     | -1;
  acTimer.targetMinute = doc["minute"]   | -1;
  acTimer.repeatDaily  = doc["repeat"]   | false;
  acTimer.power        = doc["power"]    | true;
  acTimer.temp         = doc["temp"]     | 28;
  acTimer.protocolStr  = doc["protocol"] | "DAIKIN";
  acTimer.protocol     = strToDecodeType(acTimer.protocolStr.c_str());
  acTimer.modeStr      = doc["mode"]     | "cool";
  acTimer.mode         = getAcMode(acTimer.modeStr);
  acTimer.fanStr       = doc["fan"]      | "high";
  acTimer.fan          = getAcFan(acTimer.fanStr);
  acTimer.swingvStr    = doc["swingv"]   | "off";
  acTimer.swingv       = getAcSwingV(acTimer.swingvStr);
  LOG_PRINTF("[TIMER] Restored from flash: %02d:%02d (Active: %s)\n",
                acTimer.targetHour, acTimer.targetMinute, acTimer.active ? "Yes" : "No");
}

void handleTimerFSM() {
  if (!acTimer.active) return;

  time_t now = time(nullptr);
  struct tm* timeinfo = localtime(&now);

  // Do nothing if NTP time is not yet synced (year < 2020)
  if (timeinfo->tm_year < 120) return;

  if (timeinfo->tm_hour == acTimer.targetHour && timeinfo->tm_min == acTimer.targetMinute) {
    if (!isTimerTriggeredThisMinute) {
      LOG_PRINTF("[TIMER] %02d:%02d -> Triggering scheduled AC command.\n", acTimer.targetHour, acTimer.targetMinute);
      
      ac.next.protocol = acTimer.protocol;
      ac.next.power = acTimer.power;
      ac.next.celsius = true;
      ac.next.degrees = acTimer.temp;
      ac.next.mode = acTimer.mode;
      ac.next.fanspeed = acTimer.fan;
      ac.next.swingv = acTimer.swingv;
      ac.next.swingh = stdAc::swingh_t::kOff;
      
      requestAcSend = true;
      
      // Sync current state and report to Web UI
      currentState.protocol = acTimer.protocolStr;
      currentState.power = acTimer.power;
      currentState.temp = acTimer.temp;
      currentState.mode = acTimer.modeStr;
      currentState.fan = acTimer.fanStr;
      currentState.swingv = acTimer.swingvStr;

      isTimerTriggeredThisMinute = true;

      if (!acTimer.repeatDaily) {
        acTimer.active = false; // Disable if not set to repeat daily
        saveTimer();
        LOG_PRINTLN("[TIMER] One-time timer completed and deactivated.");
      }
      broadcastState();
    }
  } else {
    // Reset flag after the minute passes
    isTimerTriggeredThisMinute = false;
  }
}
