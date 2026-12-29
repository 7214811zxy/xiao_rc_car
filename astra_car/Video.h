#pragma once
#include <esp_camera.h>
#include <esp_http_server.h>
#include <atomic>
#include "CameraPins.h"

std::atomic<bool> cameraReady{false};
std::atomic<uint32_t> frames{0};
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
  config.pin_sccb_sda = SIOD_GPIO_NUM;
  config.pin_sccb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;
  config.grab_mode = CAMERA_GRAB_LATEST;

  if (!psramFound()) {
    return false;
  }
  config.frame_size = FRAMESIZE_VGA;
  config.jpeg_quality = 30;
  config.fb_count = 2;
  config.fb_location = CAMERA_FB_IN_PSRAM;

  esp_err_t error = esp_camera_init(&config);
  if (error != ESP_OK) {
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
  return true;
}



esp_err_t streamHandler(httpd_req_t* req) {
  if (!cameraReady) {
    httpd_resp_set_status(req, "503 Service Unavailable");
    return httpd_resp_send(req, "Start stream first", HTTPD_RESP_USE_STRLEN);
  }
  httpd_resp_set_type(req, "multipart/x-mixed-replace;boundary=frame");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  esp_err_t result = ESP_OK;
  while (true) {
    const unsigned long frameStarted = millis();
    camera_fb_t* fb = esp_camera_fb_get();
    if (!fb) { result = ESP_FAIL; break; }
    char header[100];
    int len = snprintf(header, sizeof(header), "\r\n--frame\r\nContent-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n", (unsigned)fb->len);
    result = httpd_resp_send_chunk(req, header, len);
    if (result == ESP_OK) result = httpd_resp_send_chunk(req, (const char*)fb->buf, fb->len);
    esp_camera_fb_return(fb);
    if (result != ESP_OK) { break; }
    frames++;
    // Cap at 25 FPS without accumulating missed deadlines; capture latest next time.
    const unsigned long frameElapsed = millis() - frameStarted;
    vTaskDelay(pdMS_TO_TICKS(frameElapsed < 40 ? 40 - frameElapsed : 1));
  }
  return result;
}


void startCamera() {
  if (!initCamera()) return;
  cameraReady = true;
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
    cameraReady = httpd_register_uri_handler(handle, &uri) == ESP_OK;
  } else { cameraReady = false; }
}
