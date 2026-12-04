// กล่องปลอม: รับ packet จากกำไล พิมพ์ออก Serial และตอบ ACK อัตโนมัติ
// พิมพ์ 'p' ใน Serial Monitor = ใส่คำสั่งสั่นเตือนยาไปกับ ACK ถัดไป
#include <WiFi.h>
#include "protocol.h"
#include "espnow_link.h"

void onPacket(uint8_t type, const uint8_t* data, int len, bool isDup) {
  const PacketHeader* h = (const PacketHeader*)data;
  if (type == PKT_STATUS) {
    const StatusPacket* s = (const StatusPacket*)data;
    Serial.printf("node=%u STATUS seq=%u hr=%u spo2=%u batt=%u%% flags=0x%02X acc=%d,%d,%dmg %s\n",
                  h->node_id, s->hdr.seq, s->hr, s->spo2, s->batt_pct, s->flags,
                  s->imu.acc_x, s->imu.acc_y, s->imu.acc_z, isDup ? "(dup)" : "");
  } else {
    Serial.printf("node=%u type=%u len=%d %s\n", h->node_id, type, len, isDup ? "(dup)" : "");
  }
}

void setup() {
  Serial.begin(115200);
  WiFi.mode(WIFI_STA);
  Serial.print("Box MAC: ");
  Serial.println(WiFi.macAddress());
  linkBegin(nullptr);
  linkOnReceive(onPacket);
}

void loop() {
  linkLoop();
  if (Serial.available() && Serial.read() == 'p') linkSetAckCmd(CMD_PILL_REMIND);
}
