# HTML Dashboard

ใช้ Python 3.10+ standard library เปิดจาก root repository

```powershell
python -B 4-dashboard-testing/dashboard/web/server.py
```

เปิด http://127.0.0.1:8080 แล้วเว็บจะอ่านข้อมูล NETPIE อัตโนมัติ เซิร์ฟเวอร์โหลด `NETPIE_CLIENT_ID` และ `NETPIE_TOKEN` จาก `.env` ที่รากโปรเจกต์เมื่อเริ่มรัน รองรับทั้ง `KEY=value` และ `#define KEY "value"` เมื่อแก้ไฟล์ให้เริ่มเซิร์ฟเวอร์ใหม่ หน้าเว็บแสดง “NETPIE · ข้อมูลจากอุปกรณ์” หลังอ่านสำเร็จ และอ่านซ้ำทุก 15 วินาที

เปิด http://127.0.0.1:8080/mock หรือกด **เปิดหน้า Mock Data** เพื่อดูข้อมูลจาก `dashboard/mock-data.json` มีตัวอย่างกำไล 3 ตัวและเหตุการณ์ 12 รายการ การแก้ตารางยาในหน้านี้เก็บเฉพาะในแท็บ รีโหลดเพื่อคืนค่าตัวอย่าง กด **กลับหน้า NETPIE** เพื่อดูอุปกรณ์จริง

ถ้าหน้าหลักเชื่อมไม่สำเร็จ เว็บจะแสดงเหตุผลและเปลี่ยนเป็น DEMO ผู้ใช้กด “เชื่อมต่อ NETPIE” เพื่อกรอกข้อมูลเองได้ เซสชันมีอายุสูงสุด 8 ชั่วโมง

อ่าน current Shadow แบบ node<n>_* และ box_* รองรับข้อมูล legacy เมื่อยังไม่พบ current schema กำไลที่ไม่มี sensor แสดงไม่มีข้อมูล กราฟสะสมค่าที่อ่านพบขณะเปิดหน้า และไม่สร้างเวลาวัดแทน field ที่ firmware ไม่ส่ง

บันทึกตารางเขียน box_schedule สูงสุด 8 มื้อและอ่านกลับ ช่องว่างใช้ล้างตาราง ปุ่มเคลียร์ alarm ส่งคำสั่งแล้วอ่านรายการ alarm ใหม่ โดยต้องตรวจอุปกรณ์และ MQTT event ประกอบก่อนบันทึก hardware PASS ดู [mapping และ D01–D06](../README.md)

firmware ปัจจุบันส่ง event ทาง MQTT ขณะที่เว็บใช้ REST จึงเก็บประวัติเหตุจริงผ่าน logger แยกตาม [evidence](../../test/evidence/README.md) Export JSON บนเว็บเก็บเฉพาะรายการที่หน้าเว็บได้รับ พร้อม source DEMO/live การอ่าน Feed ย้อนหลังและประวัติ event ถาวรยังต้องตรวจผ่านระบบที่เก็บข้อมูลเหล่านั้น

ทดสอบ offline พร้อมหลักฐานอัตโนมัติ

```powershell
python -B 4-dashboard-testing/test/tools/run_checks.py
```

ใช้ Node.js ที่รองรับ node --test เพิ่มจาก Python ชุด REST bridge ใช้ mock NETPIE, ชุด UI ใช้ DOM จำลอง ผล visual/browser จริงและ NETPIE/LINE/hardware ต้องบันทึกเพิ่มเติม

ทดสอบ mock publisher

```powershell
python -B 4-dashboard-testing/tools/mock_box.py --preview
```

โหมดส่งจริงใช้ paho-mqtt, NETPIE_CLIENT_ID, NETPIE_TOKEN และ NETPIE_SECRET ตาม test device ผ่าน TLS 1884 หยุด gateway ที่ใช้ Client ID เดียวกันก่อนเริ่ม `--fall` จำลอง alarm ทดสอบปุ่มเคลียร์ได้ โดยต้องใช้หลักฐานที่ระบุ MOCK
