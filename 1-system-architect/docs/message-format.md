# Message Format (ESP-NOW)

> spec ที่ System Architect กำหนด ทุกคนเขียนโค้ดตามนี้ ส่วน NETPIE และ LINE อยู่ใน [netpie-schema.md](netpie-schema.md)

```
กำไล ──(1) ESP-NOW──► กล่องยา ──(3) MQTT──► NETPIE ──► Dashboard
     ◄──(2) ACK──────        ◄──(4) MQTT───
                              └──(5) HTTPS──► LINE
```

## 1. กำไล → กล่องยา (ESP-NOW)

### Header ร่วม (ทุก packet, 5 bytes)

| field | ชนิด | ความหมาย |
|---|---|---|
| `ver` | uint8 | เวอร์ชัน protocol (ปัจจุบัน = 2, `PROTO_VER`) กล่องทิ้ง packet ที่เวอร์ชันไม่ตรง |
| `type` | uint8 | ชนิด packet (ตารางล่าง) |
| `node_id` | uint8 | หมายเลขกำไล 1–254 ตั้งเองใน config ของแต่ละ node กล่องใช้แยกว่า packet มาจากเครื่องไหน (0 = สงวนไว้แทน "กล่องเอง" ใน event, 255 = สงวนไว้) |
| `seq` | uint16 | เลขลำดับของผู้ส่ง (นับแยกต่อ node) เพิ่มทีละ 1 ใช้จับคู่ ACK และกันการรับซ้ำ |

**Node ID (สำหรับ Scalability)**

ไม่จำกัดว่าต้องเป็นเลขไหน ตั้งเลขอะไรก็ได้ที่ไม่ซ้ำกัน ตัวอย่างที่ใช้เดโม:

| node_id | อุปกรณ์ |
|---|---|
| 1 | กำไลจริง (XIAO C3) |
| 2, 3, ... | node จำลอง (ESP32 บอร์ดจำลอง ส่งผ่าน ESP-NOW เส้นทางเดียวกับกำไลจริง) เพิ่มกี่ตัวก็ได้ |

- แยก node ด้วย `node_id` ใน header ไม่ใช้ MAC เพราะบอร์ดจำลองตัวเดียวเล่นได้หลาย node (MAC เดียวกัน) และ dashboard ต้องรู้ว่าเป็น node ไหน
- กล่องไม่ต้องจำ MAC: ตอบ ACK ไปที่ MAC ผู้ส่งที่ได้จาก callback ตอนรับ packet และคำสั่งทุกอย่างฝากไปกับ ACK (กล่องไม่เริ่มส่งหา node เอง)
- เจอ `node_id` ใหม่ที่ไม่เคยเห็น → กล่องลงทะเบียนเองอัตโนมัติ (ไม่ต้องแก้โค้ดกล่องเมื่อเพิ่ม node)
- ตาราง node เต็ม (`MAX_NODES` ช่อง) → ทิ้ง packet ของ node ใหม่และ log ไว้, `node_id` เป็น 0 หรือ 255 → ทิ้ง
- ห้ามมี 2 node ใช้ `node_id` ซ้ำกัน (กล่องจะเห็นเป็นเครื่องเดียว)

### ชนิด packet

| type | ค่า | ส่งเมื่อ | ต้องได้ ACK? |
|---|---|---|---|
| STATUS | 1 | ทุก 60 วิ และ**ทันทีตอนบูต** (กล่องต้องรู้ `flags` ของ node ก่อน packet อื่น) | ส่งครั้งเดียว (ACK ใช้ส่งคำสั่งเตือนยากลับ) |
| FALL_CONFIRMED | 2 | นับถอยหลัง 15 วิแล้วไม่มีใครกด | ส่งซ้ำจนกว่าจะได้ ACK |
| FALL_CANCELLED | 3 | กดยกเลิกระหว่างนับถอยหลัง | retry สูงสุด 5 ครั้ง |
| SOS | 4 | กดค้าง 3 วิ | ส่งซ้ำจนกว่าจะได้ ACK |
| POWER_OFF | 5 | กดค้าง 10 วิ | retry สูงสุด 5 ครั้ง แล้วเข้า deep sleep เลย |
| MOTION | 6 | เดโม/ดีบักเท่านั้น (ค่าดิบ MPU6050) | ส่งครั้งเดียว ไม่ retry |
| ACK | 10 | กล่อง → กำไล | — |

### Payload

