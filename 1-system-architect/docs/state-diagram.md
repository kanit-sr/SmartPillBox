# State Diagram

> spec ที่ System Architect กำหนด ชื่อ packet / field / ค่าคงที่ ตาม [message-format.md](message-format.md) และ [netpie-schema.md](netpie-schema.md) เป๊ะ
> หลักการทำงานเต็มๆ อยู่ใน [system-flow.md](../../system-flow.md)

## กฎการกดปุ่มบนกำไล (ใช้กับทุก state)

ตัดสินตอน **ปล่อยปุ่ม** ยกเว้นกดค้างครบ 10 วิ

| กดค้างนาน | ผล |
|---|---|
| < `SOS_HOLD` (3 วิ) | กดสั้น |
| ≥ `SOS_HOLD` แล้วปล่อยก่อน 10 วิ | SOS (ครบ 3 วิ มอเตอร์สั่นสั้น 1 ที บอกว่า "ปล่อยได้แล้ว") |
| ครบ `POWER_OFF_HOLD` (10 วิ) | ปิดเครื่องทันทีโดยไม่ต้องปล่อย |

เหตุผล: ถ้าส่ง SOS ทันทีที่ครบ 3 วิ คนที่ตั้งใจกด 10 วิเพื่อปิดเครื่องจะส่ง SOS ทุกครั้ง

---

## กำไล (sensor node)

```mermaid
stateDiagram-v2
    [*] --> NORMAL : เปิดเครื่อง
    NORMAL --> FALL_COUNTDOWN : AI ตอบ "ล้ม"
    FALL_COUNTDOWN --> NORMAL : กดสั้น / ส่ง FALL_CANCELLED
    FALL_COUNTDOWN --> ALERT_SENDING : ครบ FALL_COUNTDOWN / ส่ง FALL_CONFIRMED
    FALL_COUNTDOWN --> ALERT_SENDING : กดค้าง 3 วิ / ส่ง SOS
    NORMAL --> ALERT_SENDING : กดค้าง 3 วิ / ส่ง SOS
    ALERT_SENDING --> NORMAL : ได้ ACK
    NORMAL --> OFF : กดค้าง 10 วิ / ส่ง POWER_OFF
    OFF --> NORMAL : กด 1 ครั้ง (ตื่นจาก deep sleep)
```

| state | ทำอะไร | ไม่สนอะไร |
|---|---|---|
| NORMAL | อ่าน IMU + รัน AI, ส่ง STATUS ทุก `STATUS_INTERVAL`, ACK มี `CMD_PILL_REMIND` → สั่น 3 ครั้ง, ACK มี `CMD_FALL_CLEARED` → สั่นยาว 1 ครั้ง (บอกผู้สวมว่ามีคนรับเหตุแล้ว) | — |
| FALL_COUNTDOWN | มอเตอร์สั่นตลอด นับ `FALL_COUNTDOWN` | ผล AI ใหม่, คำสั่งเตือนยา, กดค้าง 10 วิ |
| ALERT_SENDING | อ่านชีพจรครั้งเดียว แล้วส่ง FALL_CONFIRMED หรือ SOS ซ้ำทุก `ACK_TIMEOUT` จนได้ ACK (ไม่ได้ ACK หลายรอบ → `espnow_link` scan channel เอง) | ผล AI ใหม่, ปุ่มทุกแบบ (ยกเลิกจากกำไลไม่ได้แล้ว ต้องเคลียร์ที่กล่อง) |
| OFF | ส่ง POWER_OFF (retry ≤ 5) แล้ว deep sleep | ทุกอย่าง |

หลังได้ ACK กำไลกลับ NORMAL ทันที ไม่ต้องรอให้ alarm ที่กล่องถูกเคลียร์ (ถ้าล้มซ้ำก็ส่งใหม่ได้)

