// latch.h — กลอนฝากล่องยา (servo SG90, actuator ของ M2) รันใน box_task
// spec: state-diagram.md หัวข้อ 2.1
//   LOCKED ──ถึงเวลายา──► UNLOCKED ──ครบ 30 นาทีของมื้อ + ฝาปิด──► LOCKED
//   ทุก state ──กดปุ่มกล่องค้าง ≥ 3 วิ──► EMERGENCY_UNLOCKED (ส่ง emergency_unlock ไม่ส่ง LINE)
//   EMERGENCY_UNLOCKED ──ฝาปิดต่อเนื่อง 5 วิ──► LOCKED (นอกเวลายา) / UNLOCKED (ในเวลายา)
// ห้ามล็อกตอนฝาเปิด, สั่ง servo แล้วหยุด PWM หลัง SERVO_HOLD_MS (M7)
#pragma once

enum LatchState { LATCH_LOCKED, LATCH_UNLOCKED, LATCH_EMERGENCY };

void latchBegin();  // เปิดเครื่อง = ล็อกก่อน
// inSlot = อยู่ใน 30 นาทีของมื้อยา (pillInSlot())
void latchLoop(bool inSlot);
void latchEmergency(bool inSlot);
bool latchLocked();  // box_locked (true เฉพาะ LOCKED)
LatchState latchState();
