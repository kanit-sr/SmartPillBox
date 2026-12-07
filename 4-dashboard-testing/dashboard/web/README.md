# HTML Dashboard

ใช้ Python 3.10+ เปิดจาก root repository ติดตั้ง MQTT client ครั้งแรก:

```powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r 4-dashboard-testing/dashboard/web/requirements.txt
```

เปิด Dashboard และตัวบันทึก (ใช้คำสั่งนี้ทุกครั้ง ไม่ต้อง activate):

```powershell
.\.venv\Scripts\python.exe -B 4-dashboard-testing/dashboard/web/server.py
```

เปิด http://127.0.0.1:8080 แล้วเว็บจะอ่านข้อมูล NETPIE อัตโนมัติ เซิร์ฟเวอร์โหลด `NETPIE_CLIENT_ID` และ `NETPIE_TOKEN` จาก `.env` ที่รากโปรเจกต์เมื่อเริ่มรัน รองรับทั้ง `KEY=value` และ `#define KEY "value"` เมื่อแก้ไฟล์ให้เริ่มเซิร์ฟเวอร์ใหม่ หน้าเว็บแสดง “NETPIE · ข้อมูลจากอุปกรณ์” หลังอ่านสำเร็จ และอ่านซ้ำทุก 15 วินาที

เปิด http://127.0.0.1:8080/mock หรือกด **เปิดหน้า Mock Data** เพื่อดูข้อมูลจาก `dashboard/mock-data.json` มีตัวอย่างกำไล 3 ตัวและเหตุการณ์ 12 รายการ การแก้ตารางยาในหน้านี้เก็บเฉพาะในแท็บ รีโหลดเพื่อคืนค่าตัวอย่าง กด **กลับหน้า NETPIE** เพื่อดูอุปกรณ์จริง

ถ้าหน้าหลักเชื่อมไม่สำเร็จ เว็บจะแสดงเหตุผลและเปลี่ยนเป็น DEMO ผู้ใช้กด “เชื่อมต่อ NETPIE” เพื่อกรอกข้อมูลเองได้ เซสชันมีอายุสูงสุด 8 ชั่วโมง

อ่าน current Shadow แบบ node<n>_* และ box_* รองรับข้อมูล legacy เมื่อยังไม่พบ current schema กำไลที่ไม่มี sensor แสดงไม่มีข้อมูล กราฟสะสมค่าที่อ่านพบขณะเปิดหน้า และไม่สร้างเวลาวัดแทน field ที่ firmware ไม่ส่ง

หน้าตา dashboard ใช้โทนเขียว–มิ้นต์ การ์ดค่าสุขภาพตัวเลขใหญ่ และกราฟพื้นที่พร้อมค่าต่ำสุด/สูงสุดเฉพาะกำไลที่เลือกในรอบเปิดหน้านี้ กราฟเว้นช่วงเมื่อขาดข้อมูล สถานะที่ยังยืนยันไม่ได้หรือออฟไลน์ใช้สีแยกจากสถานะออนไลน์ กด **การเคลื่อนไหวและผลตรวจจับ** เพื่อกางรายละเอียดเซนเซอร์ บนมือถือเมนูย้ายไปด้านล่าง รองรับคีย์บอร์ดและการลดภาพเคลื่อนไหว ใช้ฟอนต์และไอคอนในเครื่องโดยไม่โหลด CDN

ดูตัวอย่างกราฟที่เคลื่อนไหวได้ที่ http://127.0.0.1:8080/#demo ส่วน `/mock` แสดงข้อมูลจาก fixture ตามจริง จึงอาจมีกราฟเพียงจุดเดียว ทดสอบเฉพาะ dashboard จาก root repository:

```powershell
node --test 4-dashboard-testing/dashboard/web/tests/core.test.cjs 4-dashboard-testing/dashboard/web/tests/app.test.cjs
python -B -m unittest discover -s 4-dashboard-testing/dashboard/web/tests -p "test_*.py" -v
```

การตรวจ UI วันที่ 2026-12-07: ชุด JavaScript 24 รายการและ Python bridge 12 รายการผ่านโดยใช้ mock; การตรวจภาพและการโต้ตอบใน browser จริง รวมถึง NETPIE/อุปกรณ์จริงยังเป็น **NOT RUN** (เซสชันแก้ไขนี้ไม่มี browser ที่เครื่องมือเข้าถึงได้) เมื่อตรวจภาพ ให้ลองความกว้าง 390, 768 และ 1440 px รวมทั้งเมนูล่าง หน้าต่างแก้ตาราง และการกางข้อมูลเซนเซอร์

บันทึกตารางเขียน box_schedule สูงสุด 8 มื้อและอ่านกลับ ช่องว่างใช้ล้างตาราง ปุ่มเคลียร์ alarm ส่งคำสั่งแล้วอ่านรายการ alarm ใหม่ โดยต้องตรวจอุปกรณ์และ MQTT event ประกอบก่อนบันทึก hardware PASS ดู [mapping และ D01–D06](../README.md)

## บันทึกเหตุการณ์จริง

เซิร์ฟเวอร์รับ `@msg/spb/event` ผ่าน MQTT และบันทึกลง `data/events.sqlite3` อัตโนมัติ หน้าเว็บอ่านประวัติในเครื่องทุก 3 วินาที แยกจากการอ่าน Shadow ผ่าน REST ทุก 15 วินาที จึงไม่เพิ่มการเรียก REST ของ NETPIE สำหรับประวัติเหตุการณ์

