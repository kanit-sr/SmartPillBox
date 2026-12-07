# NETPIE Schema + LINE

> spec ที่ System Architect กำหนด ส่วน ESP-NOW อยู่ใน [message-format.md](message-format.md)

## ตั้งค่าใน NETPIE (ทำครั้งเดียว)

1. สร้าง Project `SmartPillBox`
2. สร้าง **Device `pillbox` ตัวเดียว** = กล่องยา (gateway) กำไลและ node จำลองไม่ต้องมี device เพราะมาทาง ESP-NOW
   - กล่องต่อ `mqtt.netpie.io` **port 8883 (mqtts = MQTT over TLS)** ด้วย `WiFiClientSecure` (E5), Client ID = ClientID ของ device, Username = Token, Password = Secret (เทสจริงแล้ว port 1884 time out แต่ 8883 ใช้งานได้) port 1883 ใช้ตอนดีบักเท่านั้น
   - เอกสาร NETPIE ไม่ได้ให้ root CA: ดึง certificate chain จาก `mqtt.netpie.io:8883` เองแล้วใส่ `setCACert()` ถ้ายังไม่ได้ใช้ `setInsecure()` ชั่วคราว (เข้ารหัสแต่ไม่ตรวจ server) Token / CA อยู่ใน `secrets.h` ที่ไม่ขึ้น git
   - dashboard **ใช้ device เดียวกันนี้** (Dashboard > Setting > Add device แล้วเลือก `pillbox`) dashboard ต่อผ่าน agent ของ NETPIE เอง ไม่ได้ใช้ Client ID ของกล่อง ส่วนสิทธิ์ให้ติ๊ก Subscribe/Publish Message, Read/Write Shadow, Read Feed
3. สร้าง **Device Group** แล้วใส่ `pillbox` (`@msg` ใช้ได้เฉพาะ device ที่อยู่ใน group)
4. วาง Data Schema จาก [netpie-device-schema.json](netpie-device-schema.json)
   - `additionalProperties: false`: shadow รับเฉพาะ field ที่ประกาศไว้ และ NETPIE ตรวจชนิด / ช่วงค่าให้ ชื่อ field ที่พิมพ์ผิดหรือไม่ได้ประกาศจะไม่เข้า shadow
   - ประกาศไว้ 3 node (1 = กำไลจริง, 2–3 = node จำลอง) ถ้าเพิ่ม node 4 ต้องเพิ่ม `node4_state`, `node4_online` ใน schema (โค้ดกล่องไม่ต้องแก้ ยังลงทะเบียน node ใหม่เองได้)
   - **เทสแล้ว (2026-11-23, ผ่าน REST API)**: field ที่ไม่ได้ประกาศ (`xyz`) ไม่เข้า shadow และค่าที่เกิน `minimum` / `maximum` (`hum` = 150) ก็ไม่เข้า แต่ field อื่นที่ถูกต้องใน message เดียวกัน (`temp`) **ยังเข้าตามปกติ** = NETPIE ทิ้งเฉพาะ field ที่ผิด ไม่ reject ทั้ง message
   - ผลคือกล่องต้องส่งชื่อ field ตรงตาม schema และ clamp ค่าให้อยู่ในช่วงก่อนส่ง (เช่น IMU เกิน ±16 g / ±2000 °/s) ไม่งั้นค่าจะหายเงียบ
