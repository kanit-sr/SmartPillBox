// hw_max_hr — เทส MAX30102 ตัวเดียวบนกำไล (XIAO ESP32-C3) แบบแนบผิว "ข้อมือ"
// อ่านค่าตลอดเวลา แล้วสรุปชีพจรทุก 5 วิทาง Serial (115200)
//   beats = จำนวนครั้งที่จับจังหวะได้ใน 5 วิ, bpm = ค่าเฉลี่ยจากช่วงห่างระหว่างจังหวะในรอบนั้น
//   ac = ขนาดสัญญาณชีพจร (peak-to-peak หลังกรอง) ถ้าต่ำมาก (< ~30) แปลว่าแนบไม่แน่น / แสงรั่ว
//
// ที่ข้อมือสัญญาณชีพจรเล็กกว่าที่นิ้ว 5–10 เท่า checkForBeat() ของ SparkFun (ทำมาสำหรับนิ้ว)
// จึงจับไม่ได้ — ใช้ตัวจับจังหวะของเราเอง: ตัด DC → กรองความถี่สูง → หา peak แบบ threshold ปรับตามขนาดสัญญาณ
// รัดสายให้เซนเซอร์แนบผิวด้านหลังข้อมือแน่นๆ อยู่นิ่งๆ ~10 วิแรกค่าจะยังไม่นิ่ง
#include <Wire.h>
#include "MAX30105.h"

#define PIN_SDA      D4
#define PIN_SCL      D5
#define REPORT_MS    5000
#define CONTACT_IR   20000   // IR เฉลี่ยเกินนี้ = แนบผิวอยู่ (ข้อมือต่ำกว่านิ้ว)
#define LED_IR       0x7F    // กระแส LED IR ~25 mA (ข้อมือต้องแรงกว่านิ้ว)
#define LED_RED      0x1F
#define MIN_BEAT_MS  333     // ไม่เกิน 180 bpm
#define MAX_BEAT_MS  2000    // ไม่ต่ำกว่า 30 bpm

MAX30105 pulse;
bool maxOk = false;

// ตัวกรอง / ตัวจับจังหวะ
float dc = 0, lp = 0;          // ค่า DC (เฉลี่ยช้า) และสัญญาณหลังกรอง
float env = 0;                 // ขนาดสัญญาณ (ค่อยๆ ลดลง)
bool  above = false;
unsigned long lastBeat = 0;

// สรุปรอบละ 5 วิ
float sumBpm = 0;
int beats = 0;
double irSum = 0;
long samples = 0;
float acMin = 1e9, acMax = -1e9;

bool maxBegin() {
  if (!pulse.begin(Wire, I2C_SPEED_FAST)) return false;
  // ledBrightness, sampleAverage, ledMode(2 = Red+IR), sampleRate, pulseWidth, adcRange
  pulse.setup(LED_IR, 4, 2, 400, 411, 16384);  // 400/4 = 100 sample/วิ
  pulse.setPulseAmplitudeIR(LED_IR);
  pulse.setPulseAmplitudeRed(LED_RED);
  return true;
}

void resetFilter(float ir) {
  dc = ir;
  lp = 0;
  env = 0;
  above = false;
  lastBeat = 0;
}

void setup() {
  Serial.begin(115200);
  delay(1500);  // รอ USB CDC ให้ monitor ต่อทัน
  Wire.begin(PIN_SDA, PIN_SCL);
  maxOk = maxBegin();
  Serial.printf("\n== hw_max_hr (wrist) == MAX30102 %s\n", maxOk ? "OK" : "NOT FOUND (เช็คสาย SDA=D4 SCL=D5 / VCC / GND)");
}

void loop() {
  if (!maxOk) {
    static unsigned long lastRetry = 0;
    if (millis() - lastRetry >= 2000) {
      lastRetry = millis();
      if ((maxOk = maxBegin())) Serial.println("MAX30102 เจอแล้ว");
      else Serial.println("MAX30102 NOT FOUND");
    }
    return;
  }

  // getIR() รอ sample ใหม่ → loop นี้วิ่ง ~100 รอบ/วิ
  const long ir = pulse.getIR();
  const unsigned long now = millis();
  samples++;
  irSum += ir;

  if (ir < CONTACT_IR) {
    resetFilter(ir);
  } else {
    if (dc == 0) dc = ir;
    dc += (ir - dc) * 0.02f;            // DC ~0.5 วิ
    const float x = -(ir - dc);         // เลือดสูบมา = ดูดแสงมากขึ้น = IR ลด → กลับด้านให้ชีพจรเป็น peak
    lp += (x - lp) * 0.25f;             // ตัด noise ความถี่สูง (~5 Hz)
    if (lp < acMin) acMin = lp;
    if (lp > acMax) acMax = lp;

    const float a = fabsf(lp);
    env = a > env ? a : env * 0.995f;   // ขนาดสัญญาณ ค่อยๆ ลดลง ~2 วิ

    // จังหวะ = สัญญาณขึ้นข้าม 50% ของขนาด (มี hysteresis ลงต่ำกว่า 0 ถึงนับครั้งใหม่ได้)
    if (!above && lp > env * 0.5f && env > 5) {
      above = true;
      const unsigned long dt = now - lastBeat;
      if (lastBeat && dt >= MIN_BEAT_MS && dt <= MAX_BEAT_MS) {
        sumBpm += 60000.0f / dt;
        beats++;
      }
      if (!lastBeat || dt >= MIN_BEAT_MS) lastBeat = now;
    } else if (above && lp < 0) {
      above = false;
    }
  }

  static unsigned long lastReport = 0;
  if (now - lastReport < REPORT_MS) return;
  lastReport = now;

  const long irAvg = samples ? (long)(irSum / samples) : 0;
  const float ac = acMax > acMin ? acMax - acMin : 0;
  if (irAvg < CONTACT_IR) {
    Serial.printf("[%lus] ไม่แนบผิว  ir=%ld\n", now / 1000, irAvg);
  } else if (beats == 0) {
    Serial.printf("[%lus] แนบผิว แต่ยังจับจังหวะไม่ได้ (อยู่นิ่งๆ / รัดให้แน่น)  ir=%ld ac=%.0f\n", now / 1000, irAvg, ac);
  } else {
    Serial.printf("[%lus] hr=%.0f bpm  beats=%d  ir=%ld ac=%.0f\n", now / 1000, sumBpm / beats, beats, irAvg, ac);
  }

  sumBpm = 0;
  beats = 0;
  irSum = 0;
  samples = 0;
  acMin = 1e9;
  acMax = -1e9;
}