| type | field | ชนิด | หมายเหตุ |
|---|---|---|---|
| STATUS | `hr` | uint8 | ชีพจร bpm, 0 = อ่านไม่ได้ |
| | `spo2` | uint8 | %, 0 = อ่านไม่ได้ |
| | `batt_pct` | uint8 | **สงวนไว้ ส่ง 0** (กำไลไม่มีแบต ดูหมายเหตุใต้ตาราง) |
| | `batt_mv` | uint16 | **สงวนไว้ ส่ง 0** |
| | `flags` | uint8 | bit0 = MAX30102 ใช้ได้, bit1 = MPU6050 ใช้ได้, bit2 = โมเดล AI โหลดได้ (node จำลองที่ไม่มี sensor ส่ง 0) |
| | `imu` | int16 ×6 | ค่า IMU **ณ ตอนส่ง** (รูปแบบในหัวข้อ IMU ด้านล่าง) ไม่มี MPU6050 ให้ส่ง 0 |
| FALL_CONFIRMED | `hr`, `spo2` | uint8 ×2 | อ่านทันทีหลังยืนยันล้ม |
| | `conf` | uint8 | ความมั่นใจของโมเดล 0–100 = p(fall) สูงสุด × 100 ในกลุ่ม window ที่โหวตล้มของเหตุการณ์นี้ (ดูหัวข้อ "ผล AI") |
| | `age_ms` | uint32 | ล้มมาแล้วกี่ ms (นับตอนส่งแต่ละรอบ) |
| | `batt_pct` | uint8 | สงวนไว้ ส่ง 0 |
| | `imu` | int16 ×6 | ค่า IMU **ที่จุด peak** (sample ที่ \|a\| สูงสุด) ของ window เดียวกับที่ให้ `conf` (ค่าตอนเกิดเหตุ ไม่ใช่ตอนส่ง) |
| FALL_CANCELLED | `conf` | uint8 | ไว้ดูว่าโมเดลจับผิดที่ความมั่นใจเท่าไร |
| | `age_ms` | uint32 | |
| | `imu` | int16 ×6 | เหมือน FALL_CONFIRMED (ค่าที่จุด peak ตอนโมเดลทายว่าล้ม) ไว้ดูว่าท่าไหนที่โมเดลจับผิด |
| SOS | `hr`, `spo2`, `age_ms`, `batt_pct` | | เหมือน FALL_CONFIRMED แต่ไม่มี `conf` (`batt_pct` ส่ง 0) |
| POWER_OFF | `batt_pct` | uint8 | สงวนไว้ ส่ง 0 · กล่องจะไม่แจ้ง "ขาดการติดต่อ" หลังได้ packet นี้ |
| MOTION | `ax`, `ay`, `az` | int16 ×3 | ความเร่ง mg (1000 = 1g) |
| | `gx`, `gy`, `gz` | int16 ×3 | การหมุน deg/s |

**ไม่มีแบต (2026-12-06)**: กำไลใช้ไฟ USB ไม่ได้ต่อแบตแล้ว จึงวัดแบตไม่ได้ `batt_pct` / `batt_mv` ยังอยู่ใน struct (ไม่เปลี่ยน `PROTO_VER` / ขนาด packet) แต่ส่ง 0 เสมอ (`BATT_ENABLED 0` ใน config ของกำไล) กล่อง**ไม่อ่าน**ค่านี้และไม่ส่ง `low_battery`

กำไลเก็บ `imu` ที่จุด peak ไว้ตั้งแต่ตอน AI ตอบล้ม แล้วใส่ใน FALL_CONFIRMED หรือ FALL_CANCELLED ที่ตามมา ช่วงนับถอยหลังไม่ส่งอะไร

ขนาดใหญ่สุดประมาณ 25 bytes (FALL_CONFIRMED, ESP-NOW รับได้ 250)

### IMU (MPU6050)

`imu` = 6 ค่าเรียงตามนี้ ส่งเป็น int16 (ไม่ส่ง float เพื่อให้ struct เล็กและไม่มีปัญหา alignment)

| ลำดับ | ค่า | หน่วยใน packet | กล่องแปลงเป็น (ส่งขึ้น shadow) |
|---|---|---|---|
| 0–2 | `acc_x`, `acc_y`, `acc_z` | mg (1/1000 g) | g = ค่า / 1000 |
| 3–5 | `gyro_x`, `gyro_y`, `gyro_z` | 0.1 °/s | °/s = ค่า / 10 |

