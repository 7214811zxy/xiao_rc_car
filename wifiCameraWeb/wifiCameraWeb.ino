#include <WiFi.h>
#include "Secrets.h"
#include <WebServer.h>
#include <esp_camera.h>
#include <esp_http_server.h>
#include <atomic>
#include "CameraPins.h"
#include "WebPage.h"

const int LED_PIN = LED_BUILTIN;
WebServer server(80);
std::atomic<bool> streamEnabled{false}, connected{false};
std::atomic<unsigned long> frames{0}, captureFailures{0}, writeFailures{0};
std::atomic<unsigned long> lastSize{0}, captureMs{0}, writeMs{0}, maxWriteMs{0};
bool cameraReady = false;
int ledMode = 0;
bool ledOn = false;
unsigned long lastBlink = 0, lastReport = 0, reportFrames = 0;
float measuredFps = 0;

void setLed(bool on) { ledOn = on; digitalWrite(LED_PIN, on ? LOW : HIGH); }
bool initCamera() {
  camera_config_t config = {};
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  config.pin_d0 = Y2_GPIO_NUM;
  config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM;
  config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM;
  config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM;
  config.pin_d7 = Y9_GPIO_NUM;
  config.pin_xclk = XCLK_GPIO_NUM;
  config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM;
  config.pin_href = HREF_GPIO_NUM;
  config.pin_sscb_sda = SIOD_GPIO_NUM;
  config.pin_sscb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;
  config.grab_mode = CAMERA_GRAB_LATEST;

  if (!psramFound()) {
    Serial.println("Streaming requires PSRAM; enable OPI PSRAM.");
    return false;
  }
  config.frame_size = FRAMESIZE_VGA;
  config.jpeg_quality = 30;
  config.fb_count = 2;
  config.fb_location = CAMERA_FB_IN_PSRAM;

  esp_err_t error = esp_camera_init(&config);
  if (error != ESP_OK) {
    Serial.print("Camera init failed: 0x");
    Serial.println(error, HEX);
    return false;
  }

  sensor_t* sensor = esp_camera_sensor_get();
  if (sensor != nullptr) {
    // Rotate the previous output (vflip=1) by 180 degrees in hardware.
    sensor->set_vflip(sensor, 0);
    sensor->set_hmirror(sensor, !sensor->status.hmirror);
    sensor->set_brightness(sensor, 1);
    sensor->set_saturation(sensor, -2);
  }

  Serial.println("Camera initialized.");
  return true;
}


String statusJson() {
  String s = "{\"ip\":\"" + WiFi.softAPIP().toString() + "\",\"streamPort\":81";
  s += ",\"cameraReady\":" + String(cameraReady ? "true" : "false");
  s += ",\"streamEnabled\":" + String(streamEnabled.load() ? "true" : "false");
  s += ",\"streamClientConnected\":" + String(connected.load() ? "true" : "false");
  s += ",\"fps\":" + String(measuredFps, 1);
  s += ",\"frameCount\":" + String(frames.load());
  s += ",\"lastFrameSize\":" + String(lastSize.load());
  s += ",\"lastCaptureMs\":" + String(captureMs.load());
  s += ",\"lastWriteMs\":" + String(writeMs.load());
  s += ",\"maxWriteMs\":" + String(maxWriteMs.load());
  s += ",\"captureFailures\":" + String(captureFailures.load());
  s += ",\"writeFailures\":" + String(writeFailures.load());
  s += ",\"freeHeap\":" + String(ESP.getFreeHeap());
  s += ",\"clients\":" + String(WiFi.softAPgetStationNum());
  s += ",\"uptime\":" + String(millis()/1000);
  s += ",\"ledMode\":" + String(ledMode) + "}";
  return s;
}

