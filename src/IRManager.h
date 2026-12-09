#pragma once

#include <Arduino.h>
#include <IRremoteESP8266.h>
#include <IRac.h>

stdAc::opmode_t getAcMode(const String& modeStr);
stdAc::fanspeed_t getAcFan(const String& fanStr);
stdAc::swingv_t getAcSwingV(const String& swingStr);

void setupIR();
void handleIR();
void processIRSend();
