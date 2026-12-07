# ผลทดสอบ SmartPillBox

ขอบเขตรุ่น USB มี 19 เคสหลักที่ต้องทดสอบ โดยคง T07 เป็น **N/A — ยกเลิกการใช้แบตเตอรี่ ใช้ไฟ USB** ไม่รวมในตัวหารอัตราผ่านและไม่ถือเป็น PASS เคสอื่นยังต้องมีหลักฐานตามแผน


ผล T01–T20 และ D01–D06 อ้างอิงจาก [แผนทดสอบ](test-plan.md) และโค้ดปัจจุบัน ค่าตัวอย่างทั้งหมดใช้ข้อมูล MOCK การทดสอบอุปกรณ์จริง, ESP-NOW, NETPIE, LINE และเบราว์เซอร์จริงที่ยังอยู่ในขอบเขตมีสถานะ **NOT RUN** ในรอบนี้ ส่วน T07 เป็น N/A

## ผลรันบนเครื่อง

รอบเพิ่ม logger วันที่ 2026-12-07: Python 21/21 และ JavaScript 26/26 ผ่าน ตรวจ NETPIE MQTT จริง รับ `emergency_unlock` 1 รายการ และ Export JSON/JSONL ผ่าน HTTP ได้ ดู [รายละเอียดและขอบเขตผล](evidence/2026-12-07-logger/run.md) ผลนี้แยกจากตัวอย่าง MOCK และผลฮาร์ดแวร์รายเคสในตารางเดิม

| ชุดตรวจ | ผล |
|---|---|
| Python payload checker | PASS 23/23 |
| Dashboard JavaScript และ DOM จำลอง | PASS 20/20 |
| Python HTTP bridge โดยจำลอง NETPIE | PASS 11/11 |
| Fixture และ mock preview | ตรวจผ่าน 1 Shadow และ 12 event รูปแบบถูกต้อง พบ ID ซ้ำ 0 รายการ |
| C++ store_forward กับ callback จำลอง | ส่งขณะ offline 0/12 และคงคิว 12 รายการ เมื่อกลับมาออนไลน์ส่ง 12/12 ตามลำดับ ข้อมูล JSON เดิมครบ เรียก flush ซ้ำได้ 0 รายการ เมื่อป้อน ID 101–122 เก็บ ID 103–122 |

คำสั่งสำหรับรันซ้ำจากโฟลเดอร์หลักของโปรเจกต์

```powershell
python -B -m unittest discover -s 4-dashboard-testing/test/automated
node --test 4-dashboard-testing/dashboard/web/tests/core.test.cjs 4-dashboard-testing/dashboard/web/tests/app.test.cjs
python -B -m unittest discover -s 4-dashboard-testing/dashboard/web/tests
python -B 4-dashboard-testing/test/tools/validate_payloads.py --mock 4-dashboard-testing/dashboard/mock-data.json
python -B 4-dashboard-testing/tools/mock_box.py --preview
```

## T01–T20

**MOCK** คือสถานการณ์ตัวอย่างจากการอ่านโค้ด ส่วน **รันบางส่วน** คือกรณีที่ชุดตรวจบนเครื่องครอบคลุมเฉพาะส่วนที่ระบุ ตัวเลขเวลาเป็นอินพุตหรือเวลาอ้างอิงของสถานการณ์จำลอง