5. Feed: ใน schema ใส่ `operation.store.ttl = "30d"` ไว้ให้ **10 field** (`store` 1 อัน = Datatag 1 อัน)
   - node 1: `node1_acc_x`, `node1_acc_y`, `node1_acc_z`, `node1_gyro_x`, `node1_gyro_y`, `node1_gyro_z`, `node1_state`, `node1_conf` (8)
   - node 2, 3: `node2_state`, `node3_state` (2)
   - IMU + state + conf ของ node 1 ใน Feed คือ raw data ที่ใช้ตอบข้อ M5 และใช้ประเมินโมเดล (นับ state 1 = ถูกยกเลิก เทียบกับ state 2 = ยืนยันล้ม)
   - กล่องไม่เก็บอะไรใน Feed (`box_temp`, `box_hum` ฯลฯ ดูค่าล่าสุดจาก shadow อย่างเดียว) เพื่อเก็บโควตาให้ข้อมูลกำไล
   - NETPIE จำกัดจำนวน Datatag ต่อ device: 11 ขึ้น "Data tag per device limit is exceeded", **10 ผ่าน** (เทสแล้ว 2026-11-24) เพดานจึงเป็น 10 พอดี **เพิ่ม `store` อีกไม่ได้แล้ว** ถ้าจะเก็บ field ใหม่ต้องเอา `store` ของตัวอื่นออก (ตัวแรกที่ควรตัดคือ `node3_state`)
6. เขียน `box_schedule` เริ่มต้นลง shadow ก่อนเปิดกล่องครั้งแรก
7. **เทสก่อนเลย**: กดปุ่ม `publishMsg("spb/cmd", ...)` บน dashboard แล้วดูว่ากล่องได้รับไหม (เอกสารไม่ได้บอกตรงๆ ว่า device ได้รับ msg ที่ dashboard ส่งในนามตัวเองหรือเปล่า) ถ้าไม่ได้รับ ให้เปลี่ยนไปใช้ทางสำรอง: ปุ่มเขียน shadow `box_clear_alarm_req` (epoch) แล้วกล่องจับจาก `@shadow/data/updated`

## กล่องยา → NETPIE (MQTT)

### Shadow (ค่าล่าสุด, dashboard อ่านจากตรงนี้)

กล่องอัปเดตด้วย `@shadow/data/update` → `{"data": {...}}`

**1 packet = 1 message ข้อมูลชุดเดียวกัน** (ค่าใน Feed ของแถวเดียวกันต้องเป็นของเวลาเดียวกัน)
- field ทุกตัวที่มาจาก packet เดียวกัน (IMU 6 ค่า, `node<n>_state`, `node<n>_conf`, `node<n>_hr`, ...) ส่งใน `@shadow/data/update` **ครั้งเดียวกัน และส่งครบชุดทุกครั้งแม้ค่าไม่เปลี่ยน** ห้ามแยกส่งหรือส่งเฉพาะตัวที่เปลี่ยน (ไม่งั้นแถวใน Feed จะมีบางแกนขาดหาย) ส่วน field ของกล่อง (`box_*`) ส่งเฉพาะที่เปลี่ยนได้
- packet ซ้ำ (`seq` ซ้ำกับครั้งก่อนของ node เดียวกัน เช่น FALL_CONFIRMED ที่กำไลส่งซ้ำจนได้ ACK) → ตอบ ACK อย่างเดียว **ไม่ publish** กันจุดเดียวกันซ้ำใน Feed
- เน็ตหลุด: shadow **ไม่เข้า `store_forward`** เน็ตกลับมาแล้วส่งแค่ค่าปัจจุบัน (ถ้าส่งตามทีหลัง NETPIE จะบันทึกลง Feed ด้วยเวลาที่ส่งตาม ข้อมูลจะไปอยู่ผิดช่วงเวลา) ช่วงที่หลุดใน Feed เป็นช่องว่าง ส่วน event ยังผ่าน `store_forward` ตามเดิมเพราะมี `ts` เป็นเวลาจริง
- เวลาของจุดใน Feed = เวลาที่ NETPIE ได้รับ message (ไม่ใส่ `timestamp` เอง) เพราะถ้าใส่เวลาที่เก่ากว่าเวลาล่าสุดของ shadow ค่าใน shadow จะไม่ถูกอัปเดต (dashboard ไม่เห็น) แม้ Feed จะบันทึก เวลาล้มจริงอยู่ใน `ts` ของ event แทน (กล่องคำนวณจาก `age_ms` ส่วน `age_ms` เองไม่ขึ้น shadow / Feed) (ผลเทสเรื่องนี้ดูใน [netpie-rest-tests.md](netpie-rest-tests.md))

