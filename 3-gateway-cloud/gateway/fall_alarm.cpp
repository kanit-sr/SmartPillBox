#include "fall_alarm.h"
#include <Arduino.h>
#include "protocol.h"
#include "espnow_link.h"
#include "netpie.h"
#include "config.h"

static uint8_t alarmNodes[MAX_NODES];  // box_alarm_nodes
static int alarmN = 0;
static unsigned long startMs = 0;
static bool unansweredSent = false;

static void addNode(uint8_t node) {
  for (int i = 0; i < alarmN; i++)
    if (alarmNodes[i] == node) return;  // มีอยู่แล้ว ไม่เพิ่มซ้ำ
  if (alarmN < MAX_NODES) alarmNodes[alarmN++] = node;
}

static void enter(uint8_t node) {
  if (alarmN == 0) {  // alarm อยู่แล้ว ไม่รีเซ็ตเวลา
    startMs = millis();
    unansweredSent = false;
  }
  addNode(node);
}

void fallAlarmBegin() { alarmN = 0; }

void fallOnAlarm(uint8_t node, uint8_t type) {
  if (type == PKT_FALL_CONFIRMED || type == PKT_SOS) {
    enter(node);
    Serial.printf("[fall] alarm %s จาก node %u (alarm %d node)\n", type == PKT_SOS ? "SOS" : "ล้ม", node, alarmN);
  } else if (type == PKT_FALL_CANCELLED) {
    Serial.printf("[fall] node %u ยกเลิกเอง ไม่เปลี่ยน alarm\n", node);
  }
}

void fallRestore(const uint8_t* nodes, int n) {
  for (int i = 0; i < n; i++) enter(nodes[i]);
  Serial.printf("[fall] กลับเข้า alarm แบบเงียบหลังรีบูต (%d node)\n", alarmN);
}

void fallAlarmLoop() {
  if (alarmN == 0 || unansweredSent) return;
  if (millis() - startMs >= FALL_UNANSWERED_MS) {
    char d[24];
    snprintf(d, sizeof(d), "{\"after_s\":%lu}", (millis() - startMs) / 1000);
    netpieEvent("fall_unanswered", d, 0, alarmNodes[0]);
    unansweredSent = true;
    Serial.println("[fall] ยังไม่มีคนรับเหตุ ส่ง LINE เตือนซ้ำ");
  }
}

bool fallActive() { return alarmN > 0; }

int fallNodes(uint8_t* out, int max) {
  int n = alarmN < max ? alarmN : max;
  memcpy(out, alarmNodes, n);
  return n;
}

BeepMode fallBeep() {
  if (alarmN == 0) return BEEP_OFF;
  return millis() - startMs < FALL_FAST_MS ? BEEP_FALL_FAST : BEEP_FALL_SLOW;
}

void fallClear(const char* by) {
  if (alarmN == 0) return;
  char d[48];
  snprintf(d, sizeof(d), "{\"by\":\"%s\",\"after_s\":%lu}", by, (millis() - startMs) / 1000);
  netpieEvent("fall_acknowledged", d, 0, alarmNodes[0]);
  for (int i = 0; i < alarmN; i++) linkSetAckCmd(CMD_FALL_CLEARED, alarmNodes[i]);  // บอกเฉพาะ node ที่เกิดเหตุ
  Serial.printf("[fall] เคลียร์ alarm %d node โดย %s\n", alarmN, by);
  alarmN = 0;  // box_alarm_nodes = [] → box_task publish ทันที (ไม่แตะ node<n>_state)
}