**"AI ตอบล้ม"** = รันโมเดลทุก 0.5 วิ แล้วได้ p(fall) ≥ 0.6 อย่างน้อย 2 ใน 3 ครั้งล่าสุด (รายละเอียดในหัวข้อ "ผล AI" ของ [message-format.md](message-format.md)) ไม่ใช่ผลของ window เดียว เพราะโมเดลทายผิดราว 2% ต่อ window
ทุกครั้งที่กลับเข้า NORMAL (ยกเลิก, ได้ ACK, ตื่นจาก OFF) ให้ล้างผลโหวตเก่าก่อน

---

## กล่องยา (gateway)

กล่องมี **2 เครื่อง state หลักวิ่งพร้อมกัน** (ตัวแปร 2 ตัว) แล้วค่อยเลือกว่าจะโชว์อะไรตามลำดับความสำคัญ ส่วนกลอนฝา (2.1) เป็น state แยกที่ขยับตามตารางยาและปุ่มกล่อง
แบบนี้ล้มระหว่างเตือนยาไม่ทำให้ตารางยาพัง

### 0. โครง task ของกล่อง (FreeRTOS, E1)

ไม่เขียนทุกอย่างใน `loop()` เดียว เพราะงานเน็ต (MQTT reconnect, HTTPS ของ LINE 1–2 วิ) จะบล็อกการตอบ ACK ที่กำไลรอแค่ 200 ms และ alarm ที่กล่อง แบ่งเป็น 4 task ทุกตัว pin ไว้ core 1 (core 0 ปล่อยให้ Wi-Fi / ESP-NOW) แล้วปิด `loop()` (`vTaskDelete(NULL)` ท้าย `setup()`)

| task | priority | stack | หน้าที่ |
|---|---|---|---|
| `link_task` | 4 | 4 KB | รอ `rx_queue` (timeout 1 วิ ไว้เช็ค node timeout), กันซ้ำด้วย `seq`, อัปเดตตาราง node, **ตอบ ACK ทันที** (อ่าน bit คำสั่งจาก mutex `ack_cmd`), ส่ง field ของ node ไป `net_queue`, เหตุล้ม / SOS / ยกเลิกไป `alarm_queue`, event ของ node (`fall_*`, `sos`, `node_offline`, `node_power_off`) ไป `net_queue` + `line_queue` |
| `box_task` | 3 | 4 KB | รอบละ ~50 ms: ปุ่ม / reed จาก `btn_queue` (debounce + กดสั้น / กดค้าง), DHT11 ทุก 2 วิ, ultrasonic, ตารางยา (หัวข้อ 2), fall alarm (หัวข้อ 1), กลอน (2.1), LED / buzzer (หัวข้อ 3), คำสั่งจาก `cmd_queue`, อัปเดต `box_*` ใน mutex `box_snapshot`, event ของกล่องไป `net_queue` + `line_queue` |
| `netpie_task` | 2 | 8 KB | MQTT over TLS (port 8883): publish จาก `net_queue` (shadow = field ของ node + `box_*` จาก `box_snapshot` ใน message เดียว, event ผ่าน `store_forward`), subscribe คำสั่ง / shadow updated → `cmd_queue`, `@shadow/data/get` ตอนบูต, NTP |
| `LINE_task` | 1 | 8 KB | ดึงข้อความจาก `line_queue` ส่ง HTTPS ทีละอัน, ส่งไม่ได้ค้างไว้ (peek แล้วค่อยลบเมื่อส่งสำเร็จ), ส่งช้ากว่า `ts` เกิน 1 นาทีต่อท้าย "(ส่งช้า เกิดเมื่อ ...)" |

