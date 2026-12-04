// hw_max_hr — เทส MAX30102 ตัวเดียวบนกำไล (XIAO ESP32-C3)
// อ่านค่าตลอดเวลา แล้วสรุปชีพจรทุก 5 วิทาง Serial (115200)
//   beats = จำนวนครั้งที่จับจังหวะได้ใน 5 วิ, bpm = ค่าเฉลี่ยจากช่วงห่างระหว่างจังหวะในรอบนั้น
//   วางนิ้วนิ่ง ๆ ให้แนบเซนเซอร์ ~10 วิแรกค่าจะยังไม่นิ่ง
#include <Wire.h>
#include "MAX30105.h"
#include "heartRate.h"

#define PIN_SDA     D4
#define PIN_SCL     D5
#define REPORT_MS   5000
#define FINGER_IR   50000  // IR เกินนี้ = มีนิ้ววางอยู่

MAX30105 pulse;
bool maxOk = false;

unsigned long lastBeat = 0;
float sumBpm = 0;      // ผลรวม bpm ของรอบนี้
int beats = 0;         // จำนวนจังหวะที่ใช้ได้ในรอบนี้
long irMin = LONG_MAX, irMax = 0;
double irSum = 0;
long samples = 0;

bool maxBegin() {
  if (!pulse.begin(Wire, I2C_SPEED_FAST)) return false;
  pulse.setup();  // ค่า default ของ SparkFun (LED 0x1F, avg 4, 400 sps)
  pulse.setPulseAmplitudeRed(0x0A);
  return true;
}

void setup() {
  Serial.begin(115200);
  delay(1500);  // รอ USB CDC ให้ monitor ต่อทัน
  Wire.begin(PIN_SDA, PIN_SCL);
  maxOk = maxBegin();
  Serial.printf("\n== hw_max_hr == MAX30102 %s\n", maxOk ? "OK" : "NOT FOUND (เช็คสาย SDA=D4 SCL=D5 / VCC / GND)");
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

  // ต้องอ่านถี่ ๆ ถึงจะจับจังหวะได้
  long ir = pulse.getIR();
  samples++;
  irSum += ir;
  if (ir < irMin) irMin = ir;
  if (ir > irMax) irMax = ir;

  if (checkForBeat(ir)) {
    unsigned long now = millis();
    float b = lastBeat ? 60000.0 / (now - lastBeat) : 0;
    lastBeat = now;
    if (b > 30 && b < 220) {
      sumBpm += b;
      beats++;
    }
  }

  static unsigned long lastReport = 0;
  if (millis() - lastReport < REPORT_MS) return;
  lastReport = millis();

  long irAvg = samples ? (long)(irSum / samples) : 0;
  bool finger = irAvg > FINGER_IR;
  if (!finger) {
    Serial.printf("[%lus] ไม่มีนิ้ว  ir=%ld\n", millis() / 1000, irAvg);
  } else if (beats == 0) {
    Serial.printf("[%lus] มีนิ้ว แต่ยังจับจังหวะไม่ได้ (วางนิ่ง ๆ)  ir=%ld (min %ld max %ld)\n", millis() / 1000, irAvg,
                  irMin, irMax);
  } else {
    Serial.printf("[%lus] hr=%.0f bpm  beats=%d  ir=%ld (min %ld max %ld)\n", millis() / 1000, sumBpm / beats, beats,
                  irAvg, irMin, irMax);
  }

  sumBpm = 0;
  beats = 0;
  irMin = LONG_MAX;
  irMax = 0;
  irSum = 0;
  samples = 0;
  if (!finger) lastBeat = 0;  // ยกนิ้วออก เริ่มนับช่วงห่างใหม่
}
