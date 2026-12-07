// node_monitor.h — ตาราง node (กำไล) ในกล่องยา แยกต่อ node_id (รันใน link_task เท่านั้น)
// spec: state-diagram.md หัวข้อ 4, netpie-schema.md หัวข้อ Shadow / กล่องรีบูต, message-format.md (flags)
//
// ทุก packet ใหม่ (ไม่ซ้ำ) → field ของ node นั้นครบชุด 1 message (node<n>_state, node<n>_online
//   + hr/spo2/IMU/conf ตาม flags) → netpiePublishNode()
// event ของ node: node_power_off, node_offline, fall_confirmed, sos, fall_cancelled (ไม่มี low_battery แล้ว 2026-12-06)
// FALL_CONFIRMED / SOS / FALL_CANCELLED ส่งต่อให้ box_task ทาง alarm_queue
#pragma once
#include <stdint.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

struct AlarmMsg {   // alarm_queue: link_task → box_task
  uint8_t node;
  uint8_t type;     // PKT_FALL_CONFIRMED / PKT_SOS / PKT_FALL_CANCELLED
};

void nodeMonitorBegin(QueueHandle_t alarmQueue);
// packet จากกำไล (เรียกจาก callback ของ linkLoop ใน link_task)
void nodeOnPacket(uint8_t type, const uint8_t* data, int len, bool isDup);
// เรียกทุก ~1 วิ: node ที่เงียบเกิน NODE_TIMEOUT + คืนค่าตาราง node จาก shadow ตอนบูต
void nodeMonitorLoop();
void nodeMonitorPrint();
