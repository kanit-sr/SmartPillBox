# ตรวจตัวบันทึกเหตุการณ์ 2026-12-07

เวลาอ้างอิง Asia/Bangkok; รอบนี้เพิ่ม MQTT logger ในเซิร์ฟเวอร์ Dashboard ไม่ได้อัปโหลด firmware หรือส่งคำสั่ง/เหตุจำลองไปยัง NETPIE

| ตรวจ | ผล |
|---|---|
| Python unit/integration ในเครื่อง | PASS 21/21; SQLite จริง, MQTT client และ REST NETPIE จำลอง |
| JavaScript core และ DOM จำลอง | PASS 26/26 |
| อ่านค่า `.env` | ครบ; Client ID logger ต่างจาก gateway ไม่บันทึกค่ารับรองในหลักฐาน |
| NETPIE REST `/status` | gateway ออนไลน์, logger enabled, Group เดียวกัน |
| MQTT TLS และ SUBACK | PASS; สถานะ recorder = recording |
| เหตุที่รับจาก NETPIE | `emergency_unlock`, node 0; received_at = 2026-12-07T11:36:12.926+00:00 (18:36:12.926 น. ไทย) |
| Dashboard HTTP พอร์ต 8081 | connect 200, events 1 รายการ; Export JSON 200 source=live; Export JSONL 200 มี 1 แถวและ envelope ถูกต้อง |
| Browser จริง / layout มือถือ | NOT RUN ในรอบ logger; เครื่องมือคืนรายการ browsers ว่าง |
| การกระตุ้นเหตุบนฮาร์ดแวร์และเทียบกับ Serial/ไฟ/เสียง | NOT RUN โดยผู้แก้โค้ด; ได้รับข้อความจาก MQTT แต่ไม่ได้ตรวจการกดปุ่มต้นทาง |

คำสั่งตรวจซอฟต์แวร์จาก root:

```powershell
.\.venv\Scripts\python.exe -B -m unittest discover -s 4-dashboard-testing/dashboard/web/tests -p "test_*.py" -v
node --test 4-dashboard-testing/dashboard/web/tests/core.test.cjs 4-dashboard-testing/dashboard/web/tests/app.test.cjs
```

ทดสอบการคงประวัติเมื่อเปิดฐานข้อมูลใหม่, ID firmware ซ้ำหลัง reboot, ตัด payload ซ้ำ, แยกข้อมูลตาม gateway, Export มากกว่า 500 รายการ, session/auth ของ API, การขาดการเชื่อมต่อ/ปฏิเสธ subscription/เขียนฐานข้อมูลไม่ได้ และการแยก MOCK export ออกจาก live

ฐานข้อมูลใช้งานจริงอยู่ `dashboard/web/data/events.sqlite3` (ถูก ignore จาก Git) ค่าทดสอบจำลองใช้ฐานข้อมูลชั่วคราวแยกต่างหาก ไม่มีการแทรก mock ลงประวัติจริง ประวัตินี้มีเฉพาะข้อความที่ logger รับได้ ไม่รับรองว่าครบทุกเหตุ และไม่ใช้แทน raw traffic log สำหรับวัด MQTT delivery ซ้ำ

ตัวรันรอบนี้เปิดในเบื้องหลังบนพอร์ต 8081 มี PID launcher บันทึกใน `build/dashboard-logger.pid` และ log การทำงานใน `build/dashboard-logger.stdout.log` / `build/dashboard-logger.stderr.log` หากต้องหยุด ให้หา process ที่ฟังพอร์ต 8081 และตรวจว่าเป็น Python Dashboard ก่อนหยุด เมื่อเปิดใหม่ใช้คำสั่งตาม [คู่มือเว็บ](../../../dashboard/web/README.md)
