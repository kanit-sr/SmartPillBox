# ผลทดสอบ SmartPillBox

[หน้ารวม Test Case](README.md) · [แผนทดสอบ](test-plan.md) · [คู่มือและแบบบันทึก](test-run-guide.md) · [ดัชนีหลักฐาน](evidence/Testcase/README.md)

ขอบเขตรุ่น USB มี 19 เคสหลัก โดยคง T07 เป็น **N/A — ไม่มีแบตเตอรี่** ไม่รวม T07 ในตัวหารและไม่นับเป็น PASS สถานะด้านล่างรวบรวมจากบันทึกของผู้ทดสอบที่มีอยู่ การจัดเอกสารครั้งนี้ไม่ได้รันทดสอบอุปกรณ์ซ้ำหรือยืนยันความครบของแต่ละภาพ

ใช้ตารางนี้เป็นจุดบันทึกสถานะกลาง แผนทดสอบและคู่มือเชื่อมมาที่นี่; แบบฟอร์มรอบใหม่ที่ยังว่างในคู่มือไม่ใช่การเปลี่ยนผลรอบเดิม

## ผลรายเคส T01–T20

| ID | การทดสอบ | สถานะที่บันทึก | ขอบเขต / หมายเหตุ | หลักฐานที่มี |
|---|---|---|---|---|
| <a id="t01"></a>[T01](test-run-guide.md#t01) | ล้ม → ยืนยัน | รอยืนยัน: PASS / PARTIAL | แผนเดิมระบุ PASS; ผลเดิมระบุ “รันบางส่วน ผลตรวจ schema และ UI เคลียร์ alarm ผ่าน” คงทั้งสองบันทึกไว้ รอยืนยันขอบเขต | [1 ไฟล์](evidence/Testcase/README.md#t01) |
| <a id="t02"></a>[T02](test-run-guide.md#t02) | ล้ม → กดยกเลิก | PASS | คงสถานะที่ผู้ทดสอบบันทึก; ดูเงื่อนไขและข้อมูลรายรอบในคู่มือ | [1 ไฟล์](evidence/Testcase/README.md#t02) |
| <a id="t03"></a>[T03](test-run-guide.md#t03) | SOS ค้าง 3 วิ | PASS | คงสถานะที่ผู้ทดสอบบันทึก; ดูเงื่อนไขและข้อมูลรายรอบในคู่มือ | [1 ไฟล์](evidence/Testcase/README.md#t03) |
| <a id="t04"></a>[T04](test-run-guide.md#t04) | ถึงเวลากินยา → กิน | PASS | คงสถานะที่ผู้ทดสอบบันทึก; ดูเงื่อนไขและข้อมูลรายรอบในคู่มือ | [1 ไฟล์](evidence/Testcase/README.md#t04) |
| <a id="t05"></a>[T05](test-run-guide.md#t05) | ลืมกินยา 30 นาที | PASS | คงสถานะที่ผู้ทดสอบบันทึก; ดูเงื่อนไขและข้อมูลรายรอบในคู่มือ | [1 ไฟล์](evidence/Testcase/README.md#t05) |
| <a id="t06"></a>[T06](test-run-guide.md#t06) | เน็ตหลุด → กลับมา | PASS | รันบางส่วน คิว C++ ส่งคืน 12/12 ไม่มีการส่งซ้ำจากการ flush คิวว่าง | ยังไม่มีไฟล์แนบรายเคส |
| <a id="t07"></a>[T07](test-run-guide.md#t07) | แบตต่ำ (ยกเลิกจากขอบเขต) | N/A | รุ่น USB ยกเลิกแบตเตอรี่; ตัด PASS ที่เกินคอลัมน์ในตารางเดิมออกตามขอบเขต ไม่นับเป็นผลผ่าน | ยังไม่มีไฟล์แนบรายเคส |
| <a id="t08"></a>[T08](test-run-guide.md#t08) | กำไลขาดการติดต่อ | N/A ตามแผน — รอเหตุผล | แผนเดิมระบุ N/A แต่ตารางผลเดิมเว้นว่าง; ยังอยู่ใน 19 เคสของรุ่น USB จนกว่าจะยืนยันเหตุผลการยกเว้น | ยังไม่มีไฟล์แนบรายเคส |
| <a id="t09"></a>[T09](test-run-guide.md#t09) | ปิดเครื่องกำไล | PASS | คงสถานะที่ผู้ทดสอบบันทึก; ดูเงื่อนไขและข้อมูลรายรอบในคู่มือ | [2 ไฟล์](evidence/Testcase/README.md#t09) |
| <a id="t10"></a>[T10](test-run-guide.md#t10) | ที่เก็บยาร้อน/ชื้น | PASS | คงสถานะที่ผู้ทดสอบบันทึก; ดูเงื่อนไขและข้อมูลรายรอบในคู่มือ | [2 ไฟล์](evidence/Testcase/README.md#t10) |
| <a id="t11"></a>[T11](test-run-guide.md#t11) | เซนเซอร์ไม่ตอบ / ค่าผิดปกติ | PASS | รันบางส่วน ตรวจ zero/missing และการ merge ใน Dashboard ผ่าน | [6 ไฟล์](evidence/Testcase/README.md#t11) |
| <a id="t12"></a>[T12](test-run-guide.md#t12) | กล่องไฟดับแล้วกลับมา | PASS | คงสถานะที่ผู้ทดสอบบันทึก; ดูเงื่อนไขและข้อมูลรายรอบในคู่มือ | [1 ไฟล์](evidence/Testcase/README.md#t12) |
| <a id="t13"></a>[T13](test-run-guide.md#t13) | Cloud ใช้ไม่ได้แต่ Wi-Fi ยังอยู่ | PASS | รันบางส่วน ทดสอบพฤติกรรมคิวผ่าน | [2 ไฟล์](evidence/Testcase/README.md#t13) |
| <a id="t14"></a>[T14](test-run-guide.md#t14) | Wi-Fi/AP หายและกลับมา | PASS | คงสถานะที่ผู้ทดสอบบันทึก; ดูเงื่อนไขและข้อมูลรายรอบในคู่มือ | [1 ไฟล์](evidence/Testcase/README.md#t14) |
| <a id="t15"></a>[T15](test-run-guide.md#t15) | ตารางยา / คำสั่งไม่ถูกต้อง | PASS | รันบางส่วน ตรวจ validation และ REST | [4 ไฟล์](evidence/Testcase/README.md#t15) |
| <a id="t16"></a>[T16](test-run-guide.md#t16) | Alarm ซ้อนกับเตือนยา | PASS | คงสถานะที่ผู้ทดสอบบันทึก; ดูเงื่อนไขและข้อมูลรายรอบในคู่มือ | [1 ไฟล์](evidence/Testcase/README.md#t16) |
| <a id="t17"></a>[T17](test-run-guide.md#t17) | ขอบเวลาและ ACK/retry | PASS | คงสถานะที่ผู้ทดสอบบันทึก; ดูเงื่อนไขและข้อมูลรายรอบในคู่มือ | [1 ไฟล์](evidence/Testcase/README.md#t17) |
| <a id="t18"></a>[T18](test-run-guide.md#t18) | Dashboard ↔ gateway และข้อมูลย้อนหลัง | PASS เฉพาะ D01–D06 | ผู้ทดสอบยืนยัน 2026-12-07; รอบไม่ตรวจ LINE และใช้จอมือถือจำลอง 390×844 px | [24 ไฟล์](evidence/Testcase/README.md#t18) |
| <a id="t19"></a>[T19](test-run-guide.md#t19) | กลอนฝาและปลดฉุกเฉิน | PASS | คงสถานะที่ผู้ทดสอบบันทึก; ดูเงื่อนไขและข้อมูลรายรอบในคู่มือ | [1 ไฟล์](evidence/Testcase/README.md#t19) |
| <a id="t20"></a>[T20](test-run-guide.md#t20) | หลาย node และ alarm ซ้อน | PASS | รันบางส่วน Dashboard แยกข้อมูลแต่ละ node ผ่าน | [2 ไฟล์](evidence/Testcase/README.md#t20) |

### จุดที่ต้องยืนยันจากบันทึกเดิม

- **T01:** แผนระบุ PASS แต่ผลเดิมระบุว่ารันบางส่วน จึงยังไม่รวมสองข้อความเป็นผลผ่านครบเคส
- **T08:** คง N/A ตามแผนไว้ แต่ต้องระบุเหตุผลหรือเติมผลทดสอบ เพราะการตรวจ node offline ยังอยู่ในขอบเขต USB
- **T06, T11, T13, T15 และ T20:** คง PASS ที่ผู้ทดสอบเติมไว้ พร้อมรายละเอียดผลซอฟต์แวร์บางส่วนเดิม ไม่ใช้ผลบนคอมแทนหลักฐานอุปกรณ์

สถานการณ์และตัวเลขตัวอย่างเดิมย้ายไป [test-scenarios.md](test-scenarios.md) เพื่อให้อ่านผลจริงและตัวอย่างแยกกันได้

<a id="dashboard-results"></a>

## ผลย่อย D01–D06 ภายใต้ T18

### ผลล่าสุดที่ผู้ทดสอบยืนยัน — 2026-12-07

**PASS 6/6** รายละเอียดและภาพหลักฐานอยู่ใน [คู่มือที่กรอกผลแล้ว](test-run-guide.md) ตารางนี้สรุปตามบันทึกเดิมและคำยืนยันของผู้ทดสอบ ไม่ใช่การรันซ้ำโดยผู้ช่วย

| ID | ผลที่บันทึก | สถานะ |
|---|---|---|
| <a id="d01"></a>[D01](test-run-guide.md#d01) | ตรวจ node1/node2; node1 HR/SpO₂ 86/96 และกรณี 0/0 แสดงไม่มีค่า; node2 แสดงไม่มีค่าสุขภาพ | PASS |
| <a id="d02"></a>[D02](test-run-guide.md#d02) | ตรวจการขาดการติดต่อของ browser/gateway/node และ POWER_OFF ตามบันทึกในคู่มือ | PASS |
| <a id="d03"></a>[D03](test-run-guide.md#d03) | เคลียร์ alarm จาก `[2,1]` เป็น `[]` พร้อมตรวจผลที่กล่อง | PASS |
| <a id="d04"></a>[D04](test-run-guide.md#d04) | ตรวจ 0/1/8 มื้อ ปฏิเสธ 9 มื้อและเวลาเสีย/ซ้ำ; หลัง reboot บันทึกมื้อ 17:15:00 และเริ่มเตือน 17:15:01 | PASS |
| <a id="d05"></a>[D05](test-run-guide.md#d05) | เปิดดูข้อมูลย้อนหลัง `node1_acc_x` ช่วง 16:46–17:46 ได้ | PASS |
| <a id="d06"></a>[D06](test-run-guide.md#d06) | Chrome จอคอม 1920×1080 และจอมือถือจำลอง 390×844; เมนู สลับกำไล แก้ตาราง และ Export เปิดอ่านได้ | PASS |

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

fixture และ checker รองรับ `low_battery` แบบ legacy แต่ gateway รุ่น USB ไม่สร้าง event นี้ การทดสอบ T06 จึงใช้ event 11 ชนิดในรุ่น USB ส่วน 12 event ใน fixture ใช้ตรวจข้อมูลซอฟต์แวร์

## ผลสมรรถนะล่าสุด

| ตัวชี้วัด | วิธี / จำนวนที่ระบุ | เป้าทีม | ผลที่รายงาน |
|---|---|---|---|
| Packet delivery rate กำไล → กล่อง | STATUS 100 packet × 3 รอบต่อระยะ; นับ RX ไม่ซ้ำที่จับคู่ TX ได้จาก Serial | ≥95% | 5 m: mean 96%, min 95%, max 97%; 10 m: mean 95.5%, min 95%, max 96% |
| End-to-end latency ล้ม → LINE | วิดีโอจากจุดกระแทกถึงข้อความขึ้นโทรศัพท์ 10 ครั้ง รวม countdown 15 s | ≤25 s | Mean 23.5 s, min 22 s, max 25 s |
| Latency trigger → actuator | FALL_CONFIRMED → buzzer / ถึงเวลายา → servo; timestamp ใน Serial | <1 s | Mean 0.18 s, min 0.12 s, max 0.24 s; รอ n และผลแยกเส้นทาง |
| AI | ระบุ FallAllD S13–S15 ใน Edge Impulse และท่าล้ม/กิจกรรมปกติของผู้ทดสอบ | Accuracy ≥90% | Accuracy 97.6%, precision 97%, recall 97%; รอผลแยกชุดและ TP/TN/FP/FN |
| Uptime | ระบุเปิดต่อเนื่อง ≥24 ชม. ดู Feed และ node online | ≥99% | 99.44%; ทดสอบที่บ้านสมาชิก; รอเวลาเริ่ม/จบและ up/down/unknown |

หมายเหตุ PDR 10 m: คงค่า 95.5% ตามสรุปที่รายงาน แต่ถ้าส่ง 100 packet ครบ 3 รอบจะได้จำนวนรับรวม 286.5 จาก 300 packet ซึ่งไม่ใช่จำนวนเต็ม จึงต้องตรวจ TX/RX หรือจำนวนรอบจริงก่อนยืนยันฐานคำนวณ ดู [metrics.md](metrics.md)
