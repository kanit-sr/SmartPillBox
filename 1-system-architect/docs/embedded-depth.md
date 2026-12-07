# Embedded Engineering Depth (II′) — สรุปของโปรเจกต์

> สรุปไว้อ่านทวนก่อนเดโม / Q&A ว่าแต่ละข้อ (E1–E8 ในข้อ 5 II′ ของ requirement) โปรเจกต์เรามีอะไร อยู่ไฟล์ไหน เดโมยังไง และควรตอบอะไรได้
> ข้อละ 2 คะแนน (1 คะแนนถ้าทำได้บางส่วน / อธิบายไม่ครบ) สูงสุด 5 ข้อ = 10 คะแนน **นับเฉพาะข้อที่เดโมและอธิบายได้จริง**

## ภาพรวม

| ข้อ | เรื่อง | อยู่บอร์ดไหน | สถานะ (2026-12-04) |
|---|---|---|---|
| E4 | Reliable communication | กำไล + กล่อง | ACK / retry เสร็จใน `espnow_link`, store-and-forward ต้องต่อใน gateway |
| E7 | On-device AI | กำไล | ✅ เทสบน XIAO C3 แล้ว |
| E8 | Low-level driver | กำไล | ✅ driver MPU6050 / MAX30102 ระดับ register มีแล้ว |
| E2 | Interrupt-driven I/O | กล่อง | ออกแบบแล้ว รอเขียน gateway |
| E5 | Security | กล่อง | ออกแบบแล้ว รอเขียน gateway (`secrets.h` ไม่เคยถูก commit เช็คแล้ว) |
| E1 | RTOS multitasking | กล่อง | ออกแบบแล้ว (4 task) รอเขียน gateway |

ไม่ทำ: E3 (กำไลใช้ไฟ USB ไม่มีแบตแล้ว และหลับเฉพาะตอนปิดเครื่อง ยังไม่วัดกระแส ได้ไม่เกิน 1 คะแนน), E6 (กำไลใช้ flash 88% ไม่มีที่ทำ OTA, ทำได้แค่กล่อง เก็บไว้เป็นตัวสำรอง)
ทำ 6 ข้อ (เกิน 5) เผื่อข้อใดได้ไม่เต็ม

---

## E4 — Reliable communication

**เกณฑ์**: ACK / retry ระหว่าง node กับ gateway **และ** store-and-forward ตอนเน็ตหรือ cloud ล่ม

**ของเรา**
- `libraries/espnow_link`: ทุก packet มี `seq` (นับแยกต่อ node), กล่องตอบ ACK ที่มี `node_id` + `ack_seq`, กำไลรอ ACK 200 ms
  - FALL_CONFIRMED / SOS ส่งซ้ำจนกว่าจะได้ ACK, FALL_CANCELLED / POWER_OFF retry ≤ 5 ครั้ง, STATUS ส่งครั้งเดียว
  - ไม่ได้ ACK ติดกัน 3 ครั้ง → กำไลไล่ scan Wi-Fi channel 1–13 เอง (กล่องเปลี่ยน channel ตาม router ได้)
  - กล่องกันรับซ้ำด้วย `seq` ต่อ node: packet ซ้ำตอบ ACK แต่ไม่เริ่ม alarm ใหม่และไม่ publish ซ้ำ
- `libraries/store_forward`: คิว event ใน RAM 20 ช่อง × 200 ตัวอักษร เต็มแล้วทิ้งอันเก่าสุด เน็ตกลับมา `sfFlush()` ส่งตามลำดับ (ใช้ใน `netpie_task`)
  - event มี `ts` = เวลาที่เกิดจริง และ `id` กันซ้ำ จึงส่งช้าก็ยังถูก
  - LINE มีคิวของ `LINE_task` เอง ส่งไม่ได้ก็ค้างไว้ส่งใหม่ ต่อท้าย "(ส่งช้า เกิดเมื่อ ...)"
  - shadow **ไม่เข้าคิว** (ส่งตามทีหลังเวลาใน Feed จะผิด) เน็ตกลับมาส่งค่าปัจจุบันแทน
- alarm ที่กล่อง (buzzer / LED / กลอน) ทำงานได้โดยไม่ต้องใช้เน็ต

**เดโม**: ถอด router ระหว่างล้ม → กล่องยัง alarm, เสียบคืน → event + LINE "(ส่งช้า ...)" ตามขึ้นมา / ย้ายกำไลออกนอกระยะแล้วกลับมา → Serial เห็น retry และ ACK

**ควรตอบได้**: ทำไม STATUS ส่งครั้งเดียวแต่ FALL_CONFIRMED ส่งซ้ำไม่จำกัด, กันรับซ้ำยังไง, ทำไม shadow ไม่ store-and-forward, คิวเต็มแล้วเกิดอะไร, ไฟดับคิวหาย (RAM)

---

## E7 — On-device AI

**เกณฑ์**: โมเดล AI รันบน MCU เอง

