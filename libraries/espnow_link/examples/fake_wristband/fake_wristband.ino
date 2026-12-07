// กำไลปลอม: ส่ง STATUS ทุก 5 วิ แล้วพิมพ์ผล ACK (เทสคู่กับ fake_box)
// ใส่ MAC ของกล่อง (ดูจาก Serial ของ fake_box) ใน BOX_MAC
#include <WiFi.h>
#include "protocol.h"
#include "espnow_link.h"

uint8_t BOX_MAC[6] = {0x24, 0x6F, 0x28, 0x00, 0x00, 0x00};  // TODO: แก้เป็น MAC กล่องจริง
#define NODE_ID 2  // 1–254, ห้ามซ้ำกับ node อื่น (1 = กำไลจริง)

void setup() {
  Serial.begin(115200);
  WiFi.mode(WIFI_STA);
  if (!linkBegin(BOX_MAC)) Serial.println("ESP-NOW init failed");
}

void loop() {
  StatusPacket p = {};
  p.hdr.node_id = NODE_ID;
  p.hr = 75;
  p.spo2 = 98;
  // batt_pct / batt_mv = 0 ตาม spec 2026-12-06 (ไม่มีแบต)
  p.flags = FLAG_MAX30102_OK | FLAG_MPU6050_OK;
  p.imu.acc_z = 1000;  // 1 g (วางนิ่ง)

  bool ok = linkSend(PKT_STATUS, &p, sizeof(p), 1);  // STATUS ส่งครั้งเดียวตาม spec
  Serial.printf("STATUS seq=%u ack=%s ch=%u\n", p.hdr.seq, ok ? "yes" : "no", linkChannel());
  if (ok && (linkLastCmd() & CMD_PILL_REMIND)) Serial.println("-> สั่นเตือนยา");
  delay(5000);
}
