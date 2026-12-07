// config.h — ขา GPIO และค่าตั้งของกล่องยา
// ขาตาม test/hw_check_box (เทสกับบอร์ดจริงแล้ว) + servo กลอนฝา
#pragma once

// ---------- ขา GPIO (ESP32 DevKit 30 ขา) ----------
#define PIN_REED     13   // Reed KY-021 (ฝากล่อง: S→D13, +→3V3, -→GND) ใช้ interrupt
#define PIN_BUTTON   4    // ปุ่ม clear ต่อ GPIO4 กับ GND (กด = LOW) ใช้ interrupt + pull-up ภายใน
#define PIN_BUZZER   32   // active buzzer (+ I/O→D32, VCC→3V3, -→GND, HIGH = ดัง)
#define PIN_TRIG     22   // HC-SR04 Trig (ย้ายจาก D5)
#define PIN_ECHO     21   // HC-SR04 Echo (ย้ายจาก D18, ผ่าน R 1kΩ / 2kΩ แบ่งไฟ 5V → 3.3V)
#define PIN_DHT      27   // DHT11 (OUT→D27, +→3V3, -→GND)
#define PIN_LED_R    26   // RGB LED Common Cathode (ขายาว→GND, R 220Ω ทุกสี, HIGH = ติด)
#define PIN_LED_G    25
#define PIN_LED_B    33
#define PIN_SERVO    19   // SG90 สัญญาณ→D19, VCC→VIN (5V), GND ร่วมกับบอร์ด (ตัวเก็บประจุ 100nF คร่อม VIN–GND)
                          // ห้ามใช้ GPIO34–39 (input-only ส่ง PWM ไม่ได้) และ GPIO12 (strapping pin บูตไม่ขึ้น)

// reed ต่อระหว่าง GPIO13 กับ GND + pull-up ภายใน: มีแม่เหล็ก (ฝาปิด) = LOW, ไม่มี (ฝาเปิด) = HIGH
// ถ้าต่อ reed ไป 3.3V แทน GND ให้เปลี่ยนเป็น INPUT_PULLDOWN และ REED_OPEN_LEVEL LOW
// ถ้าเป็นโมดูล reed 3 ขา (VCC/GND/DO) ที่มี R ในตัว ใช้ INPUT ได้ แต่ต้องต่อ VCC/GND ของโมดูลด้วย ไม่งั้นขาลอย
#define REED_PIN_MODE    INPUT_PULLUP
#define REED_OPEN_LEVEL  HIGH

// ---------- เดโมในห้อง ----------
// 1 = เวลาที่เป็น "นาที" ข้างล่างหดเป็น "วินาที" (เตือนยา 10/30 นาที → 10/30 วิ ฯลฯ)
#define DEMO_FAST  0

#if DEMO_FAST
#define MINUTE_MS  1000UL
#else
#define MINUTE_MS  60000UL
#endif

// ---------- FreeRTOS (state-diagram.md หัวข้อ 0) ทุก task อยู่ core 1, core 0 ปล่อยให้ Wi-Fi / ESP-NOW ----------
#define TASK_CORE          1
#define PRIO_LINK          4      // กำไลรอ ACK แค่ 200 ms
#define PRIO_BOX           3      // alarm ที่กล่องต้องตรงเวลาแม้เน็ตหลุด
#define PRIO_NETPIE        2      // MQTT ช้าได้
#define PRIO_LINE          1      // HTTPS 1–2 วิต่อข้อความ
#define STACK_LINK         4096
#define STACK_BOX          4096
#define STACK_NETPIE       8192   // TLS ใช้ stack หลาย KB (เช็คด้วยคำสั่ง ? ทาง Serial)
#define STACK_LINE         8192
#define BOX_PERIOD_MS      20     // box_task วนรอบละเท่านี้

// ---------- ปุ่ม / reed (ISR → btn_queue → box_task) ----------
#define DEBOUNCE_MS          30UL     // ทิ้งการเปลี่ยนที่ห่างจากครั้งที่รับล่าสุดน้อยกว่านี้
#define BUTTON_LONG_MS       3000UL   // กดค้างเท่านี้ = ปลดกลอนฉุกเฉิน

// ---------- เซนเซอร์ ----------
#define LID_OPEN_HOLD_MS     2000UL   // เปิดฝาค้างเกินนี้ = เปิดจริง
#define PERSON_NEAR_CM       60       // ใกล้กว่านี้ = มีคนหน้ากล่อง
#define SONAR_INTERVAL_MS    200UL    // อ่าน HC-SR04 ทุกเท่านี้
#define DHT_INTERVAL_MS      2000UL   // อ่าน DHT11 ทุกเท่านี้ (DHT11 อ่านถี่กว่า 1 วิไม่ได้)

// ---------- ที่เก็บยา ----------
#define STORAGE_TEMP_MAX     30.0     // °C
#define STORAGE_HUM_MAX      75.0     // %
#define STORAGE_WARN_HOLD_MS (10 * MINUTE_MS)  // ร้อน/ชื้นเกินต่อเนื่องนานเท่านี้ถึงเตือน

// ---------- เตือนยา ----------
#define PILL_ESCALATE_MS     (10 * MINUTE_MS)  // ไม่เจอคนหน้ากล่อง → buzzer ถี่ขึ้น
#define PILL_MISSED_MS       (30 * MINUTE_MS)  // ยังไม่เปิดฝา → ลืมกินยา (และเป็นช่วงที่กลอนปลด)
#define MAX_PILL_SLOTS       8                 // มื้อยาสูงสุดต่อวัน

// ---------- กลอนฝา (servo SG90, state-diagram.md หัวข้อ 2.1) ----------
#define SERVO_LOCK_DEG       10       // มุมตอนล็อก (ปรับตามกลไกจริง เลี่ยงชนขอบเฟืองที่ 0°)
#define SERVO_UNLOCK_DEG     80       // มุมตอนปลด (ลดจาก 90° กันหมุนเกิน)
#define SERVO_HOLD_MS        1000UL   // ส่ง PWM เท่านี้แล้วหยุด (servo ไม่ค้างแรงบิด, M7)
#define LATCH_RELOCK_MS      5000UL   // ปลดฉุกเฉินแล้ว ฝาปิดต่อเนื่องเท่านี้ถึงล็อกกลับ

// ---------- alarm ล้ม ----------
#define FALL_FAST_MS         (2 * MINUTE_MS)   // ช่วงแรก buzzer ถี่
#define FALL_SLOW_BEEP_MS    20000UL           // หลังจากนั้นบี๊บสั้นทุกเท่านี้
#define FALL_UNANSWERED_MS   (10 * MINUTE_MS)  // ยังไม่มีคนรับ → LINE เตือนซ้ำ

// ---------- cloud ----------
#define BOX_PUBLISH_MIN_MS   500UL    // field สำคัญของกล่องเปลี่ยน → publish ได้ไม่ถี่กว่านี้
