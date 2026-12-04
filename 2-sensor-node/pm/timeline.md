# Timeline

งานที่เหลือหลัง protocol v2 + spec 2026-12-04 (สถานะอัปเดต 2026-12-04)

| งาน | คนรับผิดชอบ | สถานะ |
|---|---|---|
| protocol v2 (`node_id`, IMU) + spec NETPIE / state diagram | คณิต | ✅ merge แล้ว |
| กำไล: firmware v2, AI บน C3, driver MPU6050 / MAX30102 | ชวิศ | ✅ |
| กำไล: แก้ ACK หลายคำสั่ง, `conf` / IMU peak จาก window ที่ p(fall) สูงสุด, STATUS ทันทีตอนบูต | ชวิศ | แก้โค้ดแล้ว รอเทสบนบอร์ด |
| gateway: ชื่อ `PKT_*` / field `node<n>_*` / `box_*` ตาม schema | พสิษฐ์ | แก้โค้ดแล้ว รอ compile + เทส |
| gateway: shadow 1 packet = 1 message, `node<n>_state`, IMU / conf ตาม `flags` | พสิษฐ์ | แก้โค้ดแล้ว รอเทส |
| gateway: `box_alarm_nodes` หลาย node + คืนค่าตอนรีบูต | พสิษฐ์ | แก้โค้ดแล้ว รอเทส |
| gateway: กลอน SG90 + กดปุ่มค้าง 3 วิ + `box_locked` (M2) | พสิษฐ์ | แก้โค้ดแล้ว รอต่อ servo (GPIO13) + เทส |
| gateway: 4 FreeRTOS task (E1), ISR ปุ่ม / reed (E2), MQTT TLS 1884 (E5) | พสิษฐ์ | แก้โค้ดแล้ว รอเทส + เช็ค stack ด้วยคำสั่ง `?` |
| gateway: ใส่ root CA ของ NETPIE ใน `secrets.h` (E5 เต็ม 2 คะแนน) | พสิษฐ์ | ยังไม่ทำ |
| `espnow_link`: `pendingCmd` แยกต่อ node + mutex `ack_cmd` | คณิต | ยังไม่ทำ (ตอนนี้คำสั่งไปกับ ACK ของ node ไหนก็ได้ที่ส่งมาก่อน) |
| dashboard: widget ตามชื่อ field ใหม่ + `box_locked` + `box_alarm_nodes` | Pakorn | ต้องเช็คกับชื่อ field ใหม่ |
| ทดสอบรวม T01–T10 + เก็บหลักฐาน | Pakorn | ยังไม่ทำ |
