#pragma once

#include <Arduino.h>

void setupHardware();
void handleQuickToggle();
void handleButtonFSM();
void handleSystemModeFSM();
void handleLED();
void tickLED();