esp_err_t streamHandler(httpd_req_t* req) {
  if (!cameraReady || !streamEnabled.load()) {
    httpd_resp_set_status(req, "503 Service Unavailable");
    return httpd_resp_send(req, "Start stream first", HTTPD_RESP_USE_STRLEN);
  }
  connected = true;
  httpd_resp_set_type(req, "multipart/x-mixed-replace;boundary=frame");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  esp_err_t result = ESP_OK;
  while (streamEnabled.load()) {
    const unsigned long frameStarted = millis();
    unsigned long started = millis();
    camera_fb_t* fb = esp_camera_fb_get();
    captureMs = millis() - started;
    if (!fb) { captureFailures++; result = ESP_FAIL; break; }
    char header[100];
    int len = snprintf(header, sizeof(header), "\r\n--frame\r\nContent-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n", (unsigned)fb->len);
    started = millis();
    result = httpd_resp_send_chunk(req, header, len);
    if (result == ESP_OK) result = httpd_resp_send_chunk(req, (const char*)fb->buf, fb->len);
    unsigned long elapsed = millis() - started;
    writeMs = elapsed;
    if (elapsed > maxWriteMs.load()) maxWriteMs = elapsed;
    lastSize = fb->len;
    esp_camera_fb_return(fb);
    if (result != ESP_OK) { writeFailures++; break; }
    frames++;
    // Cap at 25 FPS without accumulating missed deadlines; capture latest next time.
    const unsigned long frameElapsed = millis() - frameStarted;
    vTaskDelay(pdMS_TO_TICKS(frameElapsed < 40 ? 40 - frameElapsed : 1));
  }
  connected = false;
  if (result == ESP_OK) result = httpd_resp_send_chunk(req, nullptr, 0);
  return result;
}

void setup() {
  pinMode(LED_PIN, OUTPUT); setLed(false);
  Serial.begin(115200); delay(1000);
  cameraReady = initCamera();
  WiFi.mode(WIFI_AP);
  WiFi.setSleep(false);
  if (!WiFi.softAP("XIAO-Camera", AP_PASSWORD, 6, false, 2)) {
    Serial.println("SoftAP failed"); return;
  }
  Serial.print("Open http://"); Serial.println(WiFi.softAPIP());
  server.on("/", [] { server.sendHeader("Cache-Control", "no-store"); server.send_P(200, "text/html; charset=utf-8", WEB_PAGE_HTML); });
  server.on("/api/status", [] { server.send(200, "application/json", statusJson()); });
  server.on("/api/stream/start", [] { streamEnabled = cameraReady; server.send(200, "application/json", statusJson()); });
  server.on("/api/stream/stop", [] { streamEnabled = false; server.send(200, "application/json", statusJson()); });
  server.on("/api/led/on", [] { ledMode=1; setLed(true); server.send(200); });
  server.on("/api/led/off", [] { ledMode=0; setLed(false); server.send(200); });
  server.on("/api/led/blink", [] { ledMode=2; server.send(200); });
  server.begin();
  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.server_port = 81;
  config.ctrl_port = 32769;
  config.core_id = 0;
  config.stack_size = 8192;
  config.send_wait_timeout = 1;
  config.recv_wait_timeout = 1;
  httpd_handle_t handle = nullptr;
  if (httpd_start(&handle, &config) == ESP_OK) {
    httpd_uri_t uri = {};
    uri.uri = "/stream"; uri.method = HTTP_GET; uri.handler = streamHandler;
    Serial.printf("Stream route registration: %d\n", httpd_register_uri_handler(handle, &uri));
  } else { Serial.println("Stream server failed"); }
}

void loop() {
  server.handleClient();
  unsigned long now = millis();
  if (ledMode == 2 && now-lastBlink >= 500) { lastBlink=now; setLed(!ledOn); }
  if (now-lastReport >= 2000) {
    unsigned long current = frames.load();
    measuredFps = (current-reportFrames)*1000.0f/(now-lastReport);
    reportFrames=current; lastReport=now;
    Serial.println(statusJson());
  }
  delay(1);
}
