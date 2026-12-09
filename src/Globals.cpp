#include "Globals.h"

// Define global variables
SystemMode currentSysMode = SYS_NORMAL;
unsigned long learningStartTime = 0;

LedState currentLedState = LED_IDLE;
unsigned long ledFlashTimer = 0;

TimerConfig acTimer;
bool isTimerTriggeredThisMinute = false;

ACState currentState;

volatile bool requestAcSend = false;

// Initialize AsyncWebServer on port 80
AsyncWebServer server(80);
AsyncWebSocket ws("/ws");

// Initialize IR libraries
IRac ac(kIrLed);
IRrecv irrecv(kIrRecvPin, 1024, 50, true);
decode_results results;
