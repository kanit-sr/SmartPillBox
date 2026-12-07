// กำไลจำลอง Node 2: ESP32 Dev Module ส่ง STATUS ทุก 5 วิ แล้วพิมพ์ผล ACK
// ใช้กับ gateway จริงหรือ fake_box; BOX_MAC ต้องตรงกับ Wi-Fi STA MAC ของกล่อง
#include <Arduino.h>
#include <WiFi.h>
#include "protocol.h"
#include "espnow_link.h"

const uint8_t BOX_MAC[6] = {0xA4, 0xF0, 0x0F, 0x65, 0x80, 0x6C};
#define NODE_ID 2  // 1–254, ห้ามซ้ำกับ node อื่น (1 = กำไลจริง)
// 0 = ไม่มีเซนเซอร์ (T20); 1 = ส่ง HR/SpO2/IMU สมมติสำหรับทดสอบ dashboard
#define SIMULATE_SENSORS 0

static bool link_ready = false;

void setup() {
  Serial.begin(115200);
  delay(500);
  WiFi.mode(WIFI_STA);
  Serial.printf("\n== fake_wristband (node %u, simulated sensors=%u) ==\n", NODE_ID, SIMULATE_SENSORS);
  Serial.printf("Node MAC: %s\n", WiFi.macAddress().c_str());
  Serial.printf("Box MAC: %02X:%02X:%02X:%02X:%02X:%02X\n",
                BOX_MAC[0], BOX_MAC[1], BOX_MAC[2], BOX_MAC[3], BOX_MAC[4], BOX_MAC[5]);
  link_ready = linkBegin(BOX_MAC);
  if (!link_ready) Serial.println("ESP-NOW init failed; reset board to retry");
}

void loop() {
  if (!link_ready) {
    delay(1000);
    return;
  }
  while (Serial.available()) {
    char command = Serial.read();

    if (command == 's') {
      SosPacket alarm = {};
      alarm.hdr.node_id = NODE_ID;

      bool ok = linkSend(PKT_SOS, &alarm, sizeof(alarm), 3);

      Serial.printf("SOS node=%u seq=%u ack=%s\n",
                    alarm.hdr.node_id,
                    alarm.hdr.seq,
                    ok ? "yes" : "no");
    }
  }
  StatusPacket p = {};
  p.hdr.node_id = NODE_ID;
#if SIMULATE_SENSORS
  p.hr = 75;
  p.spo2 = 98;
  p.flags = FLAG_MAX30102_OK | FLAG_MPU6050_OK;
  p.imu.acc_z = 1000;  // 1 g (วางนิ่ง)
#endif
  // ไม่มีเซนเซอร์: flags / hr / spo2 / imu = 0; batt_pct / batt_mv = 0 เสมอ

  bool ok = linkSend(PKT_STATUS, &p, sizeof(p), 1);  // STATUS ส่งครั้งเดียวตาม spec
  Serial.printf("STATUS node=%u seq=%u flags=0x%02X ack=%s ch=%u\n",
                p.hdr.node_id, p.hdr.seq, p.flags, ok ? "yes" : "no", linkChannel());
  if (ok && (linkLastCmd() & CMD_PILL_REMIND)) Serial.println("-> CMD_PILL_REMIND received (simulated vibration)");
  if (ok && (linkLastCmd() & CMD_FALL_CLEARED)) Serial.println("-> CMD_FALL_CLEARED received");
  delay(5000);
}
