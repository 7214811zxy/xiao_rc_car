#include <WiFi.h>
#include "Secrets.h"
#include <WebServer.h>
#include <esp_random.h>
#include "Hardware.h"
#include "Video.h"
#include "WebPage.h"

WebServer server(80);

// XIAO's user LED is active low. Blink only while frames are being sent.
void updateVideoLed() {
  static uint32_t previous = 0, lastFrame = 0, lastToggle = 0;
  static bool streaming = false, lit = true;
  const uint32_t now = millis(), count = frames.load();
  if (count != previous) {
    previous = count;
    lastFrame = now;
    if (!streaming) lastToggle = now;
    streaming = true;
  }
  if (!streaming) return;
  if (now - lastFrame >= 600) {
    streaming = false;
    lit = true;
  } else if (now - lastToggle >= 250) {
    lastToggle = now;
    lit = !lit;
  } else return;
  digitalWrite(LED_BUILTIN, lit ? LOW : HIGH);
}

void statusReply(int code = 200, uint32_t issued = 0) {
  xSemaphoreTake(guard, portMAX_DELAY);
  Drive snapshot = drive;
  bool ready = controlReady;
  xSemaphoreGive(guard);
  char body[320];
  snprintf(body, sizeof body,
    "{\"ready\":%d,\"armed\":%d,\"id\":%lu,\"fault\":%d,\"reason\":\"%s\","
    "\"duty\":%d,\"us\":%d,\"camera\":%d,\"frames\":%lu}",
    ready, !!snapshot.session, (unsigned long)issued, snapshot.fault, snapshot.reason,
    snapshot.duty, snapshot.pulseUs(), cameraReady.load(), (unsigned long)frames.load());
  server.sendHeader("Cache-Control", "no-store");
  server.send(code, "application/json", body);
}

void control() {
  String op = server.arg("op");
  String idStr = server.arg("id"), power = server.arg("d"), angle = server.arg("s");
  uint32_t id = strtoul(idStr.c_str(), nullptr, 10);
  int d = power.toInt(), s = angle.toInt();
  bool valid = id && String(id) == idStr && String(d) == power && String(s) == angle;
  uint32_t issued = 0;
  bool ok = false;
  xSemaphoreTake(guard, portMAX_DELAY);
  uint32_t now = millis();
  drive.tick(now, !digitalRead(FAULT_PIN));
  if (op == "stop") {
    drive.lock(now, "stop");
    ok = true;
  } else if (controlReady && op == "arm") {
    // Only the client that explicitly armed receives this session number.
    issued = esp_random() | 1U;
    ok = drive.arm(now, issued);
  } else if (controlReady && op == "drive" && valid) {
    ok = drive.command(now, id, d, s);
  } else if (id && id == drive.session) {
    drive.lock(now, "invalid");
  }
  xSemaphoreGive(guard);
  statusReply(ok ? 200 : 409, ok ? issued : 0);
}

void setup() {
  pinMode(EN_PIN, OUTPUT);
  digitalWrite(EN_PIN, LOW);
  pinMode(D1, OUTPUT); digitalWrite(D1, LOW);
  pinMode(D3, OUTPUT); digitalWrite(D3, LOW);
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LOW);
#if ARDUINO_USB_CDC_ON_BOOT
  Serial.begin(115200);
#endif
  pinMode(FAULT_PIN, INPUT_PULLUP);
  guard = xSemaphoreCreateMutex();
  if (!guard) return;
  WiFi.mode(WIFI_AP);
  WiFi.setSleep(false);
  if (!WiFi.softAP("Astra-Car", AP_PASSWORD, 6, false, 1)) return;
  startCamera();
  initDrive();
  server.on("/", HTTP_GET, [] {
    server.sendHeader("Cache-Control", "no-store");
    server.send_P(200, "text/html; charset=utf-8", WEB_PAGE_HTML);
  });
  server.on("/status", HTTP_GET, [] { statusReply(); });
  server.on("/control", HTTP_POST, control);
  server.begin();
}

void loop() {
  updateVideoLed();
#if ARDUINO_USB_CDC_ON_BOOT
  // Read-only diagnostics over native USB. Do not use UART0 on D6/D7.
  if (Serial.available() && Serial.read() == '?' && guard) {
    xSemaphoreTake(guard, portMAX_DELAY);
    bool ready = controlReady, armed = drive.session != 0, fault = drive.fault;
    xSemaphoreGive(guard);
    Serial.printf("ASTRA ip=%s camera=%d ready=%d armed=%d fault=%d frames=%lu uptime=%lu\n",
                  WiFi.softAPIP().toString().c_str(), cameraReady.load(), ready, armed,
                  fault, (unsigned long)frames.load(), millis());
  }
#endif
  server.handleClient();
  delay(1);
}
