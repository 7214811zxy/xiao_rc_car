#pragma once
#include <stdint.h>

// Signed throttle in percent. Positive steering turns right.
struct Drive {
  static constexpr unsigned timeoutMs = 350, reverseMs = 400;
  static constexpr int maxDuty = 70;
  uint32_t session = 0, lastPacket = 0, stoppedAt = 0;
  int duty = 0, steering = 0, lastDirection = 0;
  bool fault = false;
  const char* reason = "boot";

  int pulseUs() const {
    return 1600 - (steering > 0 ? steering * 160 / 100 : steering);
  }
  void neutral(uint32_t now) {
    if (duty) stoppedAt = now;
    duty = 0;
  }
  void lock(uint32_t now, const char* why) {
    neutral(now);
    steering = 0;
    session = 0;
    reason = why;
  }
  void tick(uint32_t now, bool faultPinLow) {
    fault = faultPinLow;
    if (fault) lock(now, "fault");
    if (session && now - lastPacket >= timeoutMs) lock(now, "timeout");
    if (!duty && now - stoppedAt >= reverseMs) lastDirection = 0;
  }
  bool arm(uint32_t now, uint32_t id) {
    if (!id || session || fault) return false;
    session = id;
    lastPacket = now;
    reason = "armed";
    return true;
  }
  bool command(uint32_t now, uint32_t id, int power, int angle) {
    if (!session || session != id) return false;
    if (now - lastPacket >= timeoutMs || power < -maxDuty || power > maxDuty ||
        angle < -100 || angle > 100) {
      lock(now, "invalid");
      return false;
    }
    lastPacket = now;
    steering = angle;
    int dir = (power > 0) - (power < 0);
    if (!dir || (lastDirection && lastDirection != dir)) {
      neutral(now);
    } else {
      duty = power;
      lastDirection = dir;
    }
    return true;
  }
};