**ชื่อ field ขึ้นต้นด้วยกลุ่ม** `node<n>_` (กำไลแต่ละตัว) หรือ `box_` (กล่องยา) เพราะ NETPIE เรียง field ใน shadow ตามตัวอักษรเสมอ ขึ้นต้นด้วยกลุ่มแล้ว field ของ node / กล่องเดียวกันจะอยู่ติดกันเวลาดูใน portal (ยังเป็นชื่อแบนๆ ไม่ใช่ object ซ้อน เพราะทำ widget ง่ายกว่าและ Feed เก็บได้แน่)

**field ของกำไล**

| field | ชนิด | มาจาก | node ที่มี | Feed | ตัวอย่าง |
|---|---|---|---|---|---|
| `node<n>_acc_x`, `node<n>_acc_y`, `node<n>_acc_z` | float (g) | STATUS / FALL_CONFIRMED / FALL_CANCELLED (`flags` bit1) | 1 | ✅ | `node1_acc_z`: 0.98 |
| `node<n>_gyro_x`, `node<n>_gyro_y`, `node<n>_gyro_z` | float (°/s) | STATUS / FALL_CONFIRMED / FALL_CANCELLED (`flags` bit1) | 1 | ✅ | `node1_gyro_x`: -12.5 |
| `node<n>_state` | int (ตารางล่าง) | กล่องสรุปจากชนิด packet | 1, 2, 3 | ✅ | `node2_state`: 2 |
| `node<n>_hr` | int | STATUS / FALL_CONFIRMED / SOS (`flags` bit0) | 1 | — | `node1_hr`: 78 |
| `node<n>_spo2` | int | STATUS / FALL_CONFIRMED / SOS (`flags` bit0) | 1 | — | `node1_spo2`: 97 |
| `node<n>_conf` | int 0–100 | FALL_CONFIRMED / FALL_CANCELLED (`flags` bit2) | 1 | ✅ | `node1_conf`: 91 |
| `node<n>_online` | bool | กล่องคำนวณ: `true` = ติดต่ออยู่ (ได้ packet ล่าสุดไม่เกิน `NODE_TIMEOUT`), `false` = ขาดการติดต่อ **หรือปิดเครื่อง** | 1, 2, 3 | — | `node3_online`: true |

- ค่า IMU ใน STATUS = ค่า ณ ตอนส่ง, ใน FALL_CONFIRMED / FALL_CANCELLED = ค่าที่จุด peak ตอน AI ตอบล้ม ทั้งหมดลง field ชุดเดียวกัน ดูจาก `node1_state` ในกราฟว่าจุดไหนเป็นผลจากโมเดล (state = 1 ถูกยกเลิก / 2 ยืนยันล้ม ณ เวลาเดียวกัน)
- **`node1_conf` เขียนเฉพาะตอนได้ FALL_CONFIRMED / FALL_CANCELLED ห้ามส่ง 0 ตอน state อื่น** ทุกจุดใน Feed จึงเป็นผลของโมเดลจริง 1 จุดต่อเหตุการณ์ ใน shadow `node1_conf` จะค้างค่าของเหตุการณ์ล่าสุด (dashboard ตั้ง label ว่า "ความมั่นใจล่าสุดของโมเดล")
- จุดนั้นใน Feed ถูกบันทึกตามเวลาที่ NETPIE ได้รับ message ช้ากว่าเวลาล้มจริงประมาณ 15 วิ (ช่วงนับถอยหลัง) หรือมากกว่านั้นถ้ากำไลส่งไม่ถึงกล่องอยู่พักหนึ่ง ตอนวิเคราะห์ให้ถือว่าเหตุเกิดก่อนเวลาในแถว ~15 วิ
- เวลาเกิดเหตุจริงอยู่ใน `ts` ของ event (`fall_confirmed` / `fall_cancelled` / `sos`) ที่กล่องคำนวณจาก เวลาปัจจุบัน − `age_ms` และใช้ในข้อความ LINE ด้วย `age_ms` ไม่ขึ้น shadow / Feed (ไม่มี Datatag เหลือ และ event ไม่ถูกเก็บย้อนหลัง)
- กล่องเลือกส่ง field ตาม `flags` ของ node ([message-format.md](message-format.md) หัวข้อ "กล่องเลือก field ที่ส่งขึ้น cloud ตาม `flags`") node จำลอง (`flags` = 0) จึงมีแค่ `node<n>_state` กับ `node<n>_online`
- ไม่มี `batt_<n>` และ `node_last_seen_<n>` ใน shadow: กำไลไม่มีแบต (ใช้ไฟ USB, 2026-12-06) จึงไม่มีข้อมูลแบตและไม่มี `low_battery`, ส่วน `last_seen` กล่องเก็บไว้ในตาราง node เพื่อใช้ส่ง `node_offline` และ LINE ตามปกติ
- widget บน NETPIE dashboard ต้องเพิ่มเองต่อ node

