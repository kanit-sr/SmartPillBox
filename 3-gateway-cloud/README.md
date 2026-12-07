# 3. Gateway & Cloud (กล่องยา) — พสิษฐ์


ESP32 DevKit + Reed KY-021 (GPIO13) + DHT11 (GPIO27) + HC-SR04 (Trig 22 / Echo 21) + RGB LED (26/25/33) + Buzzer (GPIO32) + ปุ่ม (GPIO4) + Servo SG90 (GPIO19)

| ไฟล์ | หน้าที่ |
|---|---|
| `config.h` | ขา GPIO, ค่าตั้ง, priority / stack ของ task |
| `secrets.example.h` | ตัวอย่าง Wi-Fi/NETPIE/LINE/root CA (copy เป็น secrets.h) |
| `inputs.*` | ปุ่ม + reed แบบ interrupt (ISR → `btn_queue`) debounce, กดสั้น / ค้าง 3 วิ, ฝาเปิด / ปิดค้าง |
| `sensors.*` | Ultrasonic, DHT11 (ทุก 2 วิ) |
| `indicator.*` | RGB LED + รูปแบบเสียง buzzer |
| `latch.*` | กลอนฝา SG90: ปลดตอนถึงเวลายา, ล็อกเมื่อครบ 30 นาที + ฝาปิด, ปลดฉุกเฉิน (กดค้าง 3 วิ) |
| `pill_schedule.*` | เตือนยา 10/30 นาที, pill_taken/missed, ช่วงเวลามื้อยา (ให้กลอน) |
| `fall_alarm.*` | alarm ล้ม / SOS หลาย node (`box_alarm_nodes`) 0–2 นาที / หลัง 2 นาที / 10 นาที |
| `node_monitor.*` | ตาราง node: `node<n>_*` ตาม `flags`, ขาดการติดต่อ, คืนค่าตอนรีบูต |
| `netpie.*` | Wi-Fi, NTP, MQTT TLS 8883, shadow, event + store-and-forward, คำสั่งจาก dashboard, `LINE_task` |
| `line_notify.*` | LINE Messaging API (push / broadcast) + ข้อความของแต่ละ event |
| `gateway.ino` | สร้าง task + `link_task` / `box_task` |

ไฟล์ทั้งหมดอยู่ใน `gateway/` (folder เดียวกับ .ino) — Arduino IDE จะเปิดเป็น tab ให้เอง

Library ที่ต้องลงเพิ่ม (Library Manager): **PubSubClient** (Nick O'Leary), **ArduinoJson** v7 (Benoit Blanchon)

ตั้งค่า NETPIE + LINE ทีละขั้น: [SETUP-cloud.md](SETUP-cloud.md) · Device Schema: [netpie-device-schema.json](../1-system-architect/docs/netpie-device-schema.json)

## โครง task (FreeRTOS, E1) — state-diagram.md หัวข้อ 0

ทุก task อยู่ core 1 (core 0 ปล่อยให้ Wi-Fi / ESP-NOW) แล้วลบ `loop()` ทิ้ง

| task | priority | stack | ทำอะไร |
|---|---|---|---|
| `link_task` | 4 | 4 KB | packet จากกำไล → ตาราง node, shadow ของ node (1 packet = 1 message), event ของ node, node timeout, ตอบ ACK ทันทีใน `linkLoop()` (mutex `ack_cmd`) |
| `box_task` | 3 | 4 KB | ทุก 20 ms: ปุ่ม / reed จาก ISR, sensor, ตารางยา, fall alarm, กลอน, LED / buzzer, `box_*` |
| `netpie_task` | 2 | 8 KB | MQTT over TLS port 8883, publish shadow (field ของ node + `box_*` ใน message เดียว), event ผ่าน `store_forward`, คำสั่ง, NTP |
| `LINE_task` | 1 | 8 KB | HTTPS LINE ทีละข้อความ (peek → ลบเมื่อส่งสำเร็จ), ช้ากว่า `ts` เกิน 1 นาทีต่อท้าย "(ส่งช้า ...)" |

queue: `rx_queue` (ใน espnow_link), `btn_queue`, `alarm_queue`, `net_queue`, `line_queue`, `cmd_queue` · mutex: `box_snapshot`, `ack_cmd` (ใน espnow_link)

- shadow **ไม่เข้า** `store_forward` (เน็ตหลุดทิ้ง เน็ตกลับส่งค่าปัจจุบัน), packet ซ้ำไม่ publish
- field ของ node ส่งตาม `flags` ของ STATUS ล่าสุด (bit0 hr/spo2, bit1 IMU, bit2 conf) ส่วน `node<n>_state`, `node<n>_online` ส่งเสมอ
- ตอนบูตอ่าน `box_nodes`, `node<n>_state`, `box_alarm_nodes`, `box_schedule` จาก `@shadow/data/get` → ลงทะเบียน node เดิม / กลับเข้า alarm แบบเงียบ
- TLS: ใส่ `NETPIE_CA_CERT` ใน `secrets.h` = ตรวจ server (`setCACert`) เว้นว่าง = `setInsecure()`

### ทดสอบทาง Serial Monitor (115200)

| key | ทำอะไร |
|---|---|
| `p` | เริ่มเตือนยาทันที (กลอนปลด) |
| `f` / `s` / `c` | จำลอง FALL_CONFIRMED / SOS / FALL_CANCELLED จากกำไล #1 ผ่าน `link_task` (ส่ง LINE จริง) |
| `b` | จำลอง STATUS ปกติจากกำไล #1 (ลงทะเบียน `flags` / อัปเดต shadow) |
| `x` | เคลียร์ alarm (เหมือนกดปุ่มสั้น) |
| `u` | ปลดกลอนฉุกเฉิน (เหมือนกดปุ่มค้าง 3 วิ) |
| `t` | บังคับที่เก็บยาร้อนเกิน (storage_warn) |
| `?` | พิมพ์สถานะทุกโมดูล + stack ที่เหลือของแต่ละ task |

เดโมในห้อง: ตั้ง `#define DEMO_FAST 1` ใน `config.h` เวลาที่เป็นนาที (เตือนยา 10/30, alarm 2/10, ที่เก็บยา 10, กลอนปลด 30) จะหดเป็นวินาที

ทดสอบ dashboard ก่อนมีฮาร์ดแวร์: `4-dashboard-testing/tools/mock_box.py` (กล่องจำลอง ส่งเข้า NETPIE ไม่ส่ง LINE)
