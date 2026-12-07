// protocol.h — ข้อตกลงการสื่อสารระหว่างกำไลกับกล่องยา (ESP-NOW)
// เจ้าของ: คณิต | ใช้โดย: sensor_node.ino, gateway.ino, node จำลอง, espnow_link
// spec: 1-system-architect/docs/message-format.md (ESP-NOW) และ netpie-schema.md (node<n>_state)
//
// ชื่อในโค้ดมี prefix ต่างจากชื่อในเอกสาร: PKT_ (ชนิด packet), STATE_ (state ของ node),
// FLAG_ (bit ของ flags), CMD_ (bit ของ cmd) เพราะชื่อสั้นๆ อย่าง STATUS ชนกับ
// `typedef enum {...} STATUS` ใน ROM header ของ ESP32-C3 (rom/ets_sys.h) ที่ Arduino.h include มาเสมอ
// เช่น เอกสารเขียน STATUS → โค้ดใช้ PKT_STATUS
#pragma once
#include <stdint.h>

// ---------- เวอร์ชัน protocol ----------
// 2 = header มี node_id + IMU ใน STATUS / FALL_CONFIRMED / FALL_CANCELLED (2026-11-24)
#define PROTO_VER 2   // กล่องทิ้ง packet ที่ ver ไม่ตรง (บอร์ดที่ยังรัน firmware เก่าจะถูกทิ้ง ไม่อ่านค่าเพี้ยน)

// ---------- ชนิด packet (ค่า type ใน header) ----------
enum MsgType : uint8_t {
  PKT_STATUS         = 1,   // ทุก 60 วิ + ทันทีตอนบูต, ส่งครั้งเดียว
  PKT_FALL_CONFIRMED = 2,   // นับถอยหลัง 15 วิแล้วไม่มีใครกด, ส่งซ้ำจนกว่าจะได้ ACK
  PKT_FALL_CANCELLED = 3,   // กดยกเลิกระหว่างนับถอยหลัง, retry สูงสุด 5 ครั้ง
  PKT_SOS            = 4,   // กดค้าง 3 วิ, ส่งซ้ำจนกว่าจะได้ ACK
  PKT_POWER_OFF      = 5,   // กดค้าง 10 วิ, retry สูงสุด 5 ครั้งแล้ว deep sleep
  PKT_ACK            = 10   // กล่อง → กำไล
};

// ---------- state ของ node (node<n>_state ใน shadow / Feed) ----------
// กล่องสรุปจากชนิด packet ที่ได้รับ (กำไลไม่ได้ส่ง state เอง) ดูกฎเข้า/ออกใน netpie-schema.md
enum NodeState : uint8_t {
  STATE_NORMAL         = 0,  // STATUS
  STATE_FALL_CANCELLED = 1,  // FALL_CANCELLED, กลับตาม packet ถัดไปของ node นั้น
  STATE_FALL_CONFIRMED = 2,  // FALL_CONFIRMED, กลับตาม packet ถัดไปของ node นั้น (สถานะ alarm ดูจาก box_alarm_nodes)
  STATE_SOS            = 3,  // SOS, กลับตาม packet ถัดไปของ node นั้น (สถานะ alarm ดูจาก box_alarm_nodes)
  STATE_POWER_OFF      = 4   // POWER_OFF, กลับเมื่อได้ packet ใดๆ
};

// ---------- node_id ----------
#define NODE_ID_BOX       0     // สงวน: ใช้แทน "กล่องเอง" ใน event (ห้าม node ใช้)
#define NODE_ID_RESERVED  255   // สงวน (ห้าม node ใช้)
#define MAX_NODES         8     // ขนาดตาราง node ในกล่อง (ไม่ใช่ช่วงของ id, id ใช้ได้ 1–254)

// ---------- ค่าคงที่ร่วม (หน่วย ms ทั้งหมด ยกเว้น LOW_BATT_PERCENT) ----------
#define STATUS_INTERVAL   60000UL   // 60 วิ
#define NODE_TIMEOUT      180000UL  // 180 วิ ไม่ได้ packet ใดๆ เกินนี้ = ขาดการติดต่อ (นับแยกต่อ node)
#define LOW_BATT_PERCENT  20        // ไม่ใช้แล้ว (กำไลไม่มีแบต 2026-12-06, คงไว้ไม่ให้พัง lib เก่า)
#define FALL_COUNTDOWN    15000UL   // 15 วิ
#define SOS_HOLD          3000UL    // 3 วิ
#define POWER_OFF_HOLD    10000UL   // 10 วิ
#define ACK_TIMEOUT       200UL     // 200 ms

// ---------- bit ของ flags (ใน STATUS) ----------
// กล่องใช้เลือกว่าจะส่ง field ไหนขึ้น cloud (node จำลองที่ไม่มี sensor ส่ง flags = 0)
#define FLAG_MAX30102_OK  (1 << 0)  // bit0 = MAX30102 ใช้ได้   → node<n>_hr, node<n>_spo2
#define FLAG_MPU6050_OK   (1 << 1)  // bit1 = MPU6050 ใช้ได้    → node<n>_acc_*, node<n>_gyro_*
#define FLAG_MODEL_OK     (1 << 2)  // bit2 = โมเดล AI โหลดได้   → node<n>_conf