**`node<n>_state`** (ตัวเลข เพื่อให้ Feed ทำกราฟได้ dashboard แปลงเป็นข้อความเอง)

| ค่า | ชื่อ | เข้าเมื่อกล่องได้ | ออกเมื่อ |
|---|---|---|---|
| 0 | normal | STATUS, ค่าเริ่มต้นตอนลงทะเบียน | — |
| 1 | fall_cancelled | FALL_CANCELLED (โมเดลทายว่าล้ม แต่ผู้ใช้กดยกเลิก) | ได้ packet ถัดไปจาก node นั้น (ปกติคือ STATUS ภายใน 60 วิ) → ตามชนิด packet |
| 2 | fall_confirmed | FALL_CONFIRMED | ได้ packet ถัดไปจาก node นั้น → ตามชนิด packet |
| 3 | sos | SOS | ได้ packet ถัดไปจาก node นั้น → ตามชนิด packet |
| 4 | power_off | POWER_OFF | ได้ packet ใดๆ จาก node นั้น → ตามชนิด packet |

- ช่วงนับถอยหลังบนกำไลไม่มี state บน cloud เพราะกำไลไม่ส่ง packet ช่วงนั้น
- **`node<n>_state` = ชนิดของ packet ล่าสุดจาก node นั้นเสมอ ไม่ค้างตาม alarm** ทุกแถวใน Feed จึงเป็นข้อมูลของเวลานั้นจริง (state กับ IMU ในแถวเดียวกันมาจาก packet เดียวกัน) เช่นล้มแล้ว STATUS ถัดไปจะกลับเป็น 0 แม้ alarm ที่กล่องยังดังอยู่
- **สถานะ alarm (ยังไม่มีคนรับเหตุ) ดูจาก `box_alarm_nodes` ที่เดียว** ไม่ใช่จาก `node<n>_state`
- นับเหตุการณ์จาก Feed: แถวที่ `state` = 2 = ล้มที่ยืนยัน 1 ครั้ง, `state` = 1 = ทายว่าล้มแต่ถูกยกเลิก 1 ครั้ง (ตรงกับแถวที่มี `node1_conf` พอดี) IMU ตอนเกิดเหตุคือ IMU ในแถวเดียวกันนั้น
- ใช้ประเมินโมเดล: state 1 กับ 2 คือครั้งที่โมเดลทายว่าล้ม (ถูกยกเลิก / ยืนยัน) เป็นค่าประมาณเท่านั้น เพราะยกเลิกไม่ได้แปลว่าทายผิดเสมอ (ล้มจริงแต่ไม่เป็นไร) ยืนยันก็ไม่ได้แปลว่าทายถูกเสมอ (กำไลหล่นตอนไม่มีคนใส่) และล้มจริงที่โมเดลไม่จับ (false negative) ไม่มีในข้อมูลนี้ ต้องจดเองตอนทดสอบ
- `node<n>_online` = false มี 2 กรณี แยกด้วย `node<n>_state`

  | กรณี | `node<n>_online` | `node<n>_state` | กล่องส่ง |
  |---|---|---|---|
  | ปิดเครื่อง (ได้ POWER_OFF) | false | 4 | `node_power_off` (ไม่ส่ง LINE) |
  | ขาดการติดต่อ (ไม่ได้ packet ใดๆ เกิน `NODE_TIMEOUT`) | false | คงค่าเดิม | `node_offline` + LINE |

  ได้ packet ใดๆ จาก node นั้นอีกครั้ง → `true` และ state ตามชนิด packet