เพิ่มค่าต่อไปนี้ท้าย `.env` ที่รากโปรเจกต์ โดยเก็บ `NETPIE_CLIENT_ID/TOKEN/SECRET` เดิมของกล่องไว้:

```dotenv
NETPIE_LOGGER_CLIENT_ID=client_id_of_logger_device
NETPIE_LOGGER_TOKEN=token_of_logger_device
NETPIE_LOGGER_SECRET=secret_of_logger_device
NETPIE_LOGGER_PORT=8883
```

ใช้ Device logger แยกจากกล่อง อยู่ Group เดียวกัน และมีสิทธิ์ Subscribe Message ใช้กล่องที่ส่ง topic นี้เพียงหนึ่งกล่องต่อ Group เพราะ payload ไม่มี Gateway ID ให้แยกผู้ส่ง ดู [NETPIE MQTT API](https://docs.netpie.io/mqtt-api.html) และ [ไฟล์ตัวอย่าง](.env.logger.example) รองรับพอร์ต TLS 8883 หรือ 1884; ตรวจ certificate ตามค่าเริ่มต้นของ Python

เมื่อแก้ `.env` ให้หยุดเซิร์ฟเวอร์เดิมด้วย Ctrl+C แล้วเปิดใหม่ เปิดเซิร์ฟเวอร์ที่ใช้ logger นี้เพียงหนึ่งตัว หน้าเหตุการณ์ควรขึ้น **กำลังบันทึกเหตุการณ์จาก NETPIE ลงเครื่อง** จากนั้นทำเหตุที่ตั้งใจทดสอบ เช่น SOS จากกำไล หรือรอเหตุรับยา รายการจะเพิ่มเมื่อกล่องส่ง event รีโหลดเว็บแล้วยังอ่านประวัติเดิมได้ ปิดเฉพาะแท็บเว็บยังบันทึกต่อได้ แต่ปิดเซิร์ฟเวอร์/เครื่องจะหยุดรับ

- หน้าเว็บโหลด 500 เหตุล่าสุด และแสดงสูงสุด 50 รายการตามตัวกรอง ปุ่ม Export JSON ส่งออก **ประวัติที่บันทึกทั้งหมด** ของกล่องที่เลือก พร้อมเวลาเกิดเหตุ `ts`, เวลารับ `received_at` และประวัติการเชื่อมต่อ `recorder_history`
- ไฟล์ JSON ระบุ `source=live`, `transport=mqtt`; หมายถึงได้รับจาก MQTT หากผู้ส่งเป็น mock publisher ก็ยังต้องระบุว่าเป็นการทดสอบ MOCK ส่วนหน้า `/mock` ใช้ข้อมูลจำลองและ Export `source=demo`
- บันทึกเฉพาะข้อความที่รับได้หลังเริ่ม logger ช่วงหยุดโปรแกรม/เครือข่ายขาดอาจตกหล่น และไม่ดึงประวัติเก่าจาก NETPIE ไม่ใช่ประวัติครบทุกเหตุหรือหลักฐานการกินยาครบทุกมื้อ
- ตัดข้อความซ้ำด้วย payload ทั้งชุด เหตุที่มี ID เดิมแต่เวลาหรือข้อมูลต่างกันยังเก็บได้ หากรีบูตแล้ว payload เหมือนเดิมทุกช่อง จะไม่สามารถแยกเป็นเหตุใหม่ได้ เพราะ firmware ไม่มี boot ID
- ฐานข้อมูลและ `.venv` ถูกละเว้นจาก Git สำรองไฟล์ฐานข้อมูลขณะหยุดเซิร์ฟเวอร์ เก็บข้อมูลทดสอบและข้อมูลบุคคลเฉพาะในที่ที่ได้รับอนุญาต

ส่งออก JSONL หลังเชื่อมเว็บได้ที่ http://127.0.0.1:8080/api/events/export.jsonl ดูข้อจำกัดในการใช้กับ checker ใน [evidence](../../test/evidence/README.md) การดู Feed ย้อนหลังของ D05 ยังใช้ NETPIE Console ตามเดิม

ผลตรวจ logger วันที่ 2026-12-07: Python 21 และ JavaScript 26 รายการผ่าน (SQLite จริง, MQTT/REST/DOM จำลอง) ตรวจ live แล้ว Device อยู่ Group เดียวกัน, gateway ออนไลน์ และ logger ได้รับ MQTT SUBACK สำเร็จ รับ `emergency_unlock` จริง 1 รายการเวลา 18:36:12 น. (Asia/Bangkok) และอ่านผ่าน API/Export JSON/JSONL ได้สำเร็จ ดู [หลักฐานรอบ logger](../../test/evidence/2026-12-07-logger/run.md) การตรวจหน้าจอบน browser จริงยัง **NOT RUN** เพราะเครื่องมือไม่มีเบราว์เซอร์ให้เข้าถึง

รอบนี้เปิดเซิร์ฟเวอร์ไว้ที่ http://127.0.0.1:8081 เนื่องจากพอร์ต 8080 ตอบกลับ API รุ่นเก่า หากเปิดเองด้วยพอร์ตนี้ ให้เพิ่ม `--port 8081` ท้ายคำสั่ง และหยุดตัวรันเก่าก่อนเพื่อไม่ให้ใช้ Client ID logger ซ้ำ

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
