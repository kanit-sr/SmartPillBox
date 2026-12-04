#include "node_monitor.h"
#include <Arduino.h>
#include <stdarg.h>
#include "protocol.h"
#include "netpie.h"

enum NodeLink { NODE_ONLINE, NODE_OFFLINE, NODE_POWER_OFF };

struct Node {
  uint8_t  id;            // 0 = ช่องว่าง
  NodeLink link;
  unsigned long lastSeenMs;
  bool     lowBattSent;   // ส่ง low_battery ไปแล้ว รอแบตกลับมา ≥ LOW_BATT_PERCENT ก่อนส่งได้อีก
  bool     flagsKnown;    // ได้ STATUS แล้ว (หลังกล่องรีบูตยังไม่รู้จนได้ STATUS ถัดไป)
  uint8_t  flags;         // FLAG_* จาก STATUS ล่าสุด
  uint8_t  state;         // STATE_* = ชนิด packet ล่าสุด (node<n>_state)
};

static Node nodes[MAX_NODES];
static QueueHandle_t alarmQ;

// ---------- รายชื่อ node → box_nodes ----------
static void publishNodeList() {
  uint8_t ids[MAX_NODES];
  int n = 0;
  for (int i = 0; i < MAX_NODES; i++)
    if (nodes[i].id) ids[n++] = nodes[i].id;
  netpieSetNodeList(ids, n);
}

static Node* find(uint8_t id) {
  for (int i = 0; i < MAX_NODES; i++)
    if (nodes[i].id == id) return &nodes[i];
  return nullptr;
}

// หา node ในตาราง ถ้าไม่เจอลงทะเบียนใหม่ (ตารางเต็ม → nullptr)
static Node* findOrAdd(uint8_t id, NodeLink link, uint8_t state) {
  Node* n = find(id);
  if (n) return n;
  for (int i = 0; i < MAX_NODES; i++) {
    if (nodes[i].id) continue;
    nodes[i] = {id, link, millis(), false, false, 0, state};
    Serial.printf("[node] ลงทะเบียน node %u\n", id);
    publishNodeList();
    return &nodes[i];
  }
  Serial.printf("[node] ตาราง node เต็ม (%d) ทิ้ง packet ของ node %u\n", MAX_NODES, id);
  return nullptr;
}

// ---------- สร้าง field ของ node เป็น JSON object ----------
static char fbuf[384];
static size_t fn;

static void fBegin() { fbuf[0] = '{'; fbuf[1] = 0; fn = 1; }
static void fAdd(uint8_t id, const char* name, const char* fmt, ...) {
  if (fn >= sizeof(fbuf) - 1) return;
  fn += snprintf(fbuf + fn, sizeof(fbuf) - fn, "%s\"node%u_%s\":", fn > 1 ? "," : "", id, name);
  if (fn >= sizeof(fbuf) - 1) return;
  va_list ap;
  va_start(ap, fmt);
  fn += vsnprintf(fbuf + fn, sizeof(fbuf) - fn, fmt, ap);
  va_end(ap);
}
static bool fEnd() {
  if (fn >= sizeof(fbuf) - 2) return false;
  fbuf[fn++] = '}';
  fbuf[fn] = 0;
  return true;
}

static float clampf(float v, float lim) { return v > lim ? lim : (v < -lim ? -lim : v); }

// schema ของ NETPIE ตรวจช่วงค่า เกินช่วง = field หายเงียบ → clamp ก่อนส่ง
static void addImu(uint8_t id, const ImuSample& s) {
  fAdd(id, "acc_x", "%.3f", clampf(s.acc_x / (float)IMU_ACC_PER_G, IMU_ACC_MAX_G));
  fAdd(id, "acc_y", "%.3f", clampf(s.acc_y / (float)IMU_ACC_PER_G, IMU_ACC_MAX_G));
  fAdd(id, "acc_z", "%.3f", clampf(s.acc_z / (float)IMU_ACC_PER_G, IMU_ACC_MAX_G));
  fAdd(id, "gyro_x", "%.1f", clampf(s.gyro_x / (float)IMU_GYRO_PER_DPS, IMU_GYRO_MAX_DPS));
  fAdd(id, "gyro_y", "%.1f", clampf(s.gyro_y / (float)IMU_GYRO_PER_DPS, IMU_GYRO_MAX_DPS));
  fAdd(id, "gyro_z", "%.1f", clampf(s.gyro_z / (float)IMU_GYRO_PER_DPS, IMU_GYRO_MAX_DPS));
}
static void addPulse(uint8_t id, uint8_t hr, uint8_t spo2) {
  fAdd(id, "hr", "%u", hr);
  fAdd(id, "spo2", "%u", spo2 > 100 ? 100 : spo2);
}