**field ของกล่อง** (ไม่ลง Feed)

| field | ชนิด | มาจาก | ตัวอย่าง |
|---|---|---|---|
| `box_temp` | float | DHT11 | 29.5 |
| `box_hum` | float | DHT11 | 62 |
| `box_lid_open` | bool | reed | false |
| `box_locked` | bool | กลอนฝา (servo) | true = ล็อกอยู่, false = ปลด (ถึงเวลายา หรือปลดฉุกเฉิน) กฎใน state-diagram.md หัวข้อ 2.1 |
| `box_person` | bool | ultrasonic | true |
| `box_state` | string | state กล่อง | `idle` / `pill_remind` / `pill_escalate` / `fall_alarm` / `storage_warn` |
| `box_nodes` | array | กล่อง | รายชื่อ node ที่ลงทะเบียนแล้ว `[1, 2, 3]` |
| `box_alarm_nodes` | array | กล่อง | node ที่อยู่ใน alarm เรียงตามลำดับที่เกิด เช่น `[2, 1]` (`[]` = ไม่มี alarm) |
| `box_schedule` | array | **dashboard เขียน** | ["08:00","12:00","19:00"] |
| `box_clear_alarm_req` | int (epoch) | **dashboard เขียน** | ทางสำรองของปุ่มเคลียร์ alarm (ข้อ 7 ของการตั้งค่า) |

**`box_alarm_nodes`** (รองรับหลาย node เกิดเหตุพร้อมกัน)
- ได้ FALL_CONFIRMED หรือ SOS (seq ใหม่) → เพิ่ม `node_id` ต่อท้าย ถ้ามีอยู่แล้วไม่เพิ่มซ้ำ
- เคลียร์ alarm → `[]` (ไม่ต้องแก้ `node<n>_state` เพราะ state ไม่ได้ค้างตาม alarm)
- เป็นที่เดียวที่บอกว่า node ไหนยังรอคนรับเหตุ: dashboard ใช้แสดงสถานะ alarm ต่อ node และข้อความรวม เช่น "กำไล #2, #1 ต้องการความช่วยเหลือ" ส่วนชนิดเหตุ (ล้ม / SOS) ดูจาก event `fall_confirmed` / `sos` ของ node นั้น (event ไม่ถูกเก็บ ถ้าเปิด dashboard ทีหลังจะเห็นแค่ "ต้องการความช่วยเหลือ" ชนิดเหตุอยู่ใน LINE)

**กล่องรีบูต** (ตาราง node อยู่ใน RAM หายตอนรีบูต)
- ตอนบูตกล่อง `@shadow/data/get` อยู่แล้ว (อ่าน `box_schedule`) ให้อ่าน `box_nodes` และ `node<n>_state` จากคำตอบเดียวกัน แล้วลงทะเบียน node เหล่านั้นใหม่โดยตั้ง `last_seen` = เวลาบูต
- node ที่ `node<n>_state` = 4 ลงทะเบียนเป็นปิดเครื่อง (ไม่จับ timeout ไม่ส่ง `node_offline`) ตัวอื่นถ้าไม่ได้ packet ภายใน `NODE_TIMEOUT` หลังบูต → `node<n>_online` = false + `node_offline` ตามปกติ
- `box_alarm_nodes` ในคำตอบไม่ว่าง (มี alarm ที่ยังไม่มีคนรับก่อนรีบูต) → กลับเข้า FALL_ALARM ของ node เหล่านั้นแบบเงียบ: buzzer / LED ตาม alarm แต่ไม่ส่ง event และ LINE ซ้ำ เวลา alarm (2 นาที / 10 นาที) นับใหม่จากตอนบูต
- `flags` ของ node ยังไม่รู้จนได้ STATUS ถัดไป (≤ 60 วิ) ระหว่างนั้นถ้าได้ packet อื่นให้ส่งขึ้นแค่ `node<n>_state` กับ `node<n>_online`
- ถ้าไม่ทำ node ที่ดับไประหว่างกล่องรีบูตจะไม่มีใครจับ timeout ให้ shadow จะเป็น `true` ค้างตลอด

