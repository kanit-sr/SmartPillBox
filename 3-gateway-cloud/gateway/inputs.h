// inputs.h — ปุ่มกล่อง + reed switch (ฝา) แบบ interrupt (E2)
// spec: state-diagram.md หัวข้อ 2.1 "ปุ่มกล่อง"
//
// ISR (CHANGE) จด ขา + ระดับ + millis() ลง btn_queue อย่างเดียว
// box_task เรียก inputsPoll() ดึงจาก queue: debounce (ทิ้งการเปลี่ยนที่ห่างจากครั้งก่อน < DEBOUNCE_MS),
// นับเวลากดค้าง / ฝาเปิดค้าง / ฝาปิดค้าง
#pragma once

enum ButtonEvent {
  BTN_NONE,
  BTN_SHORT,       // ปล่อยก่อน 3 วิ: เคลียร์ fall alarm / mute เตือนยา
  BTN_LONG_READY,  // กดค้างครบ 3 วิ (ยังไม่ปล่อย): buzzer ดังสั้น 1 ที บอกว่าปล่อยได้
  BTN_LONG         // ปล่อยหลัง 3 วิ: ปลดกลอนฉุกเฉิน
};

void inputsBegin();
// box_task เรียกทุกรอบ คืนเหตุการณ์ของปุ่ม (ตัดสินตอนปล่อย)
ButtonEvent inputsPoll();

bool lidOpen();                   // ฝาเปิดอยู่ตอนนี้
bool lidOpenHeld();               // ฝาเปิดค้างนานกว่า LID_OPEN_HOLD_MS
unsigned long lidClosedSince();   // millis() ตอนที่ฝาปิดล่าสุด (ใช้กับกฎล็อกกลับ 5 วิ)
