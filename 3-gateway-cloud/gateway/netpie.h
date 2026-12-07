// netpie.h — กล่องยา ↔ NETPIE2020 (MQTT over TLS) + LINE
// spec: 1-system-architect/docs/netpie-schema.md, state-diagram.md หัวข้อ 0
//
// netpie_task (priority 2): MQTT port 8883 (TLS), publish shadow / event, รับคำสั่ง, store_forward, NTP
// LINE_task   (priority 1): ส่ง LINE ทีละข้อความจาก line_queue ส่งไม่ได้ค้างไว้ส่งใหม่
// ฟังก์ชันข้างล่างเรียกจาก link_task / box_task ได้ (ใช้ queue / mutex) และคืนค่าทันที
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <time.h>
#include "protocol.h"
#include "config.h"

// เริ่ม Wi-Fi + queue + netpie_task + LINE_task
// เรียกใน setup() "ก่อน" linkBegin(nullptr) เพราะ ESP-NOW ต้องเปิด Wi-Fi โหมด STA ก่อน
void netpieBegin();

bool netpieOnline();      // Wi-Fi + MQTT ต่ออยู่ไหม
time_t netpieNow();       // epoch วินาทีจาก NTP, 0 = ยังไม่ได้ sync

// ---------- Shadow ----------
// ค่า box_* ล่าสุด (box_task เขียน, netpie_task อ่าน ผ่าน mutex box_snapshot)
struct BoxSnapshot {
  float   temp;                 // NAN = อ่านไม่ได้ (ไม่ส่ง)
  float   hum;
  bool    lidOpen;
  bool    locked;
  bool    person;
  char    state[16];            // idle / pill_remind / pill_escalate / fall_alarm / storage_warn
  uint8_t alarmNodes[MAX_NODES];
  uint8_t alarmN;
};
// box_task เรียกทุกรอบได้: ถ้า field สำคัญเปลี่ยน (ทุกตัวยกเว้น temp / hum) จะ publish ทันที
void netpieBoxUpdate(const BoxSnapshot& s);
// link_task: รายชื่อ node ที่ลงทะเบียน → box_nodes
void netpieSetNodeList(const uint8_t* ids, int n);

// 1 packet = 1 message: link_task ส่ง field ของ node (JSON object เช่น {"node1_state":0,...})
// netpie_task รวม field ของกล่องลงไปใน @shadow/data/update เดียวกัน
// เน็ตหลุด = ทิ้ง (shadow ไม่เข้า store_forward ตาม spec)
bool netpiePublishNode(const char* fieldsJson);

// ---------- Event (@msg/spb/event + LINE) ----------
// ev    = ชื่อ event ตาม netpie-schema.md
// dJson = object ของ field "d" เช่น "{\"hr\":110}" (nullptr = {})
// ts    = เวลาที่เกิดจริง (epoch) 0 = ตอนนี้
// node  = node_id ที่เกี่ยวข้อง, event ของกล่องเองใส่ 0
// event เข้า store_forward (MQTT) และ line_queue (ถ้าเป็น event ที่ต้องแจ้ง LINE)
bool netpieEvent(const char* ev, const char* dJson = nullptr, time_t ts = 0, uint8_t node = 0);

// ---------- คำสั่ง (cmd_queue: netpie_task → box_task) ----------
enum NetCmdKind : uint8_t {
  NETCMD_CLEAR_ALARM,     // @msg/spb/cmd {"cmd":"clear_alarm"} หรือ box_clear_alarm_req เปลี่ยน
  NETCMD_SCHEDULE,        // box_schedule ใหม่
  NETCMD_RESTORE_ALARM    // กล่องรีบูตระหว่าง alarm: box_alarm_nodes ใน shadow ไม่ว่าง
};
struct NetCmd {
  NetCmdKind kind;
  uint8_t    n;                         // จำนวนมื้อ / จำนวน node
  char       slots[MAX_PILL_SLOTS][6];  // NETCMD_SCHEDULE
  uint8_t    nodes[MAX_NODES];          // NETCMD_RESTORE_ALARM
};
bool netpieTakeCmd(NetCmd* out);
// box_task เรียกหลังประมวลผล NETCMD_RESTORE_ALARM แล้ว เพื่อปลดล็อก alarmRestorePending
void netpieRestoreApplied();

// ---------- กล่องรีบูต: node เดิมจาก shadow (box_nodes + node<n>_state) ----------
// link_task เรียกเป็นระยะ คืน true ครั้งเดียวหลังได้คำตอบ @shadow/data/get ครั้งแรก
bool netpieTakeNodeRestore(uint8_t ids[MAX_NODES], uint8_t states[MAX_NODES], int* n);

// พิมพ์ stack ที่เหลือของ netpie_task / LINE_task (คำสั่ง ?)
void netpiePrintTasks();
