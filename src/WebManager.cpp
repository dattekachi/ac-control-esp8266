#include "WebManager.h"
#include "Globals.h"
#include "IRManager.h"
#include "TimerManager.h"
#include <ArduinoJson.h>
#include <AsyncJson.h>
#include <LittleFS.h>
#include <time.h>

// Build combined AC state and timer JSON payload
static String buildStateJson() {
  StaticJsonDocument<512> doc;
  doc["power"] = currentState.power;
  doc["temp"] = currentState.temp;
  doc["mode"] = currentState.mode;
  doc["fan"] = currentState.fan;
  doc["swingv"] = currentState.swingv;
  doc["protocol"] = currentState.protocol;

  time_t now = time(nullptr);
  struct tm* timeinfo = localtime(&now);
  bool ntpSynced = (timeinfo != nullptr && timeinfo->tm_year >= 120);
  doc["ntpSynced"] = ntpSynced;
  if (ntpSynced) {
    char timeBuf[6];
    snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d", timeinfo->tm_hour, timeinfo->tm_min);
    doc["deviceTime"] = timeBuf;
  }

  JsonObject timer = doc.createNestedObject("timer");
  timer["active"]   = acTimer.active;
  timer["hour"]     = acTimer.targetHour;
  timer["minute"]   = acTimer.targetMinute;
  timer["repeat"]   = acTimer.repeatDaily;
  timer["power"]    = acTimer.power;
  timer["temp"]     = acTimer.temp;
  timer["mode"]     = acTimer.modeStr;
  timer["fan"]      = acTimer.fanStr;
  timer["swingv"]   = acTimer.swingvStr;
  timer["protocol"] = acTimer.protocolStr;

  String response;
  response.reserve(360);
  serializeJson(doc, response);
  return response;
}

// Broadcast current state to all connected WebSockets
void broadcastState() {
  ws.textAll(buildStateJson());
}

// Handle WebSocket connection events
void onWsEvent(AsyncWebSocket * server, AsyncWebSocketClient * client, AwsEventType type, void * arg, uint8_t *data, size_t len){
  if(type == WS_EVT_CONNECT){
    LOG_PRINTLN("[WS] Client connected");
    client->text(buildStateJson());
  }
}

void handleControl(AsyncWebServerRequest *request, JsonVariant &json) {
  if (currentSysMode == SYS_LEARNING) {
    request->send(503, "application/json", "{\"status\":\"error\", \"message\":\"System is in Learning Mode\"}");
    return;
  }

  JsonObject doc = json.as<JsonObject>();

  String protocolStr = doc["protocol"] | "DAIKIN";
  bool power = doc["power"] | true;
  int temp = constrain((int)(doc["temp"] | 28), AC_TEMP_MIN, AC_TEMP_MAX);
  String modeStr = doc["mode"] | "cool";
  String fanStr = doc["fan"] | "high";
  String swingvStr = doc["swingv"] | "off";

  decode_type_t protocol = strToDecodeType(protocolStr.c_str());
  if (protocol == decode_type_t::UNKNOWN) {
    request->send(400, "application/json", "{\"status\":\"error\", \"message\":\"Unsupported Protocol\"}");
    return;
  }

  ac.next.protocol = protocol;
  ac.next.power = power;
  ac.next.celsius = true;
  ac.next.degrees = temp;
  ac.next.mode = getAcMode(modeStr);
  ac.next.fanspeed = getAcFan(fanStr);
  ac.next.swingv = getAcSwingV(swingvStr);
  ac.next.swingh = stdAc::swingh_t::kOff;

  // Update centralized state
  currentState.protocol = protocolStr;
  currentState.power = power;
  currentState.temp = temp;
  currentState.mode = modeStr;
  currentState.fan = fanStr;
  currentState.swingv = swingvStr;

  requestAcSend = true;
  LOG_PRINTF("[API] Queued IR send: Protocol=%s, Power=%s, Temp=%dC, Mode=%s, Fan=%s, SwingV=%s\n", 
                protocolStr.c_str(), power ? "ON" : "OFF", temp, modeStr.c_str(), fanStr.c_str(), swingvStr.c_str());

  request->send(200, "application/json", "{\"status\":\"success\", \"message\":\"Command received and executed\"}");
  
  // Broadcast new state to all clients
  broadcastState();
}