เหตุผลของ priority: ACK ด่วนสุด (กำไลรอ 200 ms) → alarm ที่กล่องต้องตรงเวลาแม้เน็ตหลุด → MQTT ช้าได้ → LINE ช้าที่สุด แยก task จาก MQTT เพื่อไม่ให้ส่ง LINE ไปบล็อก publish
stack ของ `netpie_task` / `LINE_task` ใหญ่เพราะ TLS ใช้ stack หลาย KB ถ้าให้น้อยจะ stack overflow ตอนเชื่อมต่อครั้งแรก (เช็คด้วย `uxTaskGetStackHighWaterMark`)

| ช่องทาง | จาก → ถึง | ข้อมูล |
|---|---|---|
| `rx_queue` | callback ESP-NOW → `link_task` | packet + MAC ผู้ส่ง + ความยาว (callback ทำแค่นี้) |
| `btn_queue` | ISR ปุ่ม / reed → `box_task` | ขา, สถานะ, `millis()` (E2) |
| `alarm_queue` | `link_task` → `box_task` | `node_id` + ชนิด (FALL_CONFIRMED / SOS / FALL_CANCELLED) |
| `net_queue` | `link_task`, `box_task` → `netpie_task` | shadow update หรือ event JSON |
| `line_queue` | `link_task`, `box_task` → `LINE_task` | ข้อความ + `ts` |
| `cmd_queue` | `netpie_task` → `box_task` | `clear_alarm`, `box_schedule` ใหม่, `box_clear_alarm_req` |
| mutex `box_snapshot` | `box_task` เขียน, `netpie_task` อ่าน | ค่า `box_*` ล่าสุด (รวมใน message ของ packet ตามกฎ "1 packet = 1 message") |
| mutex `ack_cmd` | `box_task` ตั้ง, `link_task` อ่าน + ล้าง | bit `CMD_PILL_REMIND` / `CMD_FALL_CLEARED` ที่ฝากไปกับ ACK |

ทุก task ไม่แตะตัวแปรของกันโดยตรง นอกจาก 2 อย่างที่มี mutex คุม

### 1. Fall alarm

```mermaid
stateDiagram-v2
    [*] --> NO_ALARM
    NO_ALARM --> FALL_ALARM : ได้ FALL_CONFIRMED หรือ SOS (seq ใหม่)
    FALL_ALARM --> FALL_ALARM : ได้ FALL_CONFIRMED / SOS อีก (seq ใหม่) / ส่ง event + LINE แต่ไม่รีเซ็ตเวลา alarm
    FALL_ALARM --> NO_ALARM : กดปุ่มกล่อง หรือ clear_alarm จาก dashboard / ส่ง fall_acknowledged
```

- เข้า FALL_ALARM (และทุกครั้งที่ได้ FALL_CONFIRMED / SOS seq ใหม่): `node<n>_state` = 2 / 3, เพิ่ม `node_id` ต่อท้าย `box_alarm_nodes` (ไม่ซ้ำ), `box_state` = `fall_alarm`
- เข้า FALL_ALARM: ส่ง event `fall_confirmed` หรือ `sos` + LINE ทันที, buzzer ถี่ 0–2 นาที แล้วสั้นๆ ทุก 15–30 วิ, ครบ 10 นาทีส่ง LINE เตือนซ้ำ 1 ครั้ง
- ออก: ส่ง `fall_acknowledged` (`by` = "button" / "dashboard", `after_s`) + LINE, และใส่ `CMD_FALL_CLEARED` ใน ACK ถัดไปที่ส่งให้กำไล (ครั้งเดียว)
- FALL_CANCELLED: แค่ส่ง event `fall_cancelled` ขึ้น cloud ไม่เปลี่ยน state ของ fall alarm แต่ `node<n>_state` ใน shadow = 1 (fall_cancelled) จนได้ packet ถัดไป และเขียน `node<n>_conf` + IMU (แม้ node นั้นอยู่ใน `box_alarm_nodes` ก็ตาม)
- ออกจาก FALL_ALARM: `box_alarm_nodes` = `[]` แล้ว publish shadow ทันที ไม่แตะ `node<n>_state` (state เปลี่ยนตาม packet ของ node เอง ไม่ค้างตาม alarm ดูตาราง state และกฎ `box_alarm_nodes` ใน [netpie-schema.md](netpie-schema.md))
- กล่องรีบูตระหว่าง alarm: `box_alarm_nodes` ใน shadow ไม่ว่าง → กลับเข้า FALL_ALARM แบบเงียบ (ไม่ส่ง event / LINE ซ้ำ, เวลา alarm นับใหม่) ดูหัวข้อ "กล่องรีบูต" ใน netpie-schema.md

