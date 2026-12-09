#pragma once

#include <Arduino.h>
#include <ESPAsyncWebServer.h>
#include <IRac.h>
#include <IRrecv.h>
#include "Config.h"

// Extern declarations for global variables
extern SystemMode currentSysMode;
extern unsigned long learningStartTime;

extern LedState currentLedState;
extern unsigned long ledFlashTimer;

extern TimerConfig acTimer;
extern bool isTimerTriggeredThisMinute;

extern ACState currentState;

extern volatile bool requestAcSend;

extern AsyncWebServer server;
extern AsyncWebSocket ws;

extern IRac ac;
extern IRrecv irrecv;
extern decode_results results;
