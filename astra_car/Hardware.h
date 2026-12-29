#pragma once
#include <Arduino.h>
#include <driver/ledc.h>
#include "Drive.h"

// PCB3. GPIO43/44 are shared with UART0. Never start Serial0.
constexpr int EN_PIN = D6, FAULT_PIN = D7;
constexpr auto SPEED = LEDC_LOW_SPEED_MODE;
constexpr auto A = LEDC_CHANNEL_2, B = LEDC_CHANNEL_3, SERVO = LEDC_CHANNEL_4;
Drive drive;
SemaphoreHandle_t guard;
bool controlReady = false;

inline bool pwmTimer(ledc_timer_t n, uint32_t hz, ledc_timer_bit_t bits) {
  ledc_timer_config_t t{};
  t.speed_mode = SPEED;
  t.timer_num = n;
  t.duty_resolution = bits;
  t.freq_hz = hz;
  t.clk_cfg = LEDC_AUTO_CLK;
  return ledc_timer_config(&t) == ESP_OK;
}
inline bool pwmPin(int pin, ledc_channel_t ch, ledc_timer_t timer, uint32_t duty) {
  ledc_channel_config_t c{};
  c.gpio_num = pin;
  c.speed_mode = SPEED;
  c.channel = ch;
  c.timer_sel = timer;
  c.duty = duty;
  return ledc_channel_config(&c) == ESP_OK;
}
inline uint32_t servoCount(int us) { return (us * 16384U + 10000) / 20000; }
inline bool output(ledc_channel_t ch, uint32_t value) {
  return ledc_set_duty(SPEED, ch, value) == ESP_OK && ledc_update_duty(SPEED, ch) == ESP_OK;
}

// Only this task writes the outputs after boot. No network calls while holding guard.
inline void motorTask(void*) {
  int previous = 0, angle = 0;
  for (;;) {
    xSemaphoreTake(guard, portMAX_DELAY);
    drive.tick(millis(), !digitalRead(FAULT_PIN));
    int d = drive.duty;
    bool ok = true;
    if (!d) digitalWrite(EN_PIN, LOW);
    if (previous != d) {
      ok = output(A, d > 0 ? d * 1024 / 100 : 0);
      ok = output(B, d < 0 ? -d * 1024 / 100 : 0) && ok;
      previous = d;
    }
    if (angle != drive.steering) {
      ok = output(SERVO, servoCount(drive.pulseUs())) && ok;
      angle = drive.steering;
    }
    if (!ok) {
      controlReady = false;
      drive.lock(millis(), "pwm");
    }
    digitalWrite(EN_PIN, controlReady && drive.duty ? HIGH : LOW);
    xSemaphoreGive(guard);
    delay(5);
  }
}
inline void initDrive() {
  // Camera XCLK uses channel 0 / timer 0. Use fixed IDF allocations.
  if (!pwmTimer(LEDC_TIMER_1, 20000, LEDC_TIMER_10_BIT) ||
      !pwmTimer(LEDC_TIMER_2, 50, LEDC_TIMER_14_BIT) ||
      !pwmPin(D1, A, LEDC_TIMER_1, 0) || !pwmPin(D3, B, LEDC_TIMER_1, 0) ||
      !pwmPin(D0, SERVO, LEDC_TIMER_2, servoCount(1600))) return;
  controlReady = true;
  if (xTaskCreatePinnedToCore(motorTask, "motor", 4096, nullptr, 4, nullptr, 1) != pdPASS)
    controlReady = false;
}
