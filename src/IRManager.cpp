#include "IRManager.h"
#include "Globals.h"
#include <IRutils.h>

stdAc::opmode_t getAcMode(const String& modeStr) {
  if (modeStr == "cool") return stdAc::opmode_t::kCool;
  if (modeStr == "heat") return stdAc::opmode_t::kHeat;
  if (modeStr == "dry") return stdAc::opmode_t::kDry;
  if (modeStr == "fan") return stdAc::opmode_t::kFan;
  return stdAc::opmode_t::kAuto;
}

stdAc::fanspeed_t getAcFan(const String& fanStr) {
  if (fanStr == "low") return stdAc::fanspeed_t::kLow;
  if (fanStr == "medium") return stdAc::fanspeed_t::kMedium;
  if (fanStr == "high") return stdAc::fanspeed_t::kHigh;
  return stdAc::fanspeed_t::kAuto;
}

stdAc::swingv_t getAcSwingV(const String& swingStr) {
  if (swingStr == "off") return stdAc::swingv_t::kOff;
  return stdAc::swingv_t::kAuto; // Default
}

void setupIR() {
  irrecv.enableIRIn();
  LOG_PRINTLN("[SYSTEM] IR Receiver initialized.");
}

void handleIR() {
  if (irrecv.decode(&results)) {
    if (currentSysMode == SYS_LEARNING) {
      LOG_PRINTF("[LEARNING] Protocol: %s, Hex: 0x%s, Bits: %d\n", typeToString(results.decode_type).c_str(), uint64ToString(results.value, 16).c_str(), results.bits);
      
      currentSysMode = SYS_NORMAL;
      LOG_PRINTLN("[LEARNING] Learning complete. Returning to normal mode.\n");
    } 
    else if (currentSysMode == SYS_NORMAL) {
      if (hasACState(results.decode_type)) {
        currentLedState = LED_FLASH;
        ledFlashTimer = millis();
        
        LOG_PRINTLN("\n[SYNC] IR signal intercepted from original remote.");
        LOG_PRINTLN("[SYNC] State: " + resultToHumanReadableBasic(&results));
      }
    }
    irrecv.resume();
  }
}

void processIRSend() {
  if (requestAcSend) {
    requestAcSend = false;
    ac.sendAc();
    currentLedState = LED_FLASH;
    ledFlashTimer = millis();
  }
}