ช่วงที่รับได้: acc ±16 g, gyro ±2000 °/s (ตรงกับ range สูงสุดของ MPU6050 และไม่ล้น int16)

> **±16 g คือช่วงของ packet / schema ไม่ใช่ค่าที่ตั้งเซนเซอร์** MPU6050 บนกำไลต้องตั้งเป็น **accel ±8 g, gyro ±2000 °/s, DLPF ~21 Hz** ให้ตรงกับข้อมูลที่ใช้เทรนโมเดล (FallAllD, LSM9DS1 ±8 g) ห้ามใช้ค่าเริ่มต้น ±2 g (ค่าตอนล้มถูกตัดหมด) และไม่ตั้ง ±16 g (ความละเอียดและจุดที่ค่าถูกตัดจะต่างจากตอนเทรน)

แปลงจากค่าที่กำไลใช้ (float g, °/s) เป็นค่าใน packet: `acc = round(g × IMU_ACC_PER_G)`, `gyro = round(°/s × IMU_GYRO_PER_DPS)` แล้ว clamp ให้อยู่ใน ±`IMU_ACC_MAX_G` / ±`IMU_GYRO_MAX_DPS` ก่อนใส่ `ImuSample`

### ผล AI (fall detection บนกำไล)

นิยามของ "AI ตอบล้ม" ใน [state-diagram.md](state-diagram.md) และที่มาของ `conf` / `imu` ใน FALL_CONFIRMED / FALL_CANCELLED

| เรื่อง | ค่า |
|---|---|
| input ของโมเดล | window 2 วิ = 100 sample × 6 แกน ที่ 50 Hz เรียงเก่า→ใหม่, ลำดับ accX, accY, accZ (g), gyrX, gyrY, gyrZ (°/s) เป็น float |
| รันโมเดล | ทุก 0.5 วิ (เท่ากับ window increase ตอนเทรน) เฉพาะ state NORMAL |
| โหวตล้ม 1 ครั้ง | p(fall) ≥ 0.6 |
| AI ตอบล้ม | โหวตล้ม ≥ 2 ใน 3 ครั้งล่าสุด (~1.5 วิ) → เข้า FALL_COUNTDOWN แล้วล้างผลโหวต (เหตุการณ์เดียวไม่ยืนยันซ้ำ) |
| `conf` | p(fall) สูงสุดในกลุ่ม window ที่โหวตล้มของเหตุการณ์นี้ × 100 ปัดเป็นจำนวนเต็ม |
| `imu` (peak) | sample ที่ขนาด \|a\| = √(ax²+ay²+az²) สูงสุด ใน window เดียวกับที่ให้ `conf` |
| `flags` bit2 | ตั้งเมื่อกำไลรันโมเดลได้สำเร็จตอนบูต (ไม่ใช่แค่ลิงก์ library ผ่าน) |

ถ้าเทรนโมเดลใหม่แล้ว input (จำนวน sample / แกน / ความถี่) เปลี่ยน ต้องแก้ตารางนี้และ ring buffer ฝั่งกำไลพร้อมกัน ส่วนเกณฑ์ 0.6 และ 2 ใน 3 ปรับได้ใน `config.h` ของกำไลโดยไม่กระทบ format

### กล่องเลือก field ที่ส่งขึ้น cloud ตาม `flags`

กล่อง**ไม่ hardcode** ว่า node ไหนเป็นกำไลจริง แต่ดูจาก `flags` ของ STATUS ล่าสุดของ node นั้น (จำแยกต่อ `node_id`)

| flags | กล่องส่งขึ้น shadow |
|---|---|
| bit0 = 1 | `node<n>_hr`, `node<n>_spo2` |
| bit1 = 1 | `node<n>_acc_*`, `node<n>_gyro_*` |
| bit2 = 1 | `node<n>_conf` |
| ทุก node เสมอ | `node<n>_state`, `node<n>_online` |

node จำลองส่ง `flags` = 0 จึงขึ้นไปแค่ `node<n>_state` กับ `node<n>_online` ส่วน packet ของ node จำลองยังเป็น struct เดียวกัน (ใส่ 0 ในช่องที่ไม่มี sensor)

> schema ของ NETPIE เป็น `additionalProperties: false` และประกาศ field sensor ไว้ให้ node 1 เท่านั้น ถ้า node อื่นตั้ง bit เหล่านี้ ต้องเพิ่ม field ใน [netpie-device-schema.json](netpie-device-schema.json) ก่อน ไม่งั้น field ที่ไม่ได้ประกาศจะไม่เข้า shadow

