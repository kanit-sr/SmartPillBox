#include "indicator.h"
#include <Arduino.h>
#include <driver/gpio.h>
#include "config.h"

#define BLINK_MS          500UL  // LED กะพริบ ติด/ดับ อย่างละเท่านี้
#define YELLOW_GREEN_PWM  45     // ความสว่างเขียวตอนสีเหลือง (0–255): หรี่ลงไม่ให้กลบสีแดง
#define CYAN_GREEN_PWM    60     // ความสว่างเขียวตอนสี Cyan (0–255): หรี่ลงให้สีฟ้าเด่นขึ้น

static LedMode  led = LED_OFF;
static BeepMode beep = BEEP_OFF;
static unsigned long beepStart = 0;  // เวลาที่เริ่มโหมดเสียงปัจจุบัน
static unsigned long chirpUntil = 0; // บี๊บสั้นทับถึงเวลานี้
static int lastG = -1;               // จำค่า PWM ล่าสุดของขา G เพื่อไม่เรียก analogWrite ซ้ำทุก 20 ms

static void setRgb(bool r, uint8_t g, bool b) {
  digitalWrite(PIN_LED_R, r ? HIGH : LOW);
  if (g != lastG) {
    analogWrite(PIN_LED_G, g);
    lastG = g;
  }
  digitalWrite(PIN_LED_B, b ? HIGH : LOW);
}

void indicatorBegin() {
  pinMode(PIN_LED_R, OUTPUT);
  pinMode(PIN_LED_G, OUTPUT);
  pinMode(PIN_LED_B, OUTPUT);
  gpio_set_drive_capability((gpio_num_t)PIN_LED_R, GPIO_DRIVE_CAP_3);  // เพิ่มแรงขับขา R/B ให้สีแดง-ฟ้าเข้มขึ้น
  gpio_set_drive_capability((gpio_num_t)PIN_LED_B, GPIO_DRIVE_CAP_3);
  pinMode(PIN_BUZZER, OUTPUT);
  setRgb(false, 0, false);
  digitalWrite(PIN_BUZZER, LOW);
}

void indicatorSet(LedMode l, BeepMode b) {
  led = l;
  if (b != beep) {
    beep = b;
    beepStart = millis();  // เริ่มรูปแบบเสียงใหม่จากต้นรอบ (บี๊บแรกดังทันที)
  }
}

void indicatorChirp() { chirpUntil = millis() + 150; }

// ดังช่วง onMs แรกของทุกๆ periodMs
static bool pulse(unsigned long t, unsigned long periodMs, unsigned long onMs) {
  return (t % periodMs) < onMs;
}

void indicatorLoop() {
  unsigned long now = millis();
  bool blinkOn = (now / BLINK_MS) % 2 == 0;

  switch (led) {
    case LED_OFF:        setRgb(false, 0, false); break;
    case LED_GREEN:      setRgb(false, 255, false); break;
    case LED_YELLOW:     setRgb(true, YELLOW_GREEN_PWM, false); break;
    case LED_BLUE:       setRgb(false, CYAN_GREEN_PWM, true); break;                 // Cyan (เขียวหรี่+น้ำเงินเต็ม)
    case LED_BLUE_BLINK: setRgb(false, blinkOn ? CYAN_GREEN_PWM : 0, blinkOn); break; // Cyan กะพริบ
    case LED_RED_BLINK:  setRgb(blinkOn, 0, false); break;
  }

  unsigned long t = now - beepStart;
  bool on = false;
  switch (beep) {
    case BEEP_OFF:       on = false; break;
    case BEEP_PILL:      on = pulse(t, 5000, 150); break;
    case BEEP_PILL_FAST: on = pulse(t, 1000, 150); break;
    case BEEP_FALL_FAST: on = pulse(t, 400, 200); break;
    case BEEP_FALL_SLOW: on = pulse(t, FALL_SLOW_BEEP_MS, 300); break;
  }
  if ((long)(chirpUntil - now) > 0) on = true;
  digitalWrite(PIN_BUZZER, on ? HIGH : LOW);
}