// ---------- bit ของ cmd (ใน ACK) ----------
#define CMD_PILL_REMIND   (1 << 0)  // bit0 = สั่นเตือนยา (สั่น 3 ครั้ง)
#define CMD_FALL_CLEARED  (1 << 1)  // bit1 = alarm ล้มถูกเคลียร์แล้ว

// ---------- IMU (MPU6050) ----------
// ส่งเป็น int16 ไม่ใช้ float: struct เล็กและไม่มีปัญหา alignment
#define IMU_ACC_PER_G     1000   // ค่าใน packet เป็น mg      → g    = ค่า / IMU_ACC_PER_G
#define IMU_GYRO_PER_DPS  10     // ค่าใน packet เป็น 0.1 °/s → °/s  = ค่า / IMU_GYRO_PER_DPS
#define IMU_ACC_MAX_G     16     // ช่วงที่รับได้ ±16 g (range สูงสุดของ MPU6050, ตรงกับ schema)
#define IMU_GYRO_MAX_DPS  2000   // ช่วงที่รับได้ ±2000 °/s (ตรงกับ schema)

struct __attribute__((packed)) ImuSample {
  int16_t acc_x, acc_y, acc_z;     // mg
  int16_t gyro_x, gyro_y, gyro_z;  // 0.1 °/s
};

// ---------- packet (packed: ขนาดตรงตาม spec ไม่มี padding) ----------

// Header ร่วม 5 bytes อยู่หน้าทุก packet (espnow_link กรอก ver / type / seq ให้เอง)
struct __attribute__((packed)) PacketHeader {
  uint8_t  ver;      // = PROTO_VER
  uint8_t  type;     // MsgType
  uint8_t  node_id;  // กำไล → กล่อง: id ของผู้ส่ง (1–254) | ACK: id ของ node ปลายทาง
  uint16_t seq;      // เลขลำดับของผู้ส่ง (นับแยกต่อ node)
};

struct __attribute__((packed)) StatusPacket {
  PacketHeader hdr;
  uint8_t   hr;        // bpm, 0 = อ่านไม่ได้
  uint8_t   spo2;      // %, 0 = อ่านไม่ได้
  uint8_t   batt_pct;  // สงวนไว้ ส่ง 0 (ไม่มีแบต 2026-12-06)
  uint16_t  batt_mv;   // สงวนไว้ ส่ง 0 (ไม่มีแบต 2026-12-06)
  uint8_t   flags;     // FLAG_*
  ImuSample imu;       // ค่า ณ ตอนส่ง, ไม่มี MPU6050 ส่ง 0
};

struct __attribute__((packed)) FallConfirmedPacket {
  PacketHeader hdr;
  uint8_t   hr;
  uint8_t   spo2;
  uint8_t   conf;      // ความมั่นใจโมเดล 0–100
  uint32_t  age_ms;    // ล้มมาแล้วกี่ ms (อัปเดตทุกครั้งที่ส่ง)
  uint8_t   batt_pct;
  ImuSample imu;       // ค่าที่จุด peak ของ window ที่โมเดลทายว่าล้ม (เก็บไว้ตั้งแต่ตอน AI ตอบล้ม)
};

struct __attribute__((packed)) FallCancelledPacket {
  PacketHeader hdr;
  uint8_t   conf;      // ไว้ดูว่าโมเดลจับผิดที่ความมั่นใจเท่าไร
  uint32_t  age_ms;
  ImuSample imu;       // ค่าที่จุด peak เหมือน FallConfirmedPacket
};

struct __attribute__((packed)) SosPacket {
  PacketHeader hdr;
  uint8_t  hr;
  uint8_t  spo2;
  uint32_t age_ms;
  uint8_t  batt_pct;
};

struct __attribute__((packed)) PowerOffPacket {
  PacketHeader hdr;
  uint8_t  batt_pct;
};

struct __attribute__((packed)) MotionPacket {
  PacketHeader hdr;
  int16_t  ax, ay, az;  // ความเร่ง หน่วย mg (1000 = 1g)
  int16_t  gx, gy, gz;  // การหมุน หน่วย deg/s
};

struct __attribute__((packed)) AckPacket {
  PacketHeader hdr;   // type = PKT_ACK, node_id = node ปลายทาง, seq = ของกล่องเอง
  uint16_t ack_seq;   // seq ของ packet ที่ตอบ
  uint8_t  ack_type;  // type ของ packet ที่ตอบ
  uint8_t  cmd;       // CMD_*
};

// เช็คขนาดตอน compile (ถ้าใครแก้ struct แล้วขนาดเพี้ยนจะ compile ไม่ผ่าน)
static_assert(sizeof(ImuSample) == 12, "IMU size");
static_assert(sizeof(PacketHeader) == 5, "header must be 5 bytes");
static_assert(sizeof(StatusPacket) == 23, "STATUS size");
static_assert(sizeof(FallConfirmedPacket) == 25, "FALL_CONFIRMED size");
static_assert(sizeof(FallCancelledPacket) == 22, "FALL_CANCELLED size");
static_assert(sizeof(SosPacket) == 12, "SOS size");
static_assert(sizeof(PowerOffPacket) == 6, "POWER_OFF size");
static_assert(sizeof(AckPacket) == 9, "ACK size");