// ---------- event ----------
static void sendEvent(const char* ev, const char* d, uint8_t id, time_t ts = 0) {
  netpieEvent(ev, d, ts, id);
  Serial.printf("[node] event %s node %u %s\n", ev, id, d);
}

// เวลาที่เกิดจริง = ตอนนี้ - age_ms (0 = ยังไม่มีเวลา NTP ให้ netpie ใส่ตอนส่งเอง)
static time_t eventTime(uint32_t ageMs) {
  time_t now = netpieNow();
  return now ? now - ageMs / 1000 : 0;
}

static void toAlarm(uint8_t id, uint8_t type) {
  AlarmMsg m = {id, type};
  if (xQueueSend(alarmQ, &m, 0) != pdTRUE) Serial.println("[node] alarm_queue เต็ม!");
}

// =====================================================================

void nodeMonitorBegin(QueueHandle_t alarmQueue) {
  alarmQ = alarmQueue;
  memset(nodes, 0, sizeof(nodes));
}

void nodeOnPacket(uint8_t type, const uint8_t* data, int len, bool isDup) {
  if (len < (int)sizeof(PacketHeader)) return;
  const uint8_t id = ((const PacketHeader*)data)->node_id;
  Node* n = findOrAdd(id, NODE_ONLINE, STATE_NORMAL);
  if (!n) return;

  // packet ทุกชนิดนับว่า "เห็น"
  n->lastSeenMs = millis();
  if (n->link != NODE_ONLINE && type != PKT_POWER_OFF) Serial.printf("[node] node %u กลับมา online\n", id);

  // packet ซ้ำ (กำไลส่งซ้ำจนได้ ACK): ACK ตอบไปแล้ว ไม่ publish ไม่ส่ง event ซ้ำ
  if (isDup) {
    if (type != PKT_POWER_OFF) n->link = NODE_ONLINE;
    return;
  }

  const uint8_t f = n->flagsKnown ? n->flags : 0;  // ยังไม่รู้ flags = ส่งแค่ state + online
  char d[48];
  fBegin();

  switch (type) {
    case PKT_STATUS: {
      if (len < (int)sizeof(StatusPacket)) return;
      const StatusPacket* p = (const StatusPacket*)data;
      n->flags = p->flags;
      n->flagsKnown = true;
      n->state = STATE_NORMAL;
      n->link = NODE_ONLINE;
      if (p->flags & FLAG_MAX30102_OK) addPulse(id, p->hr, p->spo2);
      if (p->flags & FLAG_MPU6050_OK) addImu(id, p->imu);

      if (p->batt_pct < LOW_BATT_PERCENT && !n->lowBattSent) {
        snprintf(d, sizeof(d), "{\"batt\":%u}", p->batt_pct);
        sendEvent("low_battery", d, id);
        n->lowBattSent = true;
      } else if (p->batt_pct >= LOW_BATT_PERCENT) {
        n->lowBattSent = false;
      }
      break;
    }
    case PKT_FALL_CONFIRMED: {
      if (len < (int)sizeof(FallConfirmedPacket)) return;
      const FallConfirmedPacket* p = (const FallConfirmedPacket*)data;
      n->state = STATE_FALL_CONFIRMED;
      n->link = NODE_ONLINE;
      if (f & FLAG_MAX30102_OK) addPulse(id, p->hr, p->spo2);
      if (f & FLAG_MPU6050_OK) addImu(id, p->imu);
      if (f & FLAG_MODEL_OK) fAdd(id, "conf", "%u", p->conf > 100 ? 100 : p->conf);
      snprintf(d, sizeof(d), "{\"hr\":%u,\"spo2\":%u,\"conf\":%u}", p->hr, p->spo2, p->conf);
      sendEvent("fall_confirmed", d, id, eventTime(p->age_ms));
      toAlarm(id, type);
      break;
    }
    case PKT_SOS: {
      if (len < (int)sizeof(SosPacket)) return;
      const SosPacket* p = (const SosPacket*)data;
      n->state = STATE_SOS;
      n->link = NODE_ONLINE;
      if (f & FLAG_MAX30102_OK) addPulse(id, p->hr, p->spo2);
      snprintf(d, sizeof(d), "{\"hr\":%u,\"spo2\":%u}", p->hr, p->spo2);
      sendEvent("sos", d, id, eventTime(p->age_ms));
      toAlarm(id, type);
      break;
    }
    case PKT_FALL_CANCELLED: {
      if (len < (int)sizeof(FallCancelledPacket)) return;
      const FallCancelledPacket* p = (const FallCancelledPacket*)data;
      n->state = STATE_FALL_CANCELLED;
      n->link = NODE_ONLINE;
      if (f & FLAG_MPU6050_OK) addImu(id, p->imu);
      if (f & FLAG_MODEL_OK) fAdd(id, "conf", "%u", p->conf > 100 ? 100 : p->conf);
      snprintf(d, sizeof(d), "{\"conf\":%u}", p->conf);
      sendEvent("fall_cancelled", d, id, eventTime(p->age_ms));  // แค่บันทึก ไม่เปลี่ยน alarm
      toAlarm(id, type);
      break;
    }
    case PKT_POWER_OFF: {
      if (len < (int)sizeof(PowerOffPacket)) return;
      const PowerOffPacket* p = (const PowerOffPacket*)data;
      n->state = STATE_POWER_OFF;
      n->link = NODE_POWER_OFF;  // จะไม่แจ้ง "ขาดการติดต่อ"
      snprintf(d, sizeof(d), "{\"batt\":%u}", p->batt_pct);
      sendEvent("node_power_off", d, id);
      break;
    }
    default:
      return;
  }

  // ทุก node เสมอ: state + online
  fAdd(id, "state", "%u", n->state);
  fAdd(id, "online", "%s", n->link == NODE_ONLINE ? "true" : "false");
  if (!fEnd() || !netpiePublishNode(fbuf)) Serial.printf("[node] publish shadow ของ node %u ไม่ได้\n", id);
}