| ID | การทดสอบ | อินพุตและผลตัวอย่าง MOCK | ผลตรวจบนเครื่อง |
|---|---|---|---|
| T01 | ล้มและเคลียร์ alarm | เริ่มนับ 15 วิ ตามด้วยวัด pulse ประมาณ 7 วิ ตัวอย่าง event ID 42 มี HR 110, SpO₂ 95, conf 91 เริ่ม fall_alarm เคลียร์หลัง 60 วิได้ ID 43, by=dashboard, after_s=60 กรณีใช้ปุ่มให้ by=button กรณีปล่อยครบ 600 วิให้ fall_unanswered | รันบางส่วน ผลตรวจ schema และ UI เคลียร์ alarm ผ่าน |
| T02 | ยกเลิกการล้ม | กดสั้นที่ 6 วิ ตัวอย่าง fall_cancelled ID 44, conf 82 กำไลหยุดสั่น กล่องไม่เริ่ม fall_alarm และไม่มี LINE ใน flow นี้ | MOCK |
| T03 | SOS | ปล่อยปุ่มที่ 3.2 วิ ข้าม countdown 15 วิ ตัวอย่าง sos ID 45, HR 92, SpO₂ 97 พร้อมเส้นทาง alarm และ LINE | MOCK |
| T04 | เตือนและรับยา | ตาราง 08:00, 12:00, 19:00 มื้อ 08:00 เตือนและปลดกลอน ตัวอย่าง ACK มี cmd bit0 แล้วกำไลสั่น 3 ครั้ง พบคนและเปิดฝา 2.2 วิ ณ 08:02 ได้ pill_taken ID 46, late_min=2 ฝาเปิด 1.9 วิหรือไม่มีคนให้ไม่เกิด event กลอนคงปลดจนหมดช่วงมื้อ | MOCK |
| T05 | พลาดมื้อยา | เริ่ม 12:00 ไม่พบคน 10 นาที → pill_escalate ครบ 30 นาที → pill_missed ID 47, slot 12:00 พร้อมคิวแจ้ง LINE | MOCK |
| T06 | เน็ตหลุดและระบายคิว | ป้อน 12 event mock โดยคง JSON เดิม เต็มคิวเมื่อเกิน 20 รายการและทิ้งเก่าสุด ตรวจ LINE ส่งช้าแยกจาก MQTT | รันบางส่วน คิว C++ ส่งคืน 12/12 ไม่มีการส่งซ้ำจากการ flush คิวว่าง |
| T07 | แบตต่ำ (ยกเลิกจากขอบเขต) | รุ่น USB ไม่มีระบบตรวจแบต; low_battery ใน fixture เป็น legacy สำหรับตรวจข้อมูลเท่านั้น | N/A — ใช้ไฟ USB |
| T08 | กำไล offline | รับ packet ที่ t=0 แล้วเงียบเกิน 180 วิ ตัวอย่าง ID 49 มี last_seen=1763171210 และตั้ง node1_online=false เมื่อได้ STATUS ใหม่ให้กลับออนไลน์ | MOCK |
| T09 | ปิดกำไล | ค้างปุ่ม 10 วิ ได้ node_power_off พร้อม d={} ในรุ่น USB (fixture ID 50 มี batt=63 เป็นตัวอย่าง legacy) และเข้าสู่ deep sleep การรับ POWER_OFF แยกจากการหมดเวลา offline | MOCK |
| T10 | ที่เก็บยาร้อนหรือชื้น | 33.5 °C และ RH 85% ต่อเนื่อง 10 นาที → storage_warn ID 51 และเข้าคิว LINE กลับที่ 29 °C และ RH 60% เพื่อเปิดให้เตือนครั้งถัดไป | MOCK |
| T11 | เซนเซอร์เสีย | ให้ DHT อ่าน NaN, ultrasonic timeout และ MAX30102 ไม่มีสัญญาณ คาดว่า DHT ข้ามค่า, person=false และ pulse ให้ 0 ค่า Shadow เดิมอาจค้างเมื่อ field ถูกละไว้ | รันบางส่วน ตรวจ zero/missing และการ merge ใน Dashboard ผ่าน |
| T12 | กล่อง reboot | สมมติคิว RAM มี 3 event และตาราง 08:00 ก่อนรีบูต หลังรีบูตคิวเหลือ 0 ตารางอ่านจาก Preferences ช่วง offline ยังต้องรอเวลาที่ใช้ได้ก่อนเตือนยา | MOCK |
| T13 | MQTT ใช้ไม่ได้ | ให้ callback ส่งคืน false ขณะ Wi-Fi สมมติว่ายังอยู่ คิว 12 รายการไม่ขยับ พอ callback กลับมา true ส่งคืนได้ครบ ตรวจ LINE แยกเป็นอีกบริการ | รันบางส่วน ทดสอบพฤติกรรมคิวผ่าน |
| T14 | AP หายและเปลี่ยน channel | ตั้ง AP จำลองช่อง 6 ปิดแล้วเปิดช่อง 11 คาดให้กำไลค้นช่องใหม่และ gateway ระบายคิวหลัง reconnect ค่า recovery ตัวอย่าง 12 วิ | MOCK |
| T15 | ตารางหรือคำสั่งผิด | 24:00, 08:60, string, JSON เสีย, เวลาซ้ำ และ 9 มื้อถูกปฏิเสธบนเว็บ ตารางว่างล้างตาราง ส่วน gateway โดยตรงกรองค่าผิดและเก็บไม่เกิน 8 ค่า มื้อที่เริ่มแล้วเดินต่อและ cmd ที่ไม่รู้จักถูกละเว้น | รันบางส่วน ตรวจ validation และ REST mock ผ่าน |
| T16 | Alarm ซ้อนเตือนยา | เริ่มมื้อ 08:00 แล้วรับ SOS 08:02 ให้ fall_alarm มีลำดับสูงกว่า ปุ่มแรกเคลียร์ fall ปุ่มถัดไป mute ยา กรณีไม่รับยาครบ 30 นาทีให้ pill_missed แม้มี alarm ซ้อน | MOCK |
| T17 | ขอบเวลาและ ACK | ปล่อยที่ 2,999/3,000 ms เทียบ SOS ค้างถึง 10,000 ms ให้ปิดเครื่อง ทดสอบฝาที่ 1,999/2,000 ms, countdown 15 วิ และส่ง seq/type ซ้ำหลัง ACK หาย คาดตอบ ACK ซ้ำโดยไม่เริ่ม alarm ใหม่ | MOCK |
| T18 | Dashboard และ Feed | ใช้ Shadow 3 node ตาราง 3 มื้อ ตั้ง alarm แล้วส่ง clear และอ่านสถานะกลับ รายการย้อนหลังใช้ตัวอย่างใน D01–D06 | รันบางส่วน ผ่าน JavaScript และ HTTP bridge mock |
| T19 | กลอนและปลดฉุกเฉิน | PWM ที่ GPIO14 ตั้งให้หยุดหลัง 1 วิ กดปุ่มค้าง 3 วิแล้วปล่อย → emergency_unlock ID 53, in_slot=false ฝาปิดต่อเนื่อง 5 วิจึงกลับตามสถานะมื้อ | MOCK |
| T20 | หลาย node | box_nodes=[1,2,3] node1 มี HR 78, SpO₂ 97 ส่วน node2/3 ไม่มีค่าสุขภาพ alarm จาก 1 และ 2 → box_alarm_nodes=[1,2] เคลียร์ → [] คำสั่งสั่นต้องตรวจด้วยว่า node ใดได้รับ ACK | รันบางส่วน Dashboard แยกข้อมูลแต่ละ node ผ่าน |

