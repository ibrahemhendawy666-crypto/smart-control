// Smart Control — تحكم في أجهزة البيت من الموبايل عن طريق ESP32 + ريلاي
// بيستخدم مكتبات الـ ESP32 الأساسية بس، مفيش أي مكتبات زيادة تتنزل.

#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include "config.h"
#include "web_page.h"

const int RELAY_COUNT = sizeof(RELAY_PINS) / sizeof(RELAY_PINS[0]);
const int MAX_NAME_LEN = 30;

WebServer server(80);
Preferences prefs;

bool relayState[RELAY_COUNT];
String relayName[RELAY_COUNT];

// ---------------- Relays ----------------
void applyRelay(int i) {
  bool level = relayState[i];
  if (RELAY_ACTIVE_LOW) level = !level;
  digitalWrite(RELAY_PINS[i], level ? HIGH : LOW);
}

void setRelay(int i, bool on) {
  relayState[i] = on;
  applyRelay(i);
  prefs.putBool(("s" + String(i)).c_str(), on);  // يفتكر الحالة لو الكهربا قطعت
}

// ---------------- JSON helpers ----------------
String jsonEscape(const String &s) {
  String out;
  out.reserve(s.length() + 8);
  for (size_t k = 0; k < s.length(); k++) {
    char c = s[k];
    if (c == '"' || c == '\\') { out += '\\'; out += c; }
    else if ((uint8_t)c < 0x20) { out += ' '; }
    else out += c;
  }
  return out;
}

String devicesJson() {
  String json = "[";
  for (int i = 0; i < RELAY_COUNT; i++) {
    if (i) json += ",";
    json += "{\"id\":" + String(i) +
            ",\"name\":\"" + jsonEscape(relayName[i]) + "\"" +
            ",\"on\":" + (relayState[i] ? "true" : "false") + "}";
  }
  return json + "]";
}

void sendDevices() {
  server.send(200, "application/json; charset=utf-8", devicesJson());
}

// يرجّع رقم الجهاز من ?id= أو -1 لو غلط
int argId() {
  if (!server.hasArg("id")) return -1;
  String v = server.arg("id");
  if (v.length() == 0) return -1;
  for (size_t k = 0; k < v.length(); k++) if (!isDigit(v[k])) return -1;
  int id = v.toInt();
  return (id >= 0 && id < RELAY_COUNT) ? id : -1;
}

void badRequest(const char *msg) {
  server.send(400, "application/json; charset=utf-8",
              String("{\"error\":\"") + msg + "\"}");
}

// ---------------- HTTP handlers ----------------
void handleRoot() {
  server.send_P(200, "text/html; charset=utf-8", INDEX_HTML);
}

void handleManifest() {
  server.send_P(200, "application/manifest+json", MANIFEST_JSON);
}

// POST /api/toggle  id=0           -> يقلب الحالة
// POST /api/set     id=0&on=1      -> يشغّل أو يطفي
void handleToggle() {
  int id = argId();
  if (id < 0) return badRequest("bad id");
  setRelay(id, !relayState[id]);
  sendDevices();
}

void handleSet() {
  int id = argId();
  if (id < 0) return badRequest("bad id");
  if (!server.hasArg("on")) return badRequest("missing on");
  setRelay(id, server.arg("on") == "1");
  sendDevices();
}

void handleAllOff() {
  for (int i = 0; i < RELAY_COUNT; i++) setRelay(i, false);
  sendDevices();
}

// POST /api/rename  id=0&name=...
void handleRename() {
  int id = argId();
  if (id < 0) return badRequest("bad id");
  String name = server.arg("name");
  name.trim();
  if (name.length() == 0) return badRequest("empty name");
  // UTF-8 العربي بياخد 2 بايت للحرف، فالحد بالبايت 4 أضعاف
  if (name.length() > MAX_NAME_LEN * 4) name = name.substring(0, MAX_NAME_LEN * 4);
  relayName[id] = name;
  prefs.putString(("n" + String(id)).c_str(), name);
  sendDevices();
}

// ---------------- WiFi ----------------
void startWifi() {
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(HOSTNAME);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Connecting to WiFi");
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 20000) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("Connected! Open: http://");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("WiFi failed -> starting own network");
    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_SSID, AP_PASSWORD);
    Serial.print("Join \"" AP_SSID "\" then open: http://");
    Serial.println(WiFi.softAPIP());
  }

  if (MDNS.begin(HOSTNAME)) {
    MDNS.addService("http", "tcp", 80);
    Serial.println("Also available at: http://" HOSTNAME ".local");
  }
}

// ---------------- Setup / Loop ----------------
void setup() {
  Serial.begin(115200);
  prefs.begin("smart", false);

  for (int i = 0; i < RELAY_COUNT; i++) {
    pinMode(RELAY_PINS[i], OUTPUT);
    relayState[i] = prefs.getBool(("s" + String(i)).c_str(), false);
    relayName[i]  = prefs.getString(("n" + String(i)).c_str(), "جهاز " + String(i + 1));
    applyRelay(i);
  }

  startWifi();

  server.on("/", HTTP_GET, handleRoot);
  server.on("/manifest.json", HTTP_GET, handleManifest);
  server.on("/api/devices", HTTP_GET, sendDevices);
  server.on("/api/toggle", HTTP_POST, handleToggle);
  server.on("/api/set", HTTP_POST, handleSet);
  server.on("/api/all-off", HTTP_POST, handleAllOff);
  server.on("/api/rename", HTTP_POST, handleRename);
  server.onNotFound([]() { server.send(404, "text/plain", "Not found"); });
  server.begin();
}

void loop() {
  server.handleClient();

  // لو الواي فاي فصل، يحاول يرجع كل 30 ثانية
  static unsigned long lastCheck = 0;
  if (WiFi.getMode() == WIFI_STA && WiFi.status() != WL_CONNECTED &&
      millis() - lastCheck > 30000) {
    lastCheck = millis();
    WiFi.reconnect();
  }
}