void nodeMonitorLoop() {
  // กล่องรีบูต: ลงทะเบียน node เดิมจาก shadow (last_seen = ตอนนี้, state 4 = ปิดเครื่อง)
  uint8_t ids[MAX_NODES], states[MAX_NODES];
  int rn = 0;
  if (netpieTakeNodeRestore(ids, states, &rn)) {
    for (int i = 0; i < rn; i++) {
      if (find(ids[i])) continue;  // ได้ packet ก่อน shadow มาถึงแล้ว
      Node* n = findOrAdd(ids[i], states[i] == STATE_POWER_OFF ? NODE_POWER_OFF : NODE_ONLINE, states[i]);
      if (n) Serial.printf("[node] คืน node %u จาก shadow (state %u)\n", ids[i], states[i]);
    }
  }

  for (int i = 0; i < MAX_NODES; i++) {
    Node& n = nodes[i];
    if (!n.id || n.link != NODE_ONLINE) continue;
    if (millis() - n.lastSeenMs < NODE_TIMEOUT) continue;

    n.link = NODE_OFFLINE;  // แจ้งครั้งเดียว จนกว่าจะได้ packet ใหม่
    fBegin();
    fAdd(n.id, "online", "false");  // node ที่หายไปไม่ส่ง packet มา กล่องส่งเอง (state คงค่าเดิม)
    if (fEnd()) netpiePublishNode(fbuf);

    time_t now = netpieNow();
    long lastSeen = now ? (long)(now - (millis() - n.lastSeenMs) / 1000) : 0;
    char d[32];
    snprintf(d, sizeof(d), "{\"last_seen\":%ld}", lastSeen);
    sendEvent("node_offline", d, n.id);
  }
}

void nodeMonitorPrint() {
  static const char* names[] = {"online", "offline", "power_off"};
  for (int i = 0; i < MAX_NODES; i++) {
    const Node& n = nodes[i];
    if (!n.id) continue;
    Serial.printf("  node %u: %s state=%u flags=%s0x%02X เห็นล่าสุด %lu วิที่แล้ว แบตต่ำแจ้งแล้ว=%d\n", n.id,
                  names[n.link], n.state, n.flagsKnown ? "" : "?", n.flags, (millis() - n.lastSeenMs) / 1000,
                  n.lowBattSent);
  }
}
