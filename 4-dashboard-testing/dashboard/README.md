# Dashboard และการทดสอบ D01–D06

อ้างอิง firmware protocol v2 และ [schema ใน repo](../../1-system-architect/docs/netpie-schema.md) ตรวจวันที่ 2026-12-04

เปิดเว็บด้วย `python -B 4-dashboard-testing/dashboard/web/server.py` แล้วเปิด http://127.0.0.1:8080 ดู [คู่มือเว็บ](web/README.md)

## ข้อมูลที่อ่าน

| Field | ความหมายและการตรวจ |
|---|---|
| box_nodes | รายชื่อกำไล สูงสุด 8 ตัว node_id 1–254 |
| node<n>_hr / node<n>_spo2 | ชีพจรและ SpO2 ของ node นั้น ค่า 0 แสดงไม่มีข้อมูล |
| node<n>_online / node<n>_state | gateway รายงานออนไลน์ และ packet state 0 ปกติ, 1 ยกเลิกล้ม, 2 ยืนยันล้ม, 3 SOS, 4 ปิดเครื่อง |
| node<n>_acc_x/y/z / node<n>_gyro_x/y/z | IMU หน่วย g และ deg/s เฉพาะ node ที่มี sensor |
| node<n>_conf | ความมั่นใจของเหตุล้มล่าสุดที่ส่งขึ้น cloud |
| box_temp / box_hum | อุณหภูมิและความชื้นล่าสุด |
| box_lid_open / box_locked / box_person | ฝาเปิด กลอนล็อก และพบคนหน้ากล่อง |
| box_state / box_alarm_nodes | สถานะกล่องและรายการ node ที่มี alarm ค้าง |
| box_schedule | ตาราง HH:MM 0–8 มื้อ |

firmware ปัจจุบันไม่ได้ publish แบต, last_seen, queue length, next_pill, last_pill_taken หรือ last_event ลง Shadow เว็บจึงแสดงไม่มีข้อมูลในส่วนเหล่านี้ ค่าจาก schema เก่าที่ตกค้างถูกละเว้นเมื่อพบข้อมูลรุ่นปัจจุบัน

node_state อาจกลับ 0 เมื่อรับ STATUS รอบใหม่ แต่ alarm ยังค้าง ให้ใช้ box_alarm_nodes และ box_state ตรวจ alarm โดยตรง sensor flags ไม่ถูกส่งขึ้น Shadow จึงต้องดู serial เพื่อยืนยัน sensor failure และความสดของค่า

## คำสั่งและการยืนยัน

ปุ่มเว็บส่ง clear_alarm ไป REST `/message/spb/cmd` หลัง NETPIE ตอบรับจะอ่าน Shadow ใหม่ และรอ box_alarm_nodes=[] พร้อม box_state พ้น fall_alarm โดย gateway ต้องออนไลน์ ข้อนี้ยืนยันสถานะที่อ่านพบหลังส่งคำสั่ง ส่วนผลไฟ/เสียงและผู้ที่เคลียร์ต้องตรวจ MQTT event `fall_acknowledged` และอุปกรณ์จริง หากเกิน 45 วินาทียังยืนยันไม่ได้ UI แจ้งให้ตรวจกล่อง

บันทึกตารางเขียน `box_schedule` ตรวจ HH:MM เวลาซ้ำ และสูงสุด 8 มื้อก่อนส่ง เว้นว่างเพื่อล้างตาราง อ่านกลับแล้วเปรียบเทียบ พร้อมตรวจ gateway serial และมื้อจริงเพื่อยืนยันการนำไปใช้

ตัวอย่าง NETPIE Console เมื่อกำหนด alias เป็น pillbox

```javascript
#["pillbox"]["shadow"]["node1_hr"]
#["pillbox"].publishMsg("spb/cmd", JSON.stringify({cmd: "clear_alarm"}));
#["pillbox"].writeShadow("box_schedule", ["08:00", "12:00", "19:00"]);
```

## Feed และเหตุการณ์

