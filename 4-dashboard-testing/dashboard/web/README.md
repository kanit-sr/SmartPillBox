# HTML Dashboard

ใช้ Python 3.10+ standard library เปิดจาก root repository

```powershell
python -B 4-dashboard-testing/dashboard/web/server.py
```

เปิด http://127.0.0.1:8080 หน้าเริ่มต้นเป็น DEMO ตาม schema ปัจจุบัน กดเชื่อมต่อ NETPIE แล้วกรอก Client ID และ Token ของกล่อง ตั้งช่วง poll ตามต้องการ server เก็บ credentials ในหน่วยความจำจน disconnect, ปิดโปรแกรม หรือ session หมดอายุ 8 ชั่วโมง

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