ตัดออกจาก shadow แล้ว: `next_pill`, `last_pill_taken`, `queue`, `last_event` (สถานะของทุก node ดูจาก `node<n>_state` แทน event ยังส่งทาง `@msg/spb/event` ตามเดิม)

### กล่องอัปเดต shadow เมื่อไร

1. **ได้ packet ใหม่จาก node** (กรณีหลัก, packet ซ้ำไม่ publish): ส่ง `@shadow/data/update` ครั้งเดียวรวม field ของ node นั้น + `node<n>_online` + field ของกล่อง (`box_temp`, `box_hum`, `box_lid_open`, `box_locked`, `box_person`, `box_state`, `box_alarm_nodes`) และ `box_nodes` ถ้าเพิ่งลงทะเบียน node ใหม่
2. **กล่องส่งเองโดยไม่รอ packet** เฉพาะกรณีที่รอไม่ได้
   - node timeout (`node<n>_online` = false) เพราะ node ที่หายไปจะไม่ส่ง packet มาให้
   - `box_lid_open`, `box_locked`, `box_person`, `box_state`, `box_alarm_nodes` เปลี่ยน (เช่นเปิดฝา, เคลียร์ alarm)
   - ไม่ได้ publish เลยเกิน `STATUS_INTERVAL` (เช่นไม่มี node online) ส่ง field ของกล่องให้ `box_temp`, `box_hum` ไม่ค้าง

ข้อ 1 ทำให้ปกติมีแค่ ~1 message ต่อ node ต่อนาที

**อ้างอิงใน dashboard** (ไวยากรณ์ของ NETPIE ใช้ `#` แทนชื่อ datasource)
- อ่าน shadow: `#["pillbox"]["shadow"]["node1_hr"]`
- อ่าน event: `#["pillbox"]["msg"]["spb"]["event"]`
- ปุ่มเคลียร์ alarm: `#["pillbox"].publishMsg("spb/cmd", '{"cmd":"clear_alarm"}')` (ไม่ต้องใส่ `@msg/`)
- แก้ตารางยา: `#["pillbox"].writeShadow("box_schedule", ["08:00","12:00","19:00"])` (ใช้ HTML widget ทำช่องกรอก)

### Event (เหตุการณ์ เกิดแล้วจบ)

topic: `@msg/spb/event` ทุก event ใช้รูปแบบเดียวกัน

```json
{"ev": "fall_confirmed", "ts": 1763170980, "id": 42, "node": 1, "d": {"hr": 110, "spo2": 95, "conf": 91}}
```

- `ts` = เวลาที่เกิดจริง (epoch, ไม่ใช่เวลาที่ส่ง เพื่อให้ถูกต้องแม้ส่งช้าจาก store_forward)
- `id` = เลขลำดับ event ของกล่อง กันซ้ำตอนส่งตาม
- `node` = `node_id` ของกำไลที่เกี่ยวข้อง, event ของกล่องเอง (pill_taken, pill_missed, storage_warn, emergency_unlock) ใส่ 0

