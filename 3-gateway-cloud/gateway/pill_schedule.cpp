#include "pill_schedule.h"
#include <Arduino.h>
#include <time.h>
#include "protocol.h"
#include "espnow_link.h"
#include "netpie.h"
#include "sensors.h"
#include "inputs.h"
#include "config.h"

#define PERSON_RECENT_MS  5000UL  // เปิดฝาแล้วตัวบังเซนเซอร์ได้ เลยนับคนที่เห็นภายใน 5 วิล่าสุด

static char slots[MAX_PILL_SLOTS][6];
static int slotCount = 0;

static PillState state = PILL_IDLE;
static char curSlot[6] = "";          // มื้อที่กำลังเตือน
static unsigned long startMs = 0;      // เริ่มเตือนเมื่อไร (นับ 10/30 นาทีจากตรงนี้)
static unsigned long lastPersonMs = 0; // เห็นคนล่าสุดเมื่อไร (0 = ยังไม่เห็นในรอบนี้)

// กันเตือนมื้อเดิมซ้ำในวันเดียวกัน
static char lastFiredSlot[6] = "";
static int lastFiredDay = -1;

static bool remindStarted = false;     // เคยเริ่มเตือน (ใช้ startMs นับช่วงกลอนปลด)

// เวลาท้องถิ่นตอนนี้ คืน false ถ้ายังไม่ได้เวลาจาก NTP
static bool localNow(struct tm* t) {
  time_t now = netpieNow();
  if (!now) return false;
  localtime_r(&now, t);
  return true;
}

static void startRemind(const char* slot, bool fallActive) {
  strncpy(curSlot, slot, sizeof(curSlot) - 1);
  curSlot[sizeof(curSlot) - 1] = '\0';
  state = PILL_REMIND;
  startMs = millis();
  remindStarted = true;
  lastPersonMs = 0;
  if (!fallActive) linkSetAckCmd(CMD_PILL_REMIND);  // กำไลสั่นตอน ACK ของ STATUS ถัดไป
  Serial.printf("[pill] ถึงเวลากินยามื้อ %s\n", curSlot);
}

static void finish(const char* ev) {
  char d[40];
  if (!strcmp(ev, "pill_taken")) {
    unsigned long lateMin = (millis() - startMs) / MINUTE_MS;
    snprintf(d, sizeof(d), "{\"slot\":\"%s\",\"late_min\":%lu}", curSlot, lateMin);
  } else {
    snprintf(d, sizeof(d), "{\"slot\":\"%s\"}", curSlot);
  }
  netpieEvent(ev, d);
  Serial.printf("[pill] %s %s\n", ev, d);
  state = PILL_IDLE;
}

void pillBegin() {}

void pillSetSchedule(char newSlots[][6], int n) {
  slotCount = min(n, MAX_PILL_SLOTS);
  for (int i = 0; i < slotCount; i++) strcpy(slots[i], newSlots[i]);
  Serial.printf("[pill] ตารางยา %d มื้อ\n", slotCount);
}

void pillLoop(bool fallActive) {
  struct tm t;
  bool haveTime = localNow(&t);  // ยังไม่ได้ NTP = ยังเตือนตามตารางไม่ได้

  if (state == PILL_IDLE) {
    if (!haveTime) return;
    char hhmm[6];
    snprintf(hhmm, sizeof(hhmm), "%02d:%02d", t.tm_hour, t.tm_min);
    for (int i = 0; i < slotCount; i++) {
      if (strcmp(slots[i], hhmm) != 0) continue;
      if (!strcmp(lastFiredSlot, hhmm) && lastFiredDay == t.tm_yday) return;  // มื้อนี้เตือนไปแล้ว
      strcpy(lastFiredSlot, hhmm);
      lastFiredDay = t.tm_yday;
      startRemind(hhmm, fallActive);
      return;
    }
    return;
  }

  // กำลังเตือนอยู่ (REMIND / ESCALATE / MUTED)
  if (personNear()) lastPersonMs = millis() ? millis() : 1;
  bool personRecent = lastPersonMs && millis() - lastPersonMs < PERSON_RECENT_MS;

  if (lidOpenHeld() && personRecent) {
    finish("pill_taken");
  } else if (millis() - startMs >= PILL_MISSED_MS) {
    finish("pill_missed");
  } else if (state == PILL_REMIND && lastPersonMs == 0 && millis() - startMs >= PILL_ESCALATE_MS) {
    state = PILL_ESCALATE;
    if (!fallActive) linkSetAckCmd(CMD_PILL_REMIND);  // สั่งกำไลสั่นอีกรอบ
    Serial.println("[pill] ไม่เจอคนหน้ากล่อง เตือนถี่ขึ้น");
  }
}

void pillMute() {
  if (state == PILL_REMIND || state == PILL_ESCALATE) {
    state = PILL_MUTED;
    Serial.println("[pill] ปิดเสียงเตือนยา (ยังรอเปิดฝา)");
  }
}

void pillStartNow(bool fallActive) {
  if (state != PILL_IDLE) return;
  struct tm t;
  char hhmm[6] = "test";
  if (localNow(&t)) snprintf(hhmm, sizeof(hhmm), "%02d:%02d", t.tm_hour, t.tm_min);
  startRemind(hhmm, fallActive);
}

PillState pillState() { return state; }

bool pillInSlot() {
  if (state != PILL_IDLE) return true;
  if (remindStarted && millis() - startMs < PILL_MISSED_MS) return true;  // กินแล้ว แต่ยังไม่ครบ 30 นาที
  struct tm t;
  if (!localNow(&t)) return false;  // ยังไม่มีเวลา NTP = ล็อกไว้ (ปลดได้ด้วยปุ่มกดค้าง)
  long nowSec = t.tm_hour * 3600L + t.tm_min * 60L + t.tm_sec;
  for (int i = 0; i < slotCount; i++) {
    long slotSec = atoi(slots[i]) * 3600L + atoi(slots[i] + 3) * 60L;
    long since = nowSec - slotSec;
    if (since < 0) since += 24 * 3600L;  // มื้อดึกข้ามเที่ยงคืน
    if (since < (long)(PILL_MISSED_MS / 1000)) return true;
  }
  return false;
}

void pillPrint() {
  static const char* names[] = {"IDLE", "REMIND", "ESCALATE", "MUTED"};
  Serial.printf("  pill: %s มื้อ=%s ผ่านไป %lu วิ, ตาราง:", names[state], curSlot,
                state == PILL_IDLE ? 0 : (millis() - startMs) / 1000);
  for (int i = 0; i < slotCount; i++) Serial.printf(" %s", slots[i]);
  Serial.println();
}
