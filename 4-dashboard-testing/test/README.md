# Test Case — SmartPillBox

## เลือกเอกสาร

| ต้องการทำอะไร | เปิดไฟล์ |
|---|---|
| ดูขอบเขต ขั้นตอน และเกณฑ์ผ่าน | [แผนทดสอบ](test-plan.md) |
| ลงมือทดสอบและกรอกค่ารายรอบ | [คู่มือและแบบบันทึก](test-run-guide.md) |
| ดูหรืออัปเดตสถานะล่าสุด | [ผลทดสอบ](test-results.md) |
| เปิดภาพและไฟล์แนบตาม Test ID | [ดัชนีหลักฐาน](evidence/Testcase/README.md) |
| ดูตัวเลขตัวอย่างเพื่อเตรียมรอบ | [สถานการณ์ตัวอย่าง](test-scenarios.md) |
| วัด mean/min/max และ uptime | [Metrics](metrics.md) / [Field test](field-test.md) |
| ตรวจโค้ดบนคอม | [Code testing](code-testing.md) |

## รายการ Test Case

| ID | การทดสอบ | ขั้นตอน / แบบกรอก | ผล / หลักฐาน |
|---|---|---|---|
| T01 | ล้ม → ยืนยัน | [เปิดคู่มือ](test-run-guide.md#t01) | [ผล](test-results.md#t01) · [ไฟล์แนบ](evidence/Testcase/README.md#t01) |
| T02 | ล้ม → กดยกเลิก | [เปิดคู่มือ](test-run-guide.md#t02) | [ผล](test-results.md#t02) · [ไฟล์แนบ](evidence/Testcase/README.md#t02) |
| T03 | SOS ค้าง 3 วิ | [เปิดคู่มือ](test-run-guide.md#t03) | [ผล](test-results.md#t03) · [ไฟล์แนบ](evidence/Testcase/README.md#t03) |
| T04 | ถึงเวลากินยา → กิน | [เปิดคู่มือ](test-run-guide.md#t04) | [ผล](test-results.md#t04) · [ไฟล์แนบ](evidence/Testcase/README.md#t04) |
| T05 | ลืมกินยา 30 นาที | [เปิดคู่มือ](test-run-guide.md#t05) | [ผล](test-results.md#t05) · [ไฟล์แนบ](evidence/Testcase/README.md#t05) |
| T06 | เน็ตหลุด → กลับมา | [เปิดคู่มือ](test-run-guide.md#t06) | [ผล](test-results.md#t06) · [ไฟล์แนบ](evidence/Testcase/README.md#t06) |
| T07 | แบตต่ำ (ยกเลิกจากขอบเขต) | [เปิดคู่มือ](test-run-guide.md#t07) | [ผล](test-results.md#t07) · [ไฟล์แนบ](evidence/Testcase/README.md#t07) |
| T08 | กำไลขาดการติดต่อ | [เปิดคู่มือ](test-run-guide.md#t08) | [ผล](test-results.md#t08) · [ไฟล์แนบ](evidence/Testcase/README.md#t08) |
| T09 | ปิดเครื่องกำไล | [เปิดคู่มือ](test-run-guide.md#t09) | [ผล](test-results.md#t09) · [ไฟล์แนบ](evidence/Testcase/README.md#t09) |
| T10 | ที่เก็บยาร้อน/ชื้น | [เปิดคู่มือ](test-run-guide.md#t10) | [ผล](test-results.md#t10) · [ไฟล์แนบ](evidence/Testcase/README.md#t10) |
| T11 | เซนเซอร์ไม่ตอบ / ค่าผิดปกติ | [เปิดคู่มือ](test-run-guide.md#t11) | [ผล](test-results.md#t11) · [ไฟล์แนบ](evidence/Testcase/README.md#t11) |
| T12 | กล่องไฟดับแล้วกลับมา | [เปิดคู่มือ](test-run-guide.md#t12) | [ผล](test-results.md#t12) · [ไฟล์แนบ](evidence/Testcase/README.md#t12) |
| T13 | Cloud ใช้ไม่ได้แต่ Wi-Fi ยังอยู่ | [เปิดคู่มือ](test-run-guide.md#t13) | [ผล](test-results.md#t13) · [ไฟล์แนบ](evidence/Testcase/README.md#t13) |
| T14 | Wi-Fi/AP หายและกลับมา | [เปิดคู่มือ](test-run-guide.md#t14) | [ผล](test-results.md#t14) · [ไฟล์แนบ](evidence/Testcase/README.md#t14) |
| T15 | ตารางยา / คำสั่งไม่ถูกต้อง | [เปิดคู่มือ](test-run-guide.md#t15) | [ผล](test-results.md#t15) · [ไฟล์แนบ](evidence/Testcase/README.md#t15) |
| T16 | Alarm ซ้อนกับเตือนยา | [เปิดคู่มือ](test-run-guide.md#t16) | [ผล](test-results.md#t16) · [ไฟล์แนบ](evidence/Testcase/README.md#t16) |
| T17 | ขอบเวลาและ ACK/retry | [เปิดคู่มือ](test-run-guide.md#t17) | [ผล](test-results.md#t17) · [ไฟล์แนบ](evidence/Testcase/README.md#t17) |
| T18 | Dashboard ↔ gateway และข้อมูลย้อนหลัง | [เปิดคู่มือ](test-run-guide.md#t18) | [ผล](test-results.md#t18) · [ไฟล์แนบ](evidence/Testcase/README.md#t18) |
| T19 | กลอนฝาและปลดฉุกเฉิน | [เปิดคู่มือ](test-run-guide.md#t19) | [ผล](test-results.md#t19) · [ไฟล์แนบ](evidence/Testcase/README.md#t19) |
| T20 | หลาย node และ alarm ซ้อน | [เปิดคู่มือ](test-run-guide.md#t20) | [ผล](test-results.md#t20) · [ไฟล์แนบ](evidence/Testcase/README.md#t20) |

T18 รวม D01–D06: ค่า 0/ไม่มีข้อมูล, offline, เคลียร์เหตุ, ตารางยา, Feed และการใช้งานเว็บ/Export ดู [ผลย่อย](test-results.md#dashboard-results) หรือเลือกจากสารบัญคู่มือ

## วิธีบันทึกให้ตรงกัน

1. เลือก Test ID และรอบย่อยจากคู่มือ กำหนด Run ID และบันทึกค่าที่ใช้จริง
2. เก็บหลักฐานใน `evidence/Testcase/Txx/<Run-ID>/` หรือโฟลเดอร์ Run ID ของ runner และใส่ลิงก์ให้ชัด
3. อัปเดตสถานะที่ `test-results.md` จุดเดียว แล้วระบุเงื่อนไขที่ยังไม่ตรวจในหมายเหตุ

| สถานะ | ใช้เมื่อ |
|---|---|
| PASS | ตรวจครบขอบเขตที่ระบุและได้ผลตามเกณฑ์ |
| FAIL | ลงมือทดสอบแล้วมีผลไม่ตรงเกณฑ์ |
| PARTIAL / รันบางส่วน | ตรวจได้เฉพาะบางขั้นหรือเฉพาะซอฟต์แวร์ |
| NOT RUN | ยังไม่ได้ทำรอบนั้น |
| BLOCKED | ต้องทดสอบ แต่มีข้อจำกัดที่ต้องแก้ก่อน |
| N/A | ไม่อยู่ในขอบเขต พร้อมเหตุผล; T07 ยกเลิกสำหรับรุ่น USB |
| รอยืนยัน | บันทึกเดิมไม่ตรงกันหรือข้อมูลยังไม่พอระบุสถานะ |

มี 19 เคสในขอบเขต USB โดยไม่รวม T07 ส่วน T08 ที่เดิมระบุ N/A ยังรอเหตุผลการยกเว้น ไม่สรุปอัตราผ่านรวมจนเคลียร์ขอบเขตและผล T01 ที่บันทึกไม่ตรงกัน