---

## 2. กล่องยา → กำไล (ACK)

| field | ชนิด | ความหมาย |
|---|---|---|
| header | 5 bytes | `type` = ACK, `node_id` = node **ปลายทาง** ที่ ACK นี้ตอบ, `seq` = ของกล่องเอง |
| `ack_seq` | uint16 | seq ของ packet ที่ตอบ |
| `ack_type` | uint8 | type ของ packet ที่ตอบ |
| `cmd` | uint8 | bit0 = **สั่นเตือนยา** (สั่น 3 ครั้ง), bit1 = alarm ล้มถูกเคลียร์แล้ว |

**กฎ**
- กล่องตอบ ACK ทุก packet แม้เป็น packet ซ้ำ แต่ถ้า `seq` ซ้ำกับครั้งก่อน**ของ node เดียวกัน** จะไม่เริ่ม alarm ใหม่และไม่ publish shadow (กันจุดซ้ำใน Feed ดู netpie-schema.md หัวข้อ "1 packet = 1 message")
- กล่องเก็บ `last_seq` (กันรับซ้ำ), `last_seen` (จับขาดการติดต่อ), และสถานะ online/power_off แยกต่อ `node_id`
- ผู้รับ ACK ต้องเช็ค `node_id` ใน ACK ว่าตรงกับตัวเอง (บอร์ดจำลองที่เล่นหลาย node ได้ ACK กลับ MAC เดียวกัน)
- คำสั่งเตือนยา (`cmd` bit0) ส่งให้ทุก node, alarm ล้มถูกเคลียร์ (bit1) ส่งให้ node ที่เกิดเหตุ
- เตือนยาไปถึงกำไลผ่าน ACK ของ STATUS จึงช้าได้สูงสุด ~60 วิ (ยอมรับได้ เพราะกล่องเตือนเองทันที)
- กำไลรอ ACK ~200 ms ถ้าไม่ได้ ACK ติดกันหลายรอบ แปลว่ากล่องอาจเปลี่ยน Wi-Fi channel → กำไลไล่ scan channel 1–13 (ทำใน `espnow_link`)

**รับ packet จากหลาย node**
- ESP-NOW ส่งได้ทีละ frame บนอากาศ (ชนกันก็ retry ระดับ hardware) และ callback ฝั่งกล่องถูกเรียกทีละ packet จึงไม่มีการรับ "พร้อมกัน" จริง
- callback รับ ESP-NOW รันใน Wi-Fi task **ห้าม** publish MQTT / ยิง LINE / `delay` ใน callback ให้ copy packet + MAC ผู้ส่งลง FreeRTOS queue อย่างเดียว แล้วให้ `link_task` ดึงออกมาทีละอัน: อัปเดตตาราง node → ตอบ ACK → ส่งต่อให้ `netpie_task` publish shadow (ข้ามขั้น publish ถ้าเป็น packet ซ้ำ) โครง task ทั้งหมดอยู่ใน state-diagram.md หัวข้อ "0. โครง task ของกล่อง"

### ชื่อในโค้ด (`libraries/protocol/protocol.h`)

ชื่อในโค้ดมี prefix ต่างจากชื่อในเอกสาร เพราะ `STATUS` ชนกับ `typedef enum {...} STATUS` ใน ROM header ของ ESP32-C3 (`rom/ets_sys.h`) ที่ `Arduino.h` include มาเสมอ (compile ไม่ผ่าน)

| ในเอกสาร | ในโค้ด |
|---|---|
| ชนิด packet `STATUS`, `FALL_CONFIRMED`, ..., `ACK` | `PKT_STATUS`, `PKT_FALL_CONFIRMED`, ..., `PKT_ACK` |
| state `normal`, `fall_cancelled`, ... (netpie-schema.md) | `STATE_NORMAL`, `STATE_FALL_CANCELLED`, ... |
| bit ของ `flags` / `cmd` | `FLAG_*` / `CMD_*` |

`PROTO_VER` = 2 (header มี `node_id` + IMU) ขนาด packet: header 5, STATUS 23, FALL_CONFIRMED 25, FALL_CANCELLED 22, SOS 12, POWER_OFF 6, ACK 9 bytes (เช็คด้วย `static_assert` ตอน compile)

### ค่าคงที่ร่วม (`protocol.h`)

