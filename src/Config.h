#pragma once

#include <Arduino.h>
#include <IRremoteESP8266.h>
#include <IRac.h>

// GPIO Configuration
const uint16_t kIrLed = D2;      // IR Transmitter (Moved to D2 for TFT SCL)
const uint16_t kIrRecvPin = D6;  // IR Receiver (GPIO12)
const uint16_t kButtonPin = D3;  // Button (GPIO0)

// Logging Macros
#ifdef NDEBUG
  #define LOG_PRINT(x)
  #define LOG_PRINTLN(x)
  #define LOG_PRINTF(...)
#else
  #define LOG_PRINT(x)       Serial.print(x)
  #define LOG_PRINTLN(x)     Serial.println(x)
  #define LOG_PRINTF(...)    Serial.printf(__VA_ARGS__)
#endif

// AC Temperature Bounds (Celsius)
const int AC_TEMP_MIN = 16;
const int AC_TEMP_MAX = 30;

// TFT Backlight PWM Configuration (0-255, active-HIGH)
const uint8_t TFT_BL_BRIGHT = 255;                // Active brightness
const uint8_t TFT_BL_DIM = 40;                    // Daytime idle dimmed brightness
const uint8_t TFT_BL_NIGHT = 10;                  // Nighttime idle brightness
const unsigned long TFT_DIM_TIMEOUT_MS = 30000;   // Dim after 30s of inactivity
const int TFT_NIGHT_START_HOUR = 22;              // Night mode start (22:00)
const int TFT_NIGHT_END_HOUR = 6;                 // Night mode end (06:00)

// 2. System State Machine
enum SystemMode {
  SYS_NORMAL,         // Normal AC control mode
  SYS_LEARNING        // IR Sniffer/Learning mode
};
const unsigned long LEARNING_TIMEOUT = 10000; // 10 seconds

// 3. LED State Machine
enum LedState {
  LED_IDLE,
  LED_FLASH
};

// 4. Timer State Machine
struct TimerConfig {
  bool active = false;
  int targetHour = -1;
  int targetMinute = -1;
  bool repeatDaily = false;
  decode_type_t protocol;
  bool power;
  int temp;
  stdAc::opmode_t mode;
  stdAc::fanspeed_t fan;
  stdAc::swingv_t swingv;
  String modeStr;
  String fanStr;
  String swingvStr;
  String protocolStr;
};

// 5. AC Current State (Centralized State)
struct ACState {
  bool power = false;
  int temp = 27;
  String mode = "cool";
  String fan = "high";
  String swingv = "off";
  String protocol = "DAIKIN";
};
