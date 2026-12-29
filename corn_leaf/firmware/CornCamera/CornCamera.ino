#include <WiFi.h>
#include <esp_http_server.h>
#include <esp_random.h>
#include "Camera.h"
#include "Secrets.h"

// The video and command HTTP servers run on separate tasks. The Arduino loop
// owns expiry even when either server is waiting on a socket.
constexpr int OUTPUT_PIN = D0;
constexpr uint32_t HISTORY = 32;
portMUX_TYPE lockState = portMUX_INITIALIZER_UNLOCKED;
uint32_t sessionId = 0, frameId = 0, accepted = 0, sentAt[HISTORY] = {};
uint32_t raisedAt = 0, holdMs = 0;

void expireOutput(uint32_t now) {
  if (holdMs && now - raisedAt >= holdMs) {
    holdMs = 0;
    digitalWrite(OUTPUT_PIN, LOW);
  }
}

esp_err_t stream(httpd_req_t* req) {
  const uint32_t session = esp_random() | 1U;
  portENTER_CRITICAL(&lockState);
  sessionId = session;
  frameId = accepted = 0;
  portEXIT_CRITICAL(&lockState);
  httpd_resp_set_type(req, "multipart/x-mixed-replace;boundary=frame");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  esp_err_t result = ESP_OK;
  while (result == ESP_OK) {
    const uint32_t start = millis();
    camera_fb_t* fb = esp_camera_fb_get();
    if (!fb) { result = ESP_FAIL; break; }
    portENTER_CRITICAL(&lockState);
    const uint32_t id = ++frameId;
    sentAt[id % HISTORY] = millis();
    portEXIT_CRITICAL(&lockState);
    char header[180];
    int n = snprintf(header, sizeof(header),
      "\r\n--frame\r\nContent-Type: image/jpeg\r\nContent-Length: %u\r\n"
      "X-Session: %lu\r\nX-Frame: %lu\r\n\r\n", (unsigned)fb->len,
      (unsigned long)session, (unsigned long)id);
    result = httpd_resp_send_chunk(req, header, n);
    if (result == ESP_OK)
      result = httpd_resp_send_chunk(req, (const char*)fb->buf, fb->len);
    esp_camera_fb_return(fb);
    const uint32_t elapsed = millis() - start;
    delay(elapsed < 40 ? 40 - elapsed : 1);
  }
  portENTER_CRITICAL(&lockState);
  sessionId = 0;
  portEXIT_CRITICAL(&lockState);
  return result;
}

// Only numeric, bounded fields are accepted. A browser cross-origin form
// cannot set this header. No state-changing GET requests.
esp_err_t output(httpd_req_t* req) {
  uint32_t session = 0, frame = 0, duration = 0;
  if (req->method == HTTP_POST) {
    char cmd[48];
    if (req->content_len != 0 ||
        httpd_req_get_hdr_value_str(req, "X-Corn-Output", cmd, sizeof(cmd)) != ESP_OK ||
        strspn(cmd, "0123456789,") != strlen(cmd))
      return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Bad command");
    unsigned long long a, b, c;
    char extra;
    if (sscanf(cmd, "%10llu,%10llu,%5llu%c", &a, &b, &c, &extra) != 3 ||
        !a || a > UINT32_MAX || b > UINT32_MAX || c > 60000 || c % 100 ||
        ((c == 0) != (b == 0)))
      return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Out of range");
    session = a; frame = b; duration = c;
  }
  portENTER_CRITICAL(&lockState);
  const uint32_t now = millis();
  expireOutput(now);
  bool ok = true;
  if (req->method == HTTP_POST) {
    if (session != sessionId) {
      ok = false;
    } else if (!duration) {
      accepted = frameId;
      holdMs = 0;
      digitalWrite(OUTPUT_PIN, LOW);
    } else if (frame <= accepted || frame > frameId || frameId - frame >= HISTORY ||
               now - sentAt[frame % HISTORY] > 800) {
      ok = false;
    } else {
      accepted = frame;
      holdMs = duration;
      raisedAt = now;
      digitalWrite(OUTPUT_PIN, HIGH);
    }
  }
  const uint32_t left = holdMs ? holdMs - (now - raisedAt) : 0;
  const uint32_t ack = accepted;
  portEXIT_CRITICAL(&lockState);
  char reply[96];
  snprintf(reply, sizeof(reply), "{\"frame\":%lu,\"remaining_ms\":%lu}",
           (unsigned long)ack, (unsigned long)left);
  if (!ok) httpd_resp_set_status(req, "409 Conflict");
  httpd_resp_set_type(req, "application/json");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  return httpd_resp_sendstr(req, reply);
}

void setup() {
  pinMode(OUTPUT_PIN, OUTPUT);
  digitalWrite(OUTPUT_PIN, LOW);
  Serial.begin(115200);
  if (!initCamera()) return;
  WiFi.mode(WIFI_AP);
  WiFi.setSleep(false);
  if (!WiFi.softAP("XIAO-Camera", AP_PASSWORD, 6, false, 1)) return;
  httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
  cfg.stack_size = 8192;
  cfg.send_wait_timeout = cfg.recv_wait_timeout = 1;
  cfg.lru_purge_enable = true;
  httpd_handle_t control = nullptr, video = nullptr;
  if (httpd_start(&control, &cfg) != ESP_OK) return;
  httpd_uri_t uri = {};
  uri.uri = "/api/output"; uri.handler = output;
  uri.method = HTTP_GET;
  if (httpd_register_uri_handler(control, &uri) != ESP_OK) return;
  uri.method = HTTP_POST;
  if (httpd_register_uri_handler(control, &uri) != ESP_OK) return;
  cfg.server_port = 81;
  cfg.ctrl_port = 32769;
  cfg.core_id = 0;
  if (httpd_start(&video, &cfg) != ESP_OK) return;
  uri.uri = "/stream"; uri.method = HTTP_GET; uri.handler = stream;
  httpd_register_uri_handler(video, &uri);
}

void loop() {
  portENTER_CRITICAL(&lockState);
  expireOutput(millis());
  portEXIT_CRITICAL(&lockState);
  delay(1);
}