| ชื่อ | ค่า |
|---|---|
| STATUS_INTERVAL | 60 วิ |
| NODE_TIMEOUT | 180 วิ (ไม่ได้ packet ใดๆ เกินนี้ = ขาดการติดต่อ, นับแยกต่อ node) |
| MAX_NODES | 8 (ขนาด array คงที่ของตาราง node ในกล่อง ใช้แทน malloc กัน memory fragmentation ไม่ใช่ช่วงของ id ข้อมูลต่อ node ~20–30 bytes จึงเพิ่มได้อีกมาก) |
| LOW_BATT_PERCENT | 20 (ไม่ใช้แล้ว กำไลไม่มีแบต ยังอยู่ใน `protocol.h` เพื่อไม่ต้องแก้ library) |
| FALL_COUNTDOWN | 15 วิ |
| SOS_HOLD / POWER_OFF_HOLD | 3 วิ / 10 วิ |
| ACK_TIMEOUT | 200 ms |

---

## แต่ละคนต้องทำตามนี้

- **sky (กำไล)**: ตั้ง `node_id` = 1 ใน config (บอร์ดจำลองตั้งเลขอื่นเองได้), ส่ง packet ในหัวข้อกำไล → กล่องยา ผ่าน `espnow_link` เท่านั้น ห้ามประกาศ struct เอง (ใช้จาก `protocol.h`), ส่ง STATUS ทันทีตอนบูต, อ่าน SpO2 ไม่ได้ให้ส่ง 0, ตั้ง MPU6050 ±8 g / ±2000 °/s, `conf` และ IMU ที่จุด peak ตามหัวข้อ "ผล AI" แล้วใส่ใน FALL_CONFIRMED / FALL_CANCELLED, IMU แปลงเป็น mg / 0.1 °/s ตามหัวข้อ IMU, สั่นเตือนยาเมื่อ ACK มี bit0 ของ `cmd`
- **node จำลอง (ESP32 devkit ตัวเดียว)**: ใช้ struct จาก `protocol.h` เหมือนกำไล, ส่ง `flags` = 0 และ 0 ในช่อง sensor, สลับ `node_id` 2 / 3 ใน header เพื่อเล่นหลาย node, ใช้ปุ่มบนบอร์ดจำลองล้ม / SOS ของแต่ละ node (ส่ง FALL_CONFIRMED / FALL_CANCELLED / SOS เหมือนกำไล)
- **ize (กล่องยา)**: แบ่งโค้ดเป็น 4 FreeRTOS task + ISR ปุ่ม / reed ตาม state-diagram.md หัวข้อ 0 (E1, E2), MQTT ต่อ port 1884 ด้วย `WiFiClientSecure` (E5), รับ packet ผ่าน FreeRTOS queue ตามหัวข้อ "รับ packet จากหลาย node" และตอบ ACK ตามหัวข้อ ACK, เก็บสถานะ + `flags` แยกต่อ `node_id`, อัปเดต shadow (ตามกฎใน netpie-schema.md) และส่ง event ตาม netpie-schema.md, ชื่อ field ใช้ `#define` ชุดเดียวตาม schema (schema เป็น `additionalProperties: false` ชื่อผิดค่าจะหาย), รับคำสั่งตาม netpie-schema.md, ส่ง LINE ตามข้อความใน netpie-schema.md, ตารางยาเป็น "HH:MM" หลายมื้อต่อวัน, event ทุกตัวผ่าน `store_forward` (shadow ไม่ผ่าน), กลอนฝา SG90 + ปุ่มกดค้างตาม state-diagram.md หัวข้อ 2.1
- **paksstt (dashboard)**: ทำ widget แยกต่อ node (ดูรายชื่อ node จาก `box_nodes` ใน shadow), widget อ่านจาก field ใน shadow ในหัวข้อ Shadow ของ netpie-schema.md ชื่อตามนี้เป๊ะ, `node<n>_state` เป็นตัวเลขให้แปลงเป็นข้อความตามตาราง state, node ไหนยังรอคนรับเหตุดูจาก `box_alarm_nodes` (ไม่ใช่จาก `node<n>_state`), กราฟ IMU / state อ่านจาก Feed, ปุ่มเคลียร์ alarm publish ตาม netpie-schema.md, ช่องแก้ตารางยาเขียนลง `box_schedule`, แสดงสถานะกลอนจาก `box_locked`, test plan T01–T10 เช็คตาม event ในหัวข้อ Event ของ netpie-schema.md
