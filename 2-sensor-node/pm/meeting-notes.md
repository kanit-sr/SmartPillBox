# Meeting Notes

## 2026-12-04 — หลัง merge protocol v2

- protocol v2 (`node_id` ใน header, IMU ใน STATUS / FALL_*, ชื่อ `PKT_*` / `STATE_*`) และ spec ชุดใหม่ merge เข้า main แล้ว (#6)
- gateway เดิมยังใช้ชื่อเก่าและ field เดิม (`hr_1`, `temp`, `alarm_node`) → แก้ทั้งชุดตาม netpie-schema.md / state-diagram.md
- actuator ของ M2 = servo SG90 เป็นกลอนฝา (มอเตอร์สั่นไม่นับ) ขา GPIO14, ไฟเลี้ยง 5V (VIN)
- Embedded depth ทำ E4, E7, E8 (มีแล้ว) + E1, E2, E5 (ที่ gateway)
- งานค้างและคนรับผิดชอบ: ดู [timeline.md](timeline.md)
