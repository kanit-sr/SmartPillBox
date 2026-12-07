#include "latch.h"
#include <Arduino.h>
#include "config.h"
#include "inputs.h"
#include "netpie.h"

#define SERVO_FREQ_HZ  50
#define SERVO_RES_BITS 14   // 20 ms = 16384 step

static LatchState state = LATCH_LOCKED;
static bool pwmOn = false;
static unsigned long pwmSince = 0;
static unsigned long emergencyAt = 0;

// SG90: 0° = 0.5 ms, 180° = 2.5 ms ในคาบ 20 ms
static uint32_t dutyFor(int deg) {
  uint32_t us = 500 + (uint32_t)deg * 2000 / 180;
  return us * ((1UL << SERVO_RES_BITS) - 1) / 20000;
}

static void servoTo(int deg) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  if (!pwmOn) ledcAttach(PIN_SERVO, SERVO_FREQ_HZ, SERVO_RES_BITS);
  ledcWrite(PIN_SERVO, dutyFor(deg));
#else
  if (!pwmOn) { ledcSetup(0, SERVO_FREQ_HZ, SERVO_RES_BITS); ledcAttachPin(PIN_SERVO, 0); }
  ledcWrite(0, dutyFor(deg));
#endif
  pwmOn = true;
  pwmSince = millis();
}

static void servoStop() {  // หยุด PWM: servo ไม่ค้างแรงบิด ถ้ากลอนติดก็ไม่ดันจนร้อน
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcDetach(PIN_SERVO);
#else
  ledcDetachPin(PIN_SERVO);
#endif
  pinMode(PIN_SERVO, OUTPUT);
  digitalWrite(PIN_SERVO, LOW);
  pwmOn = false;
}

static void go(LatchState s) {
  if (s == state) return;
  static const char* names[] = {"LOCKED", "UNLOCKED", "EMERGENCY_UNLOCKED"};
  bool wasLocked = state == LATCH_LOCKED;
  state = s;
  if (wasLocked != (s == LATCH_LOCKED)) servoTo(s == LATCH_LOCKED ? SERVO_LOCK_DEG : SERVO_UNLOCK_DEG);
  Serial.printf("[latch] %s\n", names[s]);
}

void latchBegin() {
  if (lidOpen()) {  // ห้ามล็อกตอนฝาเปิด (state-diagram.md 2.1) — พอฝาปิดจะล็อกเองใน latchLoop
    state = LATCH_UNLOCKED;
    servoTo(SERVO_UNLOCK_DEG);
    Serial.println("[latch] UNLOCKED (เปิดเครื่องขณะฝาเปิด รอฝาปิดแล้วล็อก)");
  } else {
    state = LATCH_LOCKED;
    servoTo(SERVO_LOCK_DEG);
    Serial.println("[latch] LOCKED (เปิดเครื่อง)");
  }
}

void latchLoop(bool inSlot) {
  if (pwmOn && millis() - pwmSince >= SERVO_HOLD_MS) servoStop();

  switch (state) {
    case LATCH_LOCKED:
      if (inSlot) go(LATCH_UNLOCKED);
      break;
    case LATCH_UNLOCKED:
      if (!inSlot && !lidOpen()) go(LATCH_LOCKED);  // ฝาเปิดอยู่ = รอให้ปิดก่อน
      break;
    case LATCH_EMERGENCY: {
      // นับ 5 วิจากตอนฝาปิด หรือตอนปลด (ถ้าฝาปิดอยู่แล้ว) อันไหนหลังกว่า
      unsigned long since = lidClosedSince();
      if ((long)(emergencyAt - since) > 0) since = emergencyAt;
      if (!lidOpen() && millis() - since >= LATCH_RELOCK_MS) go(inSlot ? LATCH_UNLOCKED : LATCH_LOCKED);
      break;
    }
  }
}

void latchEmergency(bool inSlot) {
  emergencyAt = millis();
  if (state != LATCH_EMERGENCY) {
    char d[24];
    snprintf(d, sizeof(d), "{\"in_slot\":%s}", inSlot ? "true" : "false");
    netpieEvent("emergency_unlock", d);
  }
  go(LATCH_EMERGENCY);
}

bool latchLocked() { return state == LATCH_LOCKED; }
LatchState latchState() { return state; }