### 2. ตารางยา

```mermaid
stateDiagram-v2
    [*] --> PILL_IDLE
    PILL_IDLE --> PILL_REMIND : ถึงเวลาตาม schedule
    PILL_REMIND --> PILL_ESCALATE : 10 นาทีไม่เจอคนหน้ากล่อง
    PILL_REMIND --> PILL_MUTED : กดปุ่มกล่อง
    PILL_ESCALATE --> PILL_MUTED : กดปุ่มกล่อง
    PILL_REMIND --> PILL_IDLE : เปิดฝา > 2 วิ + เจอคน / ส่ง pill_taken
    PILL_ESCALATE --> PILL_IDLE : เปิดฝา > 2 วิ + เจอคน / ส่ง pill_taken
    PILL_MUTED --> PILL_IDLE : เปิดฝา > 2 วิ + เจอคน / ส่ง pill_taken
    PILL_REMIND --> PILL_IDLE : ครบ 30 นาที / ส่ง pill_missed + LINE
    PILL_ESCALATE --> PILL_IDLE : ครบ 30 นาที / ส่ง pill_missed + LINE
    PILL_MUTED --> PILL_IDLE : ครบ 30 นาที / ส่ง pill_missed + LINE
```

- เข้า PILL_REMIND: ใส่ `CMD_PILL_REMIND` ใน ACK ของ STATUS ถัดไป (ครั้งเดียว) และอีกครั้งตอนเข้า PILL_ESCALATE
- เวลา 30 นาทีนับจากเวลาในตาราง ไม่รีเซ็ตเมื่อเปลี่ยน state ย่อย
- **ปุ่มกล่องตอนเตือนยา = ปิดเสียง (mute) ไม่ใช่ "กินแล้ว"**: ปิด buzzer, LED ฟ้าค้าง (ไม่กะพริบ), ไม่ escalate อีก แต่ยังรอเปิดฝาอยู่ ถ้าครบ 30 นาทีไม่เปิดฝาก็ยังนับเป็น `pill_missed`
  เหตุผล: กดปุ่มไม่ได้พิสูจน์ว่ากินยา หลักฐานจริงคือ reed + ultrasonic และไม่ต้องเพิ่มชื่อ event ใหม่
- `box_state` ใน shadow ไม่มีค่า muted: ตอน PILL_MUTED ส่ง `pill_remind`

### 2.1 กลอนฝา (servo SG90, actuator ของ M2)

ขาของกล่อง (ESP32 DevKit, 2026-12-07): **servo GPIO19** (ไฟเลี้ยง 5V จาก VIN + C 100nF คร่อม VIN–GND), **DHT11 GPIO27**, **RGB LED GPIO26/25/33** (เตือนยาใช้สี Cyan เขียว+น้ำเงิน), **buzzer GPIO32**, **ปุ่ม GPIO4**, **reed KY-021 GPIO13**, **HC-SR04 Trig 22 / Echo 21** ห้ามต่อ servo ที่ GPIO34–39 (input-only) หรือ GPIO12 (strapping pin)

