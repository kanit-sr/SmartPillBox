// fall_alarm.h — alarm ล้ม / SOS ของกล่องยา (รันใน box_task)
// spec: 1-system-architect/docs/state-diagram.md หัวข้อ 1, netpie-schema.md หัวข้อ box_alarm_nodes
//   NO_ALARM → ได้ FALL_CONFIRMED / SOS (seq ใหม่, มาทาง alarm_queue) → เข้า alarm, เพิ่ม node ท้าย box_alarm_nodes
//   ระหว่าง alarm ได้อันใหม่ → เพิ่ม node (ไม่ซ้ำ) ไม่รีเซ็ตเวลา alarm
//   (event fall_confirmed / sos + LINE ส่งจาก link_task ไปแล้ว)
//   ครบ FALL_UNANSWERED_MS → fall_unanswered (LINE เตือนซ้ำ 1 ครั้ง)
//   fallClear() → fall_acknowledged, box_alarm_nodes = [], บอกกำไลผ่าน ACK (CMD_FALL_CLEARED)
#pragma once
#include <stdint.h>
#include "indicator.h"

void fallAlarmBegin();
// ได้จาก alarm_queue (type = PKT_FALL_CONFIRMED / PKT_SOS / PKT_FALL_CANCELLED)
void fallOnAlarm(uint8_t node, uint8_t type);
// กล่องรีบูตระหว่าง alarm: กลับเข้า alarm แบบเงียบ (ไม่ส่ง event / LINE ซ้ำ, เวลานับใหม่)
void fallRestore(const uint8_t* nodes, int n);
void fallAlarmLoop();

bool fallActive();
BeepMode fallBeep();         // BEEP_FALL_FAST ช่วง FALL_FAST_MS แรก แล้ว BEEP_FALL_SLOW
// node ที่อยู่ใน alarm เรียงตามลำดับที่เกิด (box_alarm_nodes) คืนจำนวน
int fallNodes(uint8_t* out, int max);
// เคลียร์ alarm: by = "button" หรือ "dashboard" (ไม่มี alarm อยู่ = ไม่ทำอะไร)
void fallClear(const char* by);