void handleTimerAPI(AsyncWebServerRequest *request, JsonVariant &json) {
  if (currentSysMode == SYS_LEARNING) {
    request->send(503, "application/json", "{\"status\":\"error\", \"message\":\"System is in Learning Mode\"}");
    return;
  }

  JsonObject doc = json.as<JsonObject>();

  if (doc["cancel"] == true) {
    acTimer.active = false;
    saveTimer();
    LOG_PRINTLN("[TIMER] Cancelled via API");
    request->send(200, "application/json", "{\"status\":\"success\", \"message\":\"Timer cancelled\"}");
    broadcastState();
    return;
  }

  int targetHour = doc["hour"] | -1;
  int targetMinute = doc["minute"] | -1;
  bool repeat = doc["repeat"] | false;

  if (targetHour < 0 || targetHour > 23 || targetMinute < 0 || targetMinute > 59) {
    request->send(400, "application/json", "{\"status\":\"error\", \"message\":\"Invalid time format\"}");
    return;
  }

  String protocolStr = doc["protocol"] | "DAIKIN";
  decode_type_t protocol = strToDecodeType(protocolStr.c_str());
  if (protocol == decode_type_t::UNKNOWN) {
    request->send(400, "application/json", "{\"status\":\"error\", \"message\":\"Unsupported Protocol\"}");
    return;
  }

  acTimer.targetHour = targetHour;
  acTimer.targetMinute = targetMinute;
  acTimer.repeatDaily = repeat;
  isTimerTriggeredThisMinute = false; 
  
  acTimer.protocol = protocol;
  acTimer.protocolStr = protocolStr;
  acTimer.power = doc["power"] | true;
  acTimer.temp = constrain((int)(doc["temp"] | 28), AC_TEMP_MIN, AC_TEMP_MAX);
  
  String modeStr = doc["mode"] | "cool";
  acTimer.mode = getAcMode(modeStr);
  acTimer.modeStr = modeStr;
  
  String fanStr = doc["fan"] | "high";
  acTimer.fan = getAcFan(fanStr);
  acTimer.fanStr = fanStr;
  
  String swingvStr = doc["swingv"] | "off";
  acTimer.swingv = getAcSwingV(swingvStr);
  acTimer.swingvStr = swingvStr;
  
  acTimer.active = true;
  saveTimer();
  
  LOG_PRINTF("[TIMER] Set for %02d:%02d (Repeat: %s)\n", targetHour, targetMinute, repeat ? "Yes" : "No");
  request->send(200, "application/json", "{\"status\":\"success\", \"message\":\"Timer started\"}");
  broadcastState();
}

void handleStatusAPI(AsyncWebServerRequest *request) {
  request->send(200, "application/json", buildStateJson());
}

void handleTimerStatusAPI(AsyncWebServerRequest *request) {
  StaticJsonDocument<256> doc;
  doc["active"]   = acTimer.active;
  doc["hour"]     = acTimer.targetHour;
  doc["minute"]   = acTimer.targetMinute;
  doc["repeat"]   = acTimer.repeatDaily;
  doc["power"]    = acTimer.power;
  doc["temp"]     = acTimer.temp;
  doc["mode"]     = acTimer.modeStr;
  doc["fan"]      = acTimer.fanStr;
  doc["swingv"]   = acTimer.swingvStr;
  doc["protocol"] = acTimer.protocolStr;
  String response;
  serializeJson(doc, response);
  request->send(200, "application/json", response);
}

void handleLogsView(AsyncWebServerRequest *request) {
  const char* html = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>System Logs</title>
  <style>
    body { background-color: #0f172a; color: #f8fafc; font-family: monospace; padding: 20px; }
    h2 { color: #3b82f6; }
    button { background: #3b82f6; color: white; border: none; padding: 10px 15px; border-radius: 5px; cursor: pointer; font-family: inherit; font-weight: bold;}
    button:hover { background: #2563eb; }
    pre { background: #1e293b; padding: 15px; border-radius: 8px; overflow-x: auto; white-space: pre-wrap; word-wrap: break-word; line-height: 1.4; }
  </style>
</head>
<body>
  <h2>System Logs</h2>
  <button onclick="loadLogs()">Refresh Logs</button>
  <pre id="out">Loading...</pre>
  <script>
    async function loadLogs() {
      const out = document.getElementById('out');
      out.textContent = 'Loading...';
      let text = '=== PREVIOUS LOGS (crash.log.old) ===\n';
      try {
        let r1 = await fetch('/crash.log.old');
        text += (r1.ok ? await r1.text() : 'No previous logs.\n');
      } catch(e) { text += 'Error fetching.\n'; }
      
      text += '\n=== CURRENT LOGS (crash.log) ===\n';
      try {
        let r2 = await fetch('/crash.log');
        text += (r2.ok ? await r2.text() : 'No current logs.\n');
      } catch(e) { text += 'Error fetching.\n'; }
      
      out.textContent = text;
      // Scroll to bottom
      window.scrollTo(0, document.body.scrollHeight);
    }
    loadLogs();
  </script>
</body>
</html>
)rawliteral";
  request->send(200, "text/html", html);
}

void setupWeb() {
  ws.onEvent(onWsEvent);
  server.addHandler(&ws);

  AsyncCallbackJsonWebHandler* controlHandler = new AsyncCallbackJsonWebHandler("/api/control", handleControl);
  server.addHandler(controlHandler);
  
  AsyncCallbackJsonWebHandler* timerHandler = new AsyncCallbackJsonWebHandler("/api/timer", handleTimerAPI);

  server.on("/api/status", HTTP_GET, handleStatusAPI);
  server.on("/api/timer", HTTP_GET, handleTimerStatusAPI);  // Must be registered BEFORE the POST handler
  server.on("/logs", HTTP_GET, handleLogsView);
  
  server.addHandler(timerHandler);
  
  // Use no-cache so ESPAsyncWebServer validates the .gz CRC32 ETag (304 Not Modified)
  // while ensuring UI updates and log files are never stale-cached
  server.serveStatic("/", LittleFS, "/").setDefaultFile("index.html").setCacheControl("no-cache");

  server.begin();
  LOG_PRINTLN("[SYSTEM] Web Server ready!");
}

void cleanupWebSockets() {
  ws.cleanupClients();
}