```mermaid
stateDiagram-v2
    [*] --> LOCKED : เปิดกล่อง
    LOCKED --> UNLOCKED : เข้า PILL_REMIND (ถึงเวลายา)
    UNLOCKED --> LOCKED : ครบ 30 นาทีของมื้อนั้น และฝาปิดอยู่
    LOCKED --> EMERGENCY_UNLOCKED : กดปุ่มกล่องค้าง ≥ 3 วิ / ส่ง emergency_unlock
    UNLOCKED --> EMERGENCY_UNLOCKED : กดปุ่มกล่องค้าง ≥ 3 วิ / ส่ง emergency_unlock
    EMERGENCY_UNLOCKED --> LOCKED : ฝาปิดต่อเนื่อง 5 วิ (นอกเวลายา)
    EMERGENCY_UNLOCKED --> UNLOCKED : ฝาปิดต่อเนื่อง 5 วิ (อยู่ในเวลายา)
```

- ล็อก**เฉพาะตอนครบ 30 นาที** เปิดฝากินยาแล้ว (`pill_taken`) ยังไม่ล็อก ให้ปลดค้างไว้จนจบ 30 นาทีของมื้อนั้น
- **ห้ามล็อกตอนฝาเปิด** (`box_lid_open` = true): ถึงเวลาล็อกแล้วฝายังเปิดอยู่ ให้รอจนฝาปิดก่อนแล้วค่อยล็อก
- กลอนเป็นอิสระจาก fall alarm (ล้มไม่ปลดและไม่ล็อกกลอน) แต่ปุ่มกดค้างใช้ได้ทุก state
- เปิดเครื่อง: ล็อกก่อน ถ้าได้เวลา NTP แล้วและอยู่ใน 30 นาทีของมื้อใด ให้ปลดตาม state ตารางยา ถ้ายังไม่ได้เวลา NTP ก็ยังล็อกอยู่ ใช้ปุ่มกดค้างเปิดได้
- **ความปลอดภัย (M7 ข้อ moving parts)**: สั่ง servo ไปมุมล็อก / ปลด แล้ว**หยุดส่ง PWM หลัง ~1 วิ** servo ไม่ค้างแรงบิดตลอดเวลา ถ้ากลอนติดก็ไม่ดันค้างจนร้อน และมีปุ่มกดค้างเป็นทางปลดเองเสมอ
- `box_locked` ใน shadow = true เฉพาะ LOCKED และ publish ทันทีที่เปลี่ยน

**ปุ่มกล่อง** ตัดสินตอนปล่อยปุ่ม (แบบเดียวกับกำไล)
ปุ่มและ reed ใช้ interrupt (E2): ISR แบบ `CHANGE` จดเวลา + สถานะขาเข้า `btn_queue` อย่างเดียว ส่วน debounce (ทิ้งการเปลี่ยนที่ห่างจากครั้งที่รับล่าสุด < 30 ms) และการนับเวลากดค้าง / ฝาเปิดค้าง ทำใน `box_task`

| กดค้างนาน | ผล |
|---|---|
| < 3 วิ (กดสั้น) | ตามเดิม: เคลียร์ fall alarm ก่อน ถ้าไม่มี alarm แล้วกำลังเตือนยา = mute |
| ≥ 3 วิ | ปลดกลอนฉุกเฉินอย่างเดียว (ไม่เคลียร์ alarm ไม่ mute) ครบ 3 วิ buzzer ดังสั้น 1 ที บอกว่าปล่อยได้ |

### 3. ลำดับความสำคัญ (สิ่งที่โชว์ + `box_state`)

ไล่จากบนลงล่าง เจออันแรกที่เป็นจริงก็ใช้อันนั้น

| ลำดับ | เงื่อนไข | `box_state` | LED | Buzzer |
|---|---|---|---|---|
| 1 | FALL_ALARM | `fall_alarm` | แดงกะพริบ | ตาม fall alarm |
| 2 | PILL_ESCALATE | `pill_escalate` | ฟ้ากะพริบ | ดังถี่ |
| 3 | PILL_REMIND / PILL_MUTED | `pill_remind` | ฟ้ากะพริบ / ฟ้าค้าง | สั้นเป็นระยะ / เงียบ |
| 4 | ร้อน/ชื้นเกิน | `storage_warn` | เหลือง | เงียบ |
| 5 | เน็ตหลุด | `idle` | เหลือง | เงียบ |
| 6 | ปกติ | `idle` | เขียว | เงียบ |

