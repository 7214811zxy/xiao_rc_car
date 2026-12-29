#include <WiFi.h>
#include "Secrets.h"
#include <WebServer.h>
#include "WebPage.h"

const int LED_PIN = LED_BUILTIN;
const unsigned long BLINK_INTERVAL_MS = 500;
const unsigned long SERIAL_STATUS_INTERVAL_MS = 5000;

WebServer server(80);

enum LedMode {
  LED_MODE_OFF,
  LED_MODE_ON,
  LED_MODE_BLINK
};

LedMode ledMode = LED_MODE_OFF;
bool ledIsOn = false;
unsigned long lastBlinkMs = 0;
unsigned long lastSerialStatusMs = 0;
unsigned long requestCount = 0;

void setLed(bool on) {
  ledIsOn = on;
  digitalWrite(LED_PIN, on ? LOW : HIGH);
}

const char* ledModeName() {
  switch (ledMode) {
    case LED_MODE_ON:
      return "ON";
    case LED_MODE_BLINK:
      return "BLINK";
    case LED_MODE_OFF:
    default:
      return "OFF";
  }
}

String ipAddressText() {
  if (WiFi.status() != WL_CONNECTED) {
    return "not connected";
  }

  return WiFi.localIP().toString();
}

String uptimeText() {
  unsigned long totalSeconds = millis() / 1000;
  unsigned long hours = totalSeconds / 3600;
  unsigned long minutes = (totalSeconds % 3600) / 60;
  unsigned long seconds = totalSeconds % 60;

  char buffer[24];
  snprintf(buffer, sizeof(buffer), "%02lu:%02lu:%02lu", hours, minutes, seconds);
  return String(buffer);
}

String buildStatusJson() {
  String json = "{";
  json += "\"ip\":\"" + ipAddressText() + "\",";
  json += "\"rssi\":" + String(WiFi.RSSI()) + ",";
  json += "\"uptime\":\"" + uptimeText() + "\",";
  json += "\"freeHeap\":" + String(ESP.getFreeHeap()) + ",";
  json += "\"ledMode\":\"" + String(ledModeName()) + "\",";
  json += "\"ledState\":\"" + String(ledIsOn ? "ON" : "OFF") + "\",";
  json += "\"requestCount\":" + String(requestCount);
  json += "}";

  return json;
}

void printStatusToSerial() {
  Serial.println("----- XIAO WiFi LED Status -----");
  Serial.print("IP: ");
  Serial.println(ipAddressText());
  Serial.print("RSSI: ");
  Serial.print(WiFi.RSSI());
  Serial.println(" dBm");
  Serial.print("Uptime: ");
  Serial.println(uptimeText());
  Serial.print("Free heap: ");
  Serial.print(ESP.getFreeHeap());
  Serial.println(" bytes");
  Serial.print("LED mode: ");
  Serial.println(ledModeName());
  Serial.print("LED state: ");
  Serial.println(ledIsOn ? "ON" : "OFF");
  Serial.print("HTTP requests: ");
  Serial.println(requestCount);
  Serial.println("--------------------------------");
}

void handleRoot() {
  requestCount++;
  server.send(200, "text/html", WEB_PAGE_HTML);
}

void handleStatusJson() {
  requestCount++;
  server.send(200, "application/json", buildStatusJson());
}

void handleLedOn() {
  requestCount++;
  ledMode = LED_MODE_ON;
  setLed(true);
  server.send(200, "application/json", buildStatusJson());
}

void handleLedOff() {
  requestCount++;
  ledMode = LED_MODE_OFF;
  setLed(false);
  server.send(200, "application/json", buildStatusJson());
}

void handleLedBlink() {
  requestCount++;
  ledMode = LED_MODE_BLINK;
  lastBlinkMs = millis();
  setLed(true);
  server.send(200, "application/json", buildStatusJson());
}

void handleNotFound() {
  requestCount++;
  server.send(404, "text/plain", "Not found");
}

void connectToWifi() {
  Serial.print("Connecting to WiFi: ");
  Serial.println(WIFI_SSID);

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println();
  Serial.println("WiFi connected.");
  Serial.print("Open this URL: http://");
  Serial.println(WiFi.localIP());
}

void setupServerRoutes() {
  server.on("/", handleRoot);
  server.on("/api/status", handleStatusJson);
  server.on("/on", handleLedOn);
  server.on("/off", handleLedOff);
  server.on("/blink", handleLedBlink);
  server.onNotFound(handleNotFound);
}

void updateBlinkMode() {
  if (ledMode != LED_MODE_BLINK) {
    return;
  }

  unsigned long now = millis();
  if (now - lastBlinkMs >= BLINK_INTERVAL_MS) {
    lastBlinkMs = now;
    setLed(!ledIsOn);
  }
}

void updateSerialStatus() {
  unsigned long now = millis();
  if (now - lastSerialStatusMs >= SERIAL_STATUS_INTERVAL_MS) {
    lastSerialStatusMs = now;
    printStatusToSerial();
  }
}

void setup() {
  pinMode(LED_PIN, OUTPUT);
  setLed(false);

  Serial.begin(115200);
  delay(1500);

  Serial.println("XIAO ESP32S3 WiFi LED Web Controller");
  connectToWifi();
  setupServerRoutes();
  server.begin();
  Serial.println("HTTP server started.");
  printStatusToSerial();
}

void loop() {
  server.handleClient();
  updateBlinkMode();
  updateSerialStatus();
}