**ของเรา**: โมเดล fall detection จาก Edge Impulse รันบน XIAO ESP32-C3 (กำไล) ไม่ใช่บน gateway หรือคอม
- input: window 2 วิ = 100 sample × 6 แกน (acc + gyro) ที่ 50 Hz จาก ring buffer
- รันทุก 0.5 วิ ใช้เวลา ~20 ms ต่อครั้ง
- "ล้ม" = p(fall) ≥ 0.6 อย่างน้อย 2 ใน 3 ครั้งล่าสุด (กันทายผิด ~2% ต่อ window)
- ผลใช้ตัดสินใจในระบบ: เข้านับถอยหลัง 15 วิ → FALL_CONFIRMED → alarm + LINE (closed loop ของ M4 ด้วย)
- ตั้ง MPU6050 ±8 g / ±2000 °/s ให้ตรงกับข้อมูลที่ใช้เทรน (FallAllD)
- รายละเอียด: [message-format.md](message-format.md) หัวข้อ "ผล AI", decisions.md แถว 2026-12-04

**เดโม**: เปิด Serial ให้เห็น `[ai] p_fall=... nn=..ms` บนกำไล แล้วทำท่าล้มลงเบาะ

**ควรตอบได้**: input ของโมเดลคืออะไร, ทำไม 0.5 วิ / 2 ใน 3, ทำไมรันบนกำไลไม่ส่ง IMU ดิบไปกล่อง (packet เล็ก ไม่ต้องส่ง 50 Hz ตลอด), flash ใช้ 88%

---

## E8 — Low-level driver

**เกณฑ์**: driver ของ sensor ที่เขียนเองระดับ register / bus (I2C / SPI / UART)

**ของเรา**: ไม่ใช้ library ของ MPU6050 / MAX30102 คุยกับชิปผ่าน I2C ทีละ register เอง
- `2-sensor-node/sensor_node/imu.cpp` (MPU6050, address 0x68)

  | register | ที่อยู่ | ค่า | ความหมาย |
  |---|---|---|---|
  | PWR_MGMT_1 | 0x6B | 0x80 → 0x01 | รีเซ็ต แล้วปลุก + ใช้ clock จาก gyro X |
  | CONFIG | 0x1A | 0x04 | DLPF ~21 Hz กัน aliasing |
  | SMPLRT_DIV | 0x19 | 19 | 1 kHz / (1+19) = 50 Hz |
  | GYRO_CONFIG | 0x1B | 0x18 | ±2000 °/s (16.4 LSB per °/s) |
  | ACCEL_CONFIG | 0x1C | 0x10 | ±8 g (4096 LSB per g) |

  อ่าน 14 bytes ต่อกันจาก 0x3B: acc xyz, อุณหภูมิ, gyro xyz ค่าละ 2 bytes (big-endian) → int16 → หาร LSB
- `2-sensor-node/sensor_node/pulse.cpp` (MAX30102, address 0x57) ระดับ register เหมือนกัน

**เดโม**: เปิดโค้ด `imu_begin()` อธิบายทีละบรรทัด + Serial ค่า acc ~1 g ตอนวางนิ่ง

**ควรตอบได้**: register แต่ละตัวทำอะไร, ทำไม ±8 g ไม่ใช่ ±2 / ±16 g, ทำไมต้อง DLPF, แปลง raw เป็น g ยังไง, I2C write / repeated start ตอนอ่าน (`endTransmission(false)`)

---

## E2 — Interrupt-driven I/O (กล่อง)

**เกณฑ์**: input อย่างน้อย 1 ตัวใช้ ISR และประมวลผลทีหลัง (ไม่ busy polling)

**ของเรา**: **ปุ่มกล่อง (GPIO4)** และ **reed switch ฝา (GPIO13)** ใช้ interrupt แบบ `CHANGE` (ต่อลง GND + pull-up ภายใน)
- ISR สั้นที่สุด: จด `millis()` + สถานะขา แล้ว `xQueueSendFromISR` เข้า `btn_queue` (ห้าม `delay`, `Serial`, Wi-Fi)
- `box_task` ดึงจาก queue ไปทำ (deferred processing)
  - debounce: ทิ้งการเปลี่ยนที่ห่างจากครั้งที่รับล่าสุด < 30 ms
  - ปุ่ม: ตัดสินตอนปล่อย กด < 3 วิ = เคลียร์ alarm / mute, ≥ 3 วิ = ปลดกลอนฉุกเฉิน (ครบ 3 วิ buzzer ดัง 1 ที)
  - reed: นับฝาเปิดค้าง > 2 วิ (`pill_taken`) และฝาปิดครบ 5 วิ (ล็อกกลอนกลับ)

**เดโม**: กดปุ่ม / เปิดฝา แล้ว Serial แสดง event จาก ISR กับผลตัดสินจาก `box_task`