ตัวอย่าง payload ทั้ง 12 ชนิดมี id, ts, node และ d ใน [ชุดข้อมูลจำลอง](../dashboard/mock-data.json) ค่า timestamp ใน fixture ใช้ตรวจรูปแบบข้อมูล แต่ละ event เป็นตัวอย่างอิสระ กฎ LINE ในโค้ดรุ่น USB มี 7 ชนิด ได้แก่ fall_confirmed, sos, pill_missed, fall_acknowledged, node_offline, storage_warn และ fall_unanswered

fixture และ checker คงรองรับข้อมูล legacy รวม low_battery แต่ gateway รุ่น USB ไม่สร้าง event นี้ การทดสอบ hardware T06 จึงครอบคลุม 11 ชนิดที่ยังใช้งานจริง ข้อมูลแบต legacy ใน D01 เป็นเพียงผลตรวจซอฟต์แวร์เดิม ไม่ใช่งาน hardware ที่ต้องทำเพิ่ม


## D01–D06

| ID | อินพุตและผลตัวอย่าง MOCK | ผลตรวจบนเครื่อง |
|---|---|---|
| D01 | HR/SpO₂=0 → ไม่มีค่าให้อ่าน แบต legacy=0 → 0% node2/3 ไม่ยืมค่าสุขภาพของ node1 | PASS |
| D02 | gateway ขาดการติดต่อขณะที่ Shadow เดิมมี node1_online=true → ค่า cache แสดงเป็นข้อมูลค้าง | PASS ใน JavaScript mock |
| D03 | box_alarm_nodes=[1] ส่ง clear แล้วอ่าน Shadow กลับเป็น [] และ box_state=idle | PASS สำหรับ UI/REST mock การหยุด buzzer และ LINE มีสถานะ NOT RUN |
| D04 | เขียน [08:00,12:00] อ่านกลับตรง ล้างด้วย [] และปฏิเสธ 9 มื้อโดยไม่เขียน Cloud | PASS สำหรับ validation/REST mock การใช้ตารางกับ gateway มีสถานะ NOT RUN |
| D05 | ตัวอย่างวิธีตรวจ: เปิด NETPIE Feed เลือกช่วงย้อนหลัง 08:00–08:10 และ field node1_gyro_x ตรวจว่ากราฟหรือตารางแสดงข้อมูลในช่วงที่เลือกได้ บันทึกช่วงเวลา ชื่อ field และภาพหลักฐาน | MOCK สำหรับตัวอย่างขั้นตอน; รอกรอกผลจริงและแนบภาพหลักฐาน |
| D06 | ตัวอย่างวิธีตรวจ: เปิดเว็บบนคอมและจำลองจอมือถือ 390×844 px ลองเมนู สลับกำไล เปิด–ปิดหน้าต่างแก้ตาราง ตรวจปุ่มไม่ถูกบัง และ Export JSON จาก /mock แล้วเปิดอ่านไฟล์ที่มี source=demo | MOCK สำหรับตัวอย่างขั้นตอน; รอกรอกผลจริงพร้อมภาพและไฟล์ Export โดยระบุโหมดข้อมูลที่ใช้ |

ดู [ตัวอย่างตัวชี้วัด](metrics.md) และ [รอบภาคสนามจำลอง](field-test.md) สำหรับการคำนวณจากชุดตัวเลข MOCK
