# 4. Dashboard + Test Lead — ปกรณ์

ส่วนนี้รับผิดชอบ dashboard, การทดสอบระบบ และการรวบรวมผลวัดสำหรับรายงาน ไม่ต้องรอ firmware เสร็จจึงเริ่มเตรียมข้อมูลและตรวจรูปแบบ payload ได้

เริ่มงาน Test Case ที่ [หน้ารวมการทดสอบ](test/README.md): เลือก T01–T20 หรือ D01–D06 แล้วเปิดขั้นตอน ผล และ [ไฟล์หลักฐานรายเคส](test/evidence/Testcase/README.md) ได้จากจุดเดียว

## เปิด HTML Dashboard

มีหน้าเว็บภาษาไทยพร้อมโหมด DEMO และเชื่อมข้อมูลกล่องผ่าน NETPIE REST API:

```powershell
python -B 4-dashboard-testing/dashboard/web/server.py
```

เปิด **http://127.0.0.1:8080** แล้วกด **เชื่อมต่อ NETPIE** กรอก Client ID และ Token ของกล่องยา ดู [คู่มือ HTML Dashboard](dashboard/web/README.md) สำหรับวิธีใช้ ข้อจำกัดของ firmware และคำสั่งทดสอบ

## การทดสอบการทำงานของโค้ดอยู่ตรงไหน?

| สิ่งที่จะตรวจ | อยู่ที่ | ขอบเขต |
|---|---|---|
| ตรวจข้อมูลจากโค้ด เช่น Shadow, event, ข้อความซ้ำ/ตกหล่น | [test/tools/validate_payloads.py](test/tools/validate_payloads.py) | รันบนคอม ตรวจ mock หรือ log จริง; ตรวจตกหล่นได้เมื่อมีรายการ event ที่ควรได้รับจากแหล่งอิสระ |
| Automated tests ของเครื่องมือตรวจข้อมูล | [test/automated/test_validate_payloads.py](test/automated/test_validate_payloads.py) | ตรวจว่าเครื่องมือรับข้อมูลถูกและปฏิเสธข้อมูลผิด ไม่ใช่ unit test ของ firmware |
| ทดสอบพฤติกรรม firmware ตั้งแต่รับข้อมูลจนถึงผลลัพธ์ | [test/test-plan.md](test/test-plan.md) | T01–T20 ใช้บอร์ดจริงหรือ test build ที่ระบุจุดจำลอง แล้วเก็บผลใน [test-results.md](test/test-results.md) |
| ความเชื่อมโยง Test ID กับไฟล์ firmware และวิธีรัน | [test/code-testing.md](test/code-testing.md) | แยก build check, unit test, integration และ end-to-end |
| ทดสอบหน้าจอ คำสั่ง และ Feed | [dashboard/README.md](dashboard/README.md) | การตั้งค่า, widget mapping, หลักฐาน และ D01–D06 |

**สถานะโค้ดที่ตรวจ 2026-12-04** firmware ทั้งสองบอร์ดมี implementation แล้ว รวม AI, protocol v2, หลาย node, FreeRTOS และ servo กลอนฝา ผลทดสอบบนคอมอยู่ใน code-testing.md ส่วนผลอุปกรณ์ T01–T20 ยังรอรันจริง

## เริ่มตรวจบนคอม

ใช้ Python 3.10 ขึ้นไปและ standard library ไม่ต้องติดตั้ง package เพิ่ม รันจาก root ของ repository:

```powershell
python -B 4-dashboard-testing/test/tools/run_checks.py
```

คำสั่งนี้ตรวจ fixture, checker, dashboard และ REST bridge พร้อมเก็บผลใน evidence อัตโนมัติ ใช้ Node.js ที่รองรับ node --test เพิ่มจาก Python วิธีตรวจ log จริงและข้อจำกัดอยู่ใน [code-testing.md](test/code-testing.md)

## เอกสารสำหรับทำงานและส่งรายงาน

- [Dashboard](dashboard/README.md): ตั้งค่า NETPIE, ข้อมูลที่แสดง, คำสั่ง และการตรวจ UI
- [Test plan](test/test-plan.md) / [Test results](test/test-results.md): ขั้นตอนและผลจริง T01–T20
- [Metrics](test/metrics.md): วิธีวัด จำนวนรอบ และตารางสรุปค่าจริง
- [Field test](test/field-test.md): ทดสอบต่อเนื่องอย่างน้อย 24 ชั่วโมงและการใช้งานจริง
- [Analysis](test/analysis.md): เปรียบเทียบเป้าหมายและระบบใกล้เคียง
- [Evidence](test/evidence/README.md): รูปแบบ log และการจัดเก็บหลักฐาน
- [Demo checklist](test/demo-checklist.md): ขั้นตอนเดโมและหลักฐานสำรอง
- [Requirement coverage](test/requirement-coverage.md): เชื่อมเกณฑ์โจทย์กับหลักฐาน รวมข้อที่ต้องให้ทีมตัดสินใจ

ผลสมรรถนะล่าสุดที่ผู้ทดสอบรายงาน: PDR 5 m **96% (95–97%)**, 10 m **95.5% (95–96%)**; ล้ม → LINE **23.5 s (22–25 s)**; trigger → actuator **0.18 s (0.12–0.24 s)**; AI accuracy/precision/recall **97.6% / 97% / 97%**; uptime **99.44%** ที่บ้านสมาชิก ดูจำนวนรอบและสถานะหลักฐานใน [metrics](test/metrics.md) ค่าเฉลี่ย PDR 10 m ยังต้องตรวจจำนวน TX/RX ให้สอดคล้องกับเงื่อนไข 100 packet × 3 รอบ

ทุกตัวอย่างที่ติดป้าย MOCK ใช้เตรียมทดสอบเท่านั้น กรอกผลจริงพร้อม build/commit, Run ID และหลักฐานก่อนตัดสิน PASS
- `dashboard/` — การตั้งค่า NETPIE dashboard, mock data
- `tools/mock_box.py` — กล่องยาจำลอง ส่งข้อมูลเข้า NETPIE ไว้เทส dashboard โดยไม่มีฮาร์ดแวร์
- `test/` — test plan, ผลทดสอบ, ตัวชี้วัด