schema ใน repo ตั้ง store ให้ IMU 6 แกนของ node1, node1_state, node1_conf, node2_state, node3_state รวม 10 field สำหรับ D05 ให้เลือกอย่างน้อย 1 field ที่มีข้อมูลใน NETPIE Feed แล้วเปิดดูกราฟหรือตารางในช่วงย้อนหลังที่เลือก บันทึกช่วงเวลา ชื่อ field และภาพหลักฐาน การยกเลิกล้มเป็นข้อมูลการตอบสนองของผู้ใช้ การวัด accuracy ต้องมี ground truth อิสระด้วย

เว็บ HTML วาดกราฟค่าชีพจรที่อ่านพบระหว่างเปิดหน้า ความถี่การ poll มีผลต่อจุดที่สังเกตได้ ส่วนการอ่าน Feed ย้อนหลังให้ทดสอบใน NETPIE Console/API ตาม configuration จริง

event 12 ชนิดส่งทาง `@msg/spb/event` พร้อม `ev/ts/id/node/d` เซิร์ฟเวอร์เว็บมี MQTT logger ใช้ Device แยกและบันทึก SQLite ในเครื่องตาม [วิธีตั้งค่า](web/README.md#บันทึกเหตุการณ์จริง) หน้าเว็บแสดงประวัติที่บันทึกและ Export JSON ทั้งหมดได้ ส่วน JSONL สำหรับ checker ดู [evidence](../test/evidence/README.md) ข้อมูลระหว่างปิด logger/ขาดการเชื่อมต่ออาจตกหล่น อัตรากินยาตรงเวลาต้องใช้ event ครบทุกมื้อพร้อมตารางที่มีผลในวันนั้น

## กรณีทดสอบ dashboard

**ผลล่าสุด 2026-12-07:** ผู้ทดสอบยืนยัน D01–D06 PASS ครบ 6/6 ในรอบไม่ตรวจ LINE อ้างอิง [บันทึกและภาพหลักฐาน](../test/test-run-guide.md) D06 ใช้จอมือถือจำลอง 390×844 px สถานะต่อไปนี้เป็นผลตามคำยืนยันของผู้ทดสอบในขอบเขตรอบที่บันทึก

| ID | ขั้นตอนและเกณฑ์ | ผลที่ผู้ทดสอบยืนยัน |
|---|---|---|
| D01 | เทียบ 3 node กับ Shadow ตรวจ HR/SpO2=0, missing fields, กลอน และ alarm หลาย node; simulated node ต้องไม่มีค่าสุขภาพของ node1 | PASS ตามรอบที่บันทึก |
| D02 | ตัด browser/gateway/node ทีละส่วน ตรวจ unknown, offline, power_off; timeout node 180 วินาทีอยู่ฝั่ง gateway | PASS ตามรอบที่บันทึก |
| D03 | สร้าง alarm หลาย node ส่ง clear อ่าน box_alarm_nodes กลับและเทียบ MQTT event พร้อมไฟ/เสียงจริง | PASS ตามรอบที่บันทึก |
| D04 | บันทึก 0, 1, 8 มื้อ ปฏิเสธ 9 มื้อ/เวลาเสีย/ซ้ำ อ่านกลับ รีบูต gateway และตรวจมื้อจริง | PASS ตามรอบที่บันทึก |
| D05 | เปิด NETPIE Feed เลือกช่วงเวลาย้อนหลังและอย่างน้อย 1 field; ผ่านเมื่อกราฟหรือตารางแสดงข้อมูลในช่วงที่เลือกได้ เก็บภาพพร้อมช่วงเวลาและชื่อ field | PASS ตามรอบที่บันทึก |
| D06 | ตรวจเว็บบนคอมและจอมือถือหรือจำลอง 390×844 px: เมนู สลับกำไล เปิด–ปิดหน้าต่างแก้ตาราง ปุ่มไม่ถูกบัง และ Export JSON เปิดอ่านได้ ระบุโหมด NETPIE/MOCK; configuration ใน NETPIE Console ตรวจเพิ่มเติมแยกหากใช้ในงานส่ง | PASS ตามรอบที่บันทึก |

บันทึกผลและหลักฐานใน [test-results.md](../test/test-results.md) โดยระบุ HTML หรือ NETPIE Console ทุกครั้ง