**กรณีซ้อนกัน**

| เหตุการณ์ | ผล |
|---|---|
| ล้มระหว่างเตือนยา | fall alarm ชนะ เสียง/ไฟเตือนยาหยุด แต่เวลา 30 นาทียังเดิน ถ้าเปิดฝาก็ยังได้ `pill_taken`, ครบ 30 นาทีก็ส่ง `pill_missed` ตามปกติ, เคลียร์ alarm แล้วถ้ายังอยู่ใน 30 นาทีกลับไปเตือนยาต่อ, ไม่ส่ง `CMD_PILL_REMIND` ระหว่าง alarm |
| กดปุ่มกล่องตอนมีทั้ง alarm และเตือนยา | เคลียร์ fall alarm อย่างเดียว กดอีกครั้งถึงจะ mute เตือนยา |
| SOS ระหว่างนับถอยหลังล้ม (กำไล) | ยกเลิกนับถอยหลัง ส่ง SOS ทันที (ไม่ส่ง FALL_CANCELLED) |
| SOS / ล้มซ้ำ ตอนกล่อง alarm อยู่แล้ว | ส่ง event + LINE ของอันใหม่ ไม่รีเซ็ตเวลา alarm |
| เน็ตหลุดระหว่าง alarm | alarm ที่กล่องทำงานปกติ (ไม่ต้องใช้เน็ต), event และ LINE เข้า `store_forward` ส่งตามทีหลังพร้อม "(ส่งช้า ...)", เคลียร์ได้จากปุ่มกล่องอย่างเดียว |
| กำไลขาดการติดต่อระหว่าง alarm | alarm ยังอยู่ ส่ง `node_offline` ตามปกติ |
| ถึงเวลายาตอนเน็ตหลุด | ใช้ schedule ล่าสุดที่จำไว้ในกล่อง ถ้าเปิดเครื่องแล้วยังไม่เคยได้เวลา NTP ยังเตือนยาไม่ได้ |

### 4. สถานะกำไล (ฝั่งกล่องคำนวณแยกต่อ `node_id`, เป็น flag ไม่ใช่ state หลัก)

```mermaid
stateDiagram-v2
    [*] --> ONLINE
    ONLINE --> NODE_OFFLINE : ไม่ได้ packet เกิน NODE_TIMEOUT / ส่ง node_offline + LINE
    ONLINE --> NODE_POWER_OFF : ได้ POWER_OFF / ส่ง node_power_off
    NODE_OFFLINE --> ONLINE : ได้ packet ใดๆ
    NODE_POWER_OFF --> ONLINE : ได้ packet ใดๆ
```

- packet ทุกชนิดจากกำไลนับเป็น "เห็น" (อัปเดต `last_seen` ของ node นั้น) ไม่ใช่แค่ STATUS
- `node<n>_online` ใน shadow = `true` เฉพาะ ONLINE, NODE_OFFLINE และ NODE_POWER_OFF เป็น `false` ทั้งคู่ (แยกกันด้วย `node<n>_state`: 4 = ปิดเครื่อง)
- กล่องรีบูต: node ใน `box_nodes` ของ shadow เริ่มที่ ONLINE โดย `last_seen` = เวลาบูต ยกเว้น `node<n>_state` = 4 เริ่มที่ NODE_POWER_OFF (กฎเต็มในหัวข้อ "กล่องรีบูต" ของ [netpie-schema.md](netpie-schema.md))
- ไม่มี `low_battery` แล้ว (กำไลใช้ไฟ USB ไม่มีแบต 2026-12-06) กล่องไม่อ่าน `batt_pct` ใน packet