**ควรตอบได้**: ISR คืออะไร, ทำไม ISR ต้องสั้น, ปุ่มเด้งคืออะไรและกรองที่ไหน, ทำไมตัดสินตอนปล่อยปุ่ม, `IRAM_ATTR` คืออะไร (ให้ ISR อยู่ใน RAM เรียกได้เร็วแม้ flash ไม่ว่าง)

---

## E5 — Security (กล่อง)

**เกณฑ์**: เชื่อม cloud แบบเข้ารหัสและยืนยันตัวตน (เช่น MQTT over TLS + credentials) และไม่มี secret ใน repo

**ของเรา**
- MQTT ต่อ `mqtt.netpie.io` **port 8883 (mqtts)** ด้วย `WiFiClientSecure` แทน 1883 (เทสจริงแล้ว 1884 time out แต่ 8883 ใช้งานได้)
  - ยืนยันตัวตน: Client ID + Token ของ device (Username = Token)
  - ตรวจ certificate ของ server ด้วย root CA (`setCACert`) เอกสาร NETPIE ไม่ได้ให้ CA ต้องดึงเองจาก server แล้วใส่ใน `secrets.h` / `config.h` ถ้าทำไม่ทันใช้ `setInsecure()` ได้ (ยังเข้ารหัส แต่ไม่ตรวจว่า server จริง อธิบายได้ว่าเป็นข้อจำกัด อาจได้ 1 คะแนน)
- LINE: HTTPS (`api.line.me`) + Channel access token อยู่แล้ว
- secret อยู่ใน `secrets.h` ซึ่งอยู่ใน `.gitignore` (`**/secrets.h`) มีแค่ `secrets.example.h` ใน git
  - เช็คแล้ว (2026-12-04): `git log --all` ไม่เคยมี `secrets.h` และไม่เจอ token / password จริงในประวัติ

**เดโม**: ชี้ให้ดูว่าต่อ port 8883 + `WiFiClientSecure`, เปิด `.gitignore` และ `secrets.example.h`

**ควรตอบได้**: TLS ป้องกันอะไร (ดักฟัง / ปลอม server), Token ใช้ทำอะไร, ทำไมไม่ commit `secrets.h`, `setInsecure` ต่างจาก `setCACert` ยังไง, ลิงก์ ESP-NOW ระหว่างกำไลกับกล่องไม่เข้ารหัส (เกณฑ์บอกว่าไม่บังคับ)

---

## E1 — RTOS multitasking (กล่อง)

**เกณฑ์**: FreeRTOS ≥ 3 task, priority มีเหตุผล, คุยกันผ่าน queue / semaphore / event group

**ของเรา**: gateway แบ่งเป็น 4 task (โครงเต็มใน [state-diagram.md](state-diagram.md) หัวข้อ "0. โครง task ของกล่อง")

| task | priority | stack | ทำอะไร |
|---|---|---|---|
| `link_task` | 4 (สูงสุด) | 4 KB | ดึง packet จาก `rx_queue`, กันซ้ำ, ตาราง node, **ตอบ ACK ทันที**, จับ node timeout |
| `box_task` | 3 | 4 KB | ปุ่ม / reed (จาก ISR), DHT11, ultrasonic, ตารางยา, fall alarm, กลอน servo, LED / buzzer |
| `netpie_task` | 2 | 8 KB | MQTT over TLS: publish shadow / event, รับคำสั่ง, `store_forward`, NTP |
| `LINE_task` | 1 | 8 KB | HTTPS ส่ง LINE ทีละข้อความ ส่งไม่ได้ค้างไว้ส่งใหม่ |

เหตุผลของ priority: กำไลรอ ACK แค่ 200 ms จึงสูงสุด / alarm ที่กล่องต้องตรงเวลาแม้เน็ตหลุด / MQTT ช้าได้ / LINE ช้าที่สุด (HTTPS 1–2 วิต่อข้อความ) แยกจาก MQTT เพื่อไม่ให้ส่ง LINE ไปบล็อก publish

ช่องทางสื่อสาร: queue 6 ตัว (`rx_queue`, `btn_queue`, `alarm_queue`, `net_queue`, `line_queue`, `cmd_queue` ดูตารางใน state-diagram.md) + mutex 2 ตัว (ภาพสถานะกล่องที่ `netpie_task` อ่าน, bit คำสั่งที่จะฝากไปกับ ACK)

**เดโม**: ส่ง LINE (ช้า) ระหว่างกดล้มบนกำไล → Serial เห็น `link_task` ตอบ ACK ทันทีโดยไม่รอ LINE / พิมพ์ `uxTaskGetStackHighWaterMark` ของแต่ละ task ให้เห็นว่า stack พอ

**ควรตอบได้**: ทำไมแบ่ง task แทน `loop()` เดียว, ทำไม priority เรียงแบบนี้, queue กับ mutex ต่างกันยังไง, ทำไม `netpie_task` / `LINE_task` stack ใหญ่ (TLS), callback ESP-NOW ทำอะไรได้บ้าง
