#include "inputs.h"
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <driver/gpio.h>
#include <esp_timer.h>
#include "config.h"

struct PinEvent {   // btn_queue: ISR → box_task
  uint8_t  pin;
  uint8_t  level;
  uint32_t ms;
};

struct Input {
  bool     active;       // ค่าที่ผ่าน debounce แล้ว (ปุ่ม: กดอยู่, reed: ฝาเปิด)
  uint32_t lastAcceptMs; // เวลาที่รับการเปลี่ยนล่าสุด
  uint32_t lastEventMs;  // เวลาของ interrupt ล่าสุด (รวมที่ถูกทิ้ง)
};

static QueueHandle_t btnQueue;
static Input btn, reed;
static uint32_t pressStart = 0;
static bool longReady = false;
static bool btnBootIgnore = false;  // ปุ่มถูกกดค้างอยู่ตอนบูต ไม่นับครั้งนั้น
static uint32_t lidOpenedAt = 0, lidClosedAt = 0;

// ISR สั้นที่สุด: ห้าม delay / Serial / Wi-Fi แค่จดแล้วส่งเข้า queue
static void IRAM_ATTR onPinChange(void* arg) {
  const uint8_t pin = (uint8_t)(uintptr_t)arg;
  PinEvent e = {pin, (uint8_t)gpio_get_level((gpio_num_t)pin), (uint32_t)(esp_timer_get_time() / 1000ULL)};
  BaseType_t woken = pdFALSE;
  xQueueSendFromISR(btnQueue, &e, &woken);
  if (woken) portYIELD_FROM_ISR();
}

static bool toActive(uint8_t pin, int level) {
  return pin == PIN_BUTTON ? level == LOW : level == REED_OPEN_LEVEL;
}

// รับการเปลี่ยนที่ผ่าน debounce แล้ว คืนเหตุการณ์ของปุ่ม (ถ้ามี)
static ButtonEvent apply(uint8_t pin, bool active, uint32_t ms) {
  Input& in = pin == PIN_BUTTON ? btn : reed;
  if (active == in.active) return BTN_NONE;
  in.active = active;
  in.lastAcceptMs = ms;

  if (pin == PIN_REED) {
    if (active) lidOpenedAt = ms;
    else lidClosedAt = ms;
    Serial.printf("[isr] ฝา%s\n", active ? "เปิด" : "ปิด");
    return BTN_NONE;
  }
  if (active) {  // กดลง: เริ่มจับเวลา ยังไม่ตัดสิน
    pressStart = ms;
    longReady = false;
    btnBootIgnore = false;
    return BTN_NONE;
  }
  if (btnBootIgnore) {
    btnBootIgnore = false;
    return BTN_NONE;
  }
  uint32_t held = ms - pressStart;  // ปล่อย: ตัดสินตอนนี้
  Serial.printf("[isr] ปุ่มปล่อยหลังกด %lu ms\n", (unsigned long)held);
  return held >= BUTTON_LONG_MS ? BTN_LONG : BTN_SHORT;
}

void inputsBegin() {
  btnQueue = xQueueCreate(16, sizeof(PinEvent));
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  pinMode(PIN_REED, REED_PIN_MODE);  // ห้ามปล่อยลอย ไม่งั้น interrupt รัวไม่หยุด
  uint32_t now = millis();
  btn.active = toActive(PIN_BUTTON, digitalRead(PIN_BUTTON));
  reed.active = toActive(PIN_REED, digitalRead(PIN_REED));
  btn.lastAcceptMs = btn.lastEventMs = now;
  reed.lastAcceptMs = reed.lastEventMs = now;
  pressStart = now;
  btnBootIgnore = btn.active;
  lidClosedAt = lidOpenedAt = now;
  attachInterruptArg(PIN_BUTTON, onPinChange, (void*)(uintptr_t)PIN_BUTTON, CHANGE);
  attachInterruptArg(PIN_REED, onPinChange, (void*)(uintptr_t)PIN_REED, CHANGE);
}

ButtonEvent inputsPoll() {
  ButtonEvent ev = BTN_NONE;
  PinEvent e;
  // ทีละเหตุการณ์: เจอเหตุการณ์ของปุ่มแล้วหยุด ที่เหลือรอรอบถัดไป
  while (ev == BTN_NONE && xQueueReceive(btnQueue, &e, 0) == pdTRUE) {
    Input& in = e.pin == PIN_BUTTON ? btn : reed;
    in.lastEventMs = e.ms;
    if (e.ms - in.lastAcceptMs < DEBOUNCE_MS) continue;  // ขาเด้ง ทิ้ง
    ev = apply(e.pin, toActive(e.pin, e.level), e.ms);
  }

  // ขาเด้งช่วงท้ายถูกทิ้งไป → ถ้าเงียบแล้วค่าจริงต่างจากที่จำไว้ ให้ตามค่าจริง
  uint32_t now = millis();
  if (ev == BTN_NONE && now - btn.lastEventMs >= DEBOUNCE_MS && now - btn.lastAcceptMs >= DEBOUNCE_MS) {
    ev = apply(PIN_BUTTON, toActive(PIN_BUTTON, digitalRead(PIN_BUTTON)), now);
  }
  if (now - reed.lastEventMs >= DEBOUNCE_MS && now - reed.lastAcceptMs >= DEBOUNCE_MS) {
    apply(PIN_REED, toActive(PIN_REED, digitalRead(PIN_REED)), now);
  }

  // กดค้างครบ 3 วิ (ยังไม่ปล่อย)
  if (ev == BTN_NONE && btn.active && !btnBootIgnore && !longReady && now - pressStart >= BUTTON_LONG_MS) {
    longReady = true;
    ev = BTN_LONG_READY;
  }
  return ev;
}

bool lidOpen() { return reed.active; }
bool lidOpenHeld() { return reed.active && millis() - lidOpenedAt >= LID_OPEN_HOLD_MS; }
unsigned long lidClosedSince() { return lidClosedAt; }