| ev | `d` |
|---|---|
| pill_taken | `slot` ("08:00"), `late_min` |
| pill_missed | `slot` |
| fall_confirmed | `hr`, `spo2`, `conf` |
| fall_cancelled | `conf` |
| fall_unanswered | `after_s` (alarm ล้ม/SOS ค้างครบ 10 นาที, `node` = node แรกที่เกิดเหตุ) |
| fall_acknowledged | `by` ("button" / "dashboard"), `after_s` (`node` = node ที่เกิดเหตุ) |
| sos | `hr`, `spo2` |
| node_offline | `last_seen` |
| node_power_off | `{}` (ว่าง, ไม่มีข้อมูลแบตแล้ว) |
| storage_warn | `temp`, `hum` |
| emergency_unlock | `in_slot` (true = อยู่ในเวลายาอยู่แล้ว, false = เปิดนอกเวลา) |

---

## NETPIE → กล่องยา (คำสั่ง)

| เรื่อง | ช่องทาง | payload |
|---|---|---|
| เคลียร์ alarm ล้ม | ปุ่มบน dashboard publish ไป `@msg/spb/cmd` | `{"cmd": "clear_alarm"}` (เคลียร์ alarm ที่มีอยู่ ของ node ไหนก็ได้) |
| ตารางยา | dashboard เขียน `box_schedule` ใน shadow | กล่องอ่านตอนเปิดเครื่อง (`@shadow/data/get`) และตอน shadow ถูกแก้ |

ตารางยาเก็บใน shadow ไม่ใช่ใน `@msg` เพราะกล่องรีบูตแล้วยังดึงกลับมาได้
topic ของ shadow ตามเอกสาร NETPIE2020: ขอค่า publish `@shadow/data/get` → คำตอบมาที่ `@private/shadow/data/get/response`, รู้ว่า shadow ถูกแก้ subscribe `@shadow/data/updated`
(subscribe จะได้แค่ข้อความหลังจาก subscribe แล้ว จึงต้อง `get` ตอนบูตเสมอ)

---

## กล่องยา → LINE (HTTPS)

`POST https://api.line.me/v2/bot/message/push`
body: `{"to": LINE_TO, "messages": [{"type": "text", "text": "..."}]}`

| เมื่อ | ข้อความ |
|---|---|
| fall_confirmed | ⚠️ มีคนล้ม (กำไล #1) เวลา 08:03 ชีพจร 110 SpO2 95% กรุณาตรวจสอบด่วน |
| sos | 🆘 มีการกดขอความช่วยเหลือ (SOS) จากกำไล #1 เวลา 08:03 |
| fall_unanswered (alarm ล้มครบ 10 นาที) | ⚠️ ยังไม่มีคนรับเหตุล้ม (ผ่านไป 10 นาที) |
| fall_acknowledged | ✅ มีคนรับเหตุแล้ว เวลา 08:07 |
| pill_missed | 💊 ยังไม่ได้กินยามื้อ 08:00 (เลยมา 30 นาที) |
| node_offline | 📡 กำไล #1 ขาดการติดต่อตั้งแต่ 14:20 |
| storage_warn | 🌡️ ที่เก็บยาร้อน/ชื้นเกิน 32°C ความชื้น 85% |

- ไม่ส่ง LINE: pill_taken, fall_cancelled, node_power_off, emergency_unlock (ดูใน dashboard พอ)
- ถ้าเน็ตหลุดแล้วส่งตามทีหลัง ต่อท้ายว่า "(ส่งช้า เกิดเมื่อ 08:03)"
- `LINE_TO` ว่าง → ใช้ `POST /v2/bot/message/broadcast` ส่งถึงทุกคนที่แอด LINE OA (ไม่ต้องหา userId)
- ทุกข้อความมี header `X-Line-Retry-Key` (จาก ts+id ของ event) → retry แล้วญาติไม่ได้ข้อความซ้ำ
- LINE Notify ปิดไปแล้ว ต้องใช้ Messaging API เท่านั้น และแพ็กเกจฟรีจำกัดจำนวนข้อความต่อเดือน ระวังตอนเทสซ้ำๆ

