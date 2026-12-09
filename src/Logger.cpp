#include "Logger.h"
#include <LittleFS.h>
#include <time.h>
#include "Config.h"

// Function to safely write logs to LittleFS
void appendLog(const String& msg) {
  File f = LittleFS.open("/crash.log", "r");
  if (f) {
    if (f.size() > 100000) { // Limit to 100KB
      f.close();
      if (LittleFS.exists("/crash.log.old")) {
        LittleFS.remove("/crash.log.old");
      }
      LittleFS.rename("/crash.log", "/crash.log.old");
    } else {
      f.close();
    }
  }
  
  f = LittleFS.open("/crash.log", "a");
  if (f) {
    time_t now = time(nullptr);
    struct tm* timeinfo = localtime(&now);
    char timeStr[25];
    if (timeinfo->tm_year >= 120) {
       strftime(timeStr, sizeof(timeStr), "[%Y-%m-%d %H:%M:%S]", timeinfo);
    } else {
       sprintf(timeStr, "[Uptime: %lu ms]", millis());
    }
    f.printf("%s %s\n", timeStr, msg.c_str());
    f.close();
  }
  LOG_PRINTLN(msg); // Mirror to serial
}
