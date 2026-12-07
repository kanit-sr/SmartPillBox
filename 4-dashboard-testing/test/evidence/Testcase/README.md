# ดัชนีหลักฐาน Test Case

[หน้ารวมการทดสอบ](../../README.md) · [แผน](../../test-plan.md) · [ผล](../../test-results.md) · [คู่มือ](../../test-run-guide.md)

ไฟล์แนบเรียงตาม `T01`–`T20`; ภาพ Dashboard อยู่ใต้ `T18/D01`–`T18/D06` รายการนี้แสดงไฟล์ที่มีอยู่ ไม่ใช่การรับรองว่าแต่ละภาพครอบคลุมเงื่อนไขทดสอบครบแล้ว เก็บชื่อไฟล์เดิมไว้เพื่อรักษาการอ้างอิง

| ID | การทดสอบ | จำนวนไฟล์แนบ |
|---|---|---|
| [T01](#t01) | ล้ม → ยืนยัน | 1 |
| [T02](#t02) | ล้ม → กดยกเลิก | 1 |
| [T03](#t03) | SOS ค้าง 3 วิ | 1 |
| [T04](#t04) | ถึงเวลากินยา → กิน | 1 |
| [T05](#t05) | ลืมกินยา 30 นาที | 1 |
| [T06](#t06) | เน็ตหลุด → กลับมา | 0 |
| [T07](#t07) | แบตต่ำ (ยกเลิกจากขอบเขต) | 0 |
| [T08](#t08) | กำไลขาดการติดต่อ | 0 |
| [T09](#t09) | ปิดเครื่องกำไล | 2 |
| [T10](#t10) | ที่เก็บยาร้อน/ชื้น | 2 |
| [T11](#t11) | เซนเซอร์ไม่ตอบ / ค่าผิดปกติ | 6 |
| [T12](#t12) | กล่องไฟดับแล้วกลับมา | 1 |
| [T13](#t13) | Cloud ใช้ไม่ได้แต่ Wi-Fi ยังอยู่ | 2 |
| [T14](#t14) | Wi-Fi/AP หายและกลับมา | 1 |
| [T15](#t15) | ตารางยา / คำสั่งไม่ถูกต้อง | 4 |
| [T16](#t16) | Alarm ซ้อนกับเตือนยา | 1 |
| [T17](#t17) | ขอบเวลาและ ACK/retry | 1 |
| [T18](#t18) | Dashboard ↔ gateway และข้อมูลย้อนหลัง | 24 |
| [T19](#t19) | กลอนฝาและปลดฉุกเฉิน | 1 |
| [T20](#t20) | หลาย node และ alarm ซ้อน | 2 |

<a id="t01"></a>

## T01 — ล้ม → ยืนยัน

[วิธีทดสอบ](../../test-run-guide.md#t01) · [ผลที่บันทึก](../../test-results.md#t01)

- [fall.png](T01/fall.png)

<a id="t02"></a>

## T02 — ล้ม → กดยกเลิก

[วิธีทดสอบ](../../test-run-guide.md#t02) · [ผลที่บันทึก](../../test-results.md#t02)

- [fall_cancelled.png](T02/fall_cancelled.png)

<a id="t03"></a>

## T03 — SOS ค้าง 3 วิ

[วิธีทดสอบ](../../test-run-guide.md#t03) · [ผลที่บันทึก](../../test-results.md#t03)

- [image.png](T03/image.png)

<a id="t04"></a>

## T04 — ถึงเวลากินยา → กิน

[วิธีทดสอบ](../../test-run-guide.md#t04) · [ผลที่บันทึก](../../test-results.md#t04)

- [Take_pill'.png](T04/Take_pill%27.png)

<a id="t05"></a>

## T05 — ลืมกินยา 30 นาที

[วิธีทดสอบ](../../test-run-guide.md#t05) · [ผลที่บันทึก](../../test-results.md#t05)

- [Line.png](T05/Line.png)

<a id="t06"></a>

## T06 — เน็ตหลุด → กลับมา

[วิธีทดสอบ](../../test-run-guide.md#t06) · [ผลที่บันทึก](../../test-results.md#t06)

ยังไม่มีไฟล์แนบรายเคสในโฟลเดอร์นี้; เพิ่มหลักฐานที่มี Test ID และ Run ID เมื่อพร้อม

<a id="t07"></a>

## T07 — แบตต่ำ (ยกเลิกจากขอบเขต)

[วิธีทดสอบ](../../test-run-guide.md#t07) · [ผลที่บันทึก](../../test-results.md#t07)

N/A สำหรับรุ่น USB จึงไม่ต้องแนบผลแบตเตอรี่

<a id="t08"></a>

## T08 — กำไลขาดการติดต่อ

[วิธีทดสอบ](../../test-run-guide.md#t08) · [ผลที่บันทึก](../../test-results.md#t08)

ยังไม่มีไฟล์แนบรายเคสในโฟลเดอร์นี้; เพิ่มหลักฐานที่มี Test ID และ Run ID เมื่อพร้อม

<a id="t09"></a>

## T09 — ปิดเครื่องกำไล

[วิธีทดสอบ](../../test-run-guide.md#t09) · [ผลที่บันทึก](../../test-results.md#t09)

- [Netpie.png](T09/Netpie.png)
- [Off.png](T09/Off.png)

<a id="t10"></a>

## T10 — ที่เก็บยาร้อน/ชื้น

[วิธีทดสอบ](../../test-run-guide.md#t10) · [ผลที่บันทึก](../../test-results.md#t10)

- [Line.png](T10/Line.png)
- [Web.png](T10/Web.png)

<a id="t11"></a>

## T11 — เซนเซอร์ไม่ตอบ / ค่าผิดปกติ

[วิธีทดสอบ](../../test-run-guide.md#t11) · [ผลที่บันทึก](../../test-results.md#t11)

- [0x01.png](T11/0x01.png)
- [0x02.png](T11/0x02.png)
- [0x03.png](T11/0x03.png)
- [0x04.png](T11/0x04.png)
- [0x05.png](T11/0x05.png)
- [0x06.png](T11/0x06.png)

<a id="t12"></a>

## T12 — กล่องไฟดับแล้วกลับมา

[วิธีทดสอบ](../../test-run-guide.md#t12) · [ผลที่บันทึก](../../test-results.md#t12)

- [ShutdownBox.png](T12/ShutdownBox.png)

<a id="t13"></a>

## T13 — Cloud ใช้ไม่ได้แต่ Wi-Fi ยังอยู่

[วิธีทดสอบ](../../test-run-guide.md#t13) · [ผลที่บันทึก](../../test-results.md#t13)

- [Line.png](T13/Line.png)
- [Netpie.png](T13/Netpie.png)

<a id="t14"></a>

## T14 — Wi-Fi/AP หายและกลับมา

[วิธีทดสอบ](../../test-run-guide.md#t14) · [ผลที่บันทึก](../../test-results.md#t14)

- [Netpie.png](T14/Netpie.png)

<a id="t15"></a>

## T15 — ตารางยา / คำสั่งไม่ถูกต้อง

[วิธีทดสอบ](../../test-run-guide.md#t15) · [ผลที่บันทึก](../../test-results.md#t15)

- [8.png](T15/8.png)
- [9.png](T15/9.png)
- [clear.png](T15/clear.png)
- [cleared.png](T15/cleared.png)

<a id="t16"></a>

## T16 — Alarm ซ้อนกับเตือนยา

[วิธีทดสอบ](../../test-run-guide.md#t16) · [ผลที่บันทึก](../../test-results.md#t16)

- [Alarm-sos.png](T16/Alarm-sos.png)

<a id="t17"></a>

## T17 — ขอบเวลาและ ACK/retry

[วิธีทดสอบ](../../test-run-guide.md#t17) · [ผลที่บันทึก](../../test-results.md#t17)

- [Result.png](T17/Result.png)

<a id="t18"></a>

## T18 — Dashboard ↔ gateway และข้อมูลย้อนหลัง

[วิธีทดสอบ](../../test-run-guide.md#t18) · [ผลที่บันทึก](../../test-results.md#t18)

<a id="d01"></a>

### D01

- [node1_0.png](T18/D01/node1_0.png)
- [node1_86_96.png](T18/D01/node1_86_96.png)
- [node2.png](T18/D01/node2.png)

<a id="d02"></a>

### D02

- [before.png](T18/D02/before.png)
- [gateway_off.png](T18/D02/gateway_off.png)
- [network.png](T18/D02/network.png)
- [node_off.png](T18/D02/node_off.png)

<a id="d03"></a>

### D03

- [after.png](T18/D03/after.png)
- [before.png](T18/D03/before.png)

<a id="d04"></a>

### D04

- [0_schedule.png](T18/D04/0_schedule.png)
- [1_netpie.png](T18/D04/1_netpie.png)
- [1_sche_web.png](T18/D04/1_sche_web.png)
- [24.00_reject.png](T18/D04/24.00_reject.png)
- [8_netpie.png](T18/D04/8_netpie.png)
- [8_sche_web.png](T18/D04/8_sche_web.png)
- [9_reject.png](T18/D04/9_reject.png)
- [after_reboost.png](T18/D04/after_reboost.png)
- [before_reboot.png](T18/D04/before_reboot.png)
- [duplicate.png](T18/D04/duplicate.png)

<a id="d05"></a>

### D05

- [node1_acc_x.png](T18/D05/node1_acc_x.png)

<a id="d06"></a>

### D06

- [connect_reject.png](T18/D06/connect_reject.png)
- [edit_time.png](T18/D06/edit_time.png)
- [log.png](T18/D06/log.png)
- [mobile.png](T18/D06/mobile.png)

ภาพ `netpie.png` ที่เคยอ้างใน D03 ไม่พบในไฟล์ปัจจุบัน; มีเฉพาะ before.png และ after.png

<a id="t19"></a>

## T19 — กลอนฝาและปลดฉุกเฉิน

[วิธีทดสอบ](../../test-run-guide.md#t19) · [ผลที่บันทึก](../../test-results.md#t19)

- [image.png](T19/image.png)

<a id="t20"></a>

## T20 — หลาย node และ alarm ซ้อน

[วิธีทดสอบ](../../test-run-guide.md#t20) · [ผลที่บันทึก](../../test-results.md#t20)

- [after.png](T20/after.png)
- [before.png](T20/before.png)

## รูปแบบการเพิ่มหลักฐาน

ใช้ `Txx/<Run-ID>/` สำหรับรอบใหม่ และ `T18/Dxx/<Run-ID>/` สำหรับ Dashboard บันทึกวันเวลา เงื่อนไข และไฟล์ Serial/MQTT/วิดีโอใน [RUN_TEMPLATE](../RUN_TEMPLATE.md) ภาพใน `../Dashboard/` เป็นตำแหน่งเดิมที่ยังเก็บไว้; ลิงก์งานปัจจุบันใช้ Testcase/T18 เพื่อให้รวมกับ Test ID
