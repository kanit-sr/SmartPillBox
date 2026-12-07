# การจัดเก็บหลักฐาน

[ดัชนีหลักฐาน T01–T20 และ D01–D06](Testcase/README.md) · [ผลทดสอบ](../test-results.md) · [หน้ารวม Test Case](../README.md)

หลักฐานรายเคสอยู่ใน `Testcase/Txx/` และ Dashboard อยู่ใน `Testcase/T18/Dxx/` รอบใหม่ใช้โฟลเดอร์ Run ID ใต้เคสนั้น ส่วนผล automated runner ยังคงโฟลเดอร์ `<Run-ID>/` ตามรูปแบบด้านล่าง รูปใน `Dashboard/` เป็นตำแหน่งเดิมที่เก็บไว้; ใช้ดัชนี Testcase สำหรับลิงก์งานปัจจุบัน

สร้างโฟลเดอร์ต่อรอบ เช่น `2026-11-21-bench-01/` และคัดลอก [RUN_TEMPLATE.md](RUN_TEMPLATE.md) ไปเป็น `run.md` ภายใน เก็บ build/commit และสิ่งที่จำลองก่อนเริ่ม

```text
<Run-ID>/
  run.md
  mqtt-raw.log          ต้นฉบับจากเครื่องมือบันทึก
  mqtt.jsonl            ข้อมูลที่จัดรูปแบบเพื่อให้ checker อ่านได้
  queued-events.json    event ที่บันทึกเข้าคิวจาก gateway เป็นแหล่งอิสระ
  sensor-serial.log
  gateway-serial.log
  feed-raw.json         ผล query พร้อมช่วงเวลา/จำนวนจุดใน run.md
  metrics-raw.jsonl     ค่าที่วัดจริงทีละตัวอย่าง ไม่ใช่เฉพาะค่าเฉลี่ย
  screenshots/
  checker-output.txt
```

รายการนี้เป็นรูปแบบที่แนะนำ ยังไม่ได้สร้างหรืออ้างว่ามีหลักฐานดังกล่าวจริง เก็บภาพ/คลิปโดยตั้งชื่อ Test ID และเวลา ใส่ลิงก์ relative ใน `test-results.md` และ `metrics.md` ข้อมูลที่เปลี่ยนหน่วยหรือจัดรูปแบบต้องเก็บต้นฉบับไว้คู่กัน และบันทึกวิธีแปลง

## MQTT log สำหรับ checker

UTF-8 JSON Lines หนึ่ง JSON object ต่อบรรทัด ใช้หนึ่ง gateway และหนึ่ง boot/session ต่อไฟล์:

```json
{"received_at":"2026-11-21T08:00:00+07:00","topic":"@shadow/data/update","payload":{"data":{"node1_hr":78,"node1_spo2":97,"node1_state":0,"node1_online":true}}}
{"received_at":"2026-11-21T08:00:01+07:00","topic":"@msg/spb/event","payload":{"ev":"sos","ts":1795222800,"id":1,"node":1,"d":{"hr":92,"spo2":97}}}
```

นี่คือตัวอย่าง MOCK ไม่ใช่ผลจริง `received_at` เป็นเวลาเครื่องบันทึกรับข้อความพร้อม timezone; `payload.ts` เป็นเวลาที่เกิดเหตุจริงจาก gateway หน่วย seconds ไม่แทนกัน `payload` เป็น object หรือ JSON string ได้

checker รับเฉพาะ `@msg/spb/event` และ `@shadow/data/update` เก็บ topic อื่นใน raw log และคัดเฉพาะสองชนิดนี้ลงไฟล์ที่ใช้ตรวจ ข้อมูล Shadow update อาจต้องเก็บจาก MQTT publish log ฝั่ง gateway เพราะการ subscribe ฝั่ง cloud ไม่จำเป็นต้องเห็น topic ที่ส่งเข้าระบบโดยตรง ห้ามเปลี่ยน response topic ให้ดูเหมือนเป็น publish ดิบโดยไม่บันทึกการแปลง

## Event ที่คาดว่าจะส่งย้อนหลัง

ตัวบันทึกใน Dashboard เก็บเหตุจริงที่รับได้ลง `dashboard/web/data/events.sqlite3` และส่งออกจากปุ่ม Export JSON ได้ เมื่อเชื่อมเว็บแล้ว เปิด `/api/events/export.jsonl` เพื่อรับ JSONL ที่จัดรูปแบบเป็น `received_at/topic/payload` ตามด้านบน รายการเรียงตามลำดับรับ ไม่มี Shadow update และตัดข้อความ payload ซ้ำแล้ว จึง **ห้ามใช้ไฟล์นี้วัดจำนวน MQTT delivery ซ้ำ** ให้ใช้ raw traffic log แยกสำหรับการตรวจนั้น เก็บ JSON export ที่มี `recorder_history` คู่กันเพื่อตรวจช่วงขาดการเชื่อมต่อ

Export รวมหลายรอบได้ แต่ checker ต้องใช้หนึ่ง gateway/boot ต่อไฟล์ ให้แยกตามเวลาเริ่ม–จบที่จดจากต้นทางก่อนตรวจ และเก็บไฟล์รวมต้นฉบับไว้ด้วย การทดสอบ recorder แบบ offline ใช้ฐานข้อมูลชั่วคราว ไม่ปะปนกับประวัติจริง

`queued-events.json` ใช้ JSON array ของ `ev/ts/id/node/d` ที่ gateway บันทึกก่อนส่ง จาก serial/debug queue export ที่คงต้นฉบับไว้ ตัวอย่างรูปแบบ:

```json
[{"ev":"sos","ts":1795222800,"id":1,"node":1,"d":{"hr":92,"spo2":97}}]
```

รายการคาดหมายต้องสร้างจากฝั่งต้นทางก่อนตรวจ log ปลายทาง สำหรับ T06/T13 ให้บันทึกเวลาตัด/คืนเครือข่าย คิวต้น/ปลาย และจำนวนเหตุที่ต้องได้ ห้ามใช้ mock ในไฟล์นี้แล้วอ้างว่าเป็นหลักฐาน HARDWARE

## ข้อมูลที่ใช้ประกอบตัวชี้วัด

- Latency: sample ID, จุดเริ่ม/สิ้นสุด, เวลา/หน่วย, วิธี sync และ error ของนาฬิกา
- Packet delivery: source MAC, boot/session, seq, type, เวลา TX/RX, จำนวน retry และ channel
- AI: sample/session ID, ground truth, prediction, model version; แยกข้อมูลฝึก/ทดสอบ
- Power: mode, กระแส/แรงดัน, เครื่องมือ, sampling interval, เวลาเริ่ม/จบและแหล่งจ่าย USB (ความจุ/อายุแบตเป็น N/A)
- Field test: start/end, sample interval, outage/unknown interval, recovery และผู้บันทึก

เก็บเฉพาะข้อมูลที่ใช้ตรวจงาน หลีกเลี่ยง token, secret, Wi-Fi password และข้อมูลผู้ทดลองที่ระบุตัวตนใน repo ตามข้อกำหนดการส่งงาน

## ผลทดสอบบนคอมอัตโนมัติ

รัน `python -B 4-dashboard-testing/test/tools/run_checks.py` เพื่อสร้างรอบใหม่พร้อม run.md, manifest.json และ output ของแต่ละชุด เวลารอบเป็น Asia/Bangkok ผล hardware และ metrics ยังต้องลงจากการทดลองจริง

คิวก่อนมี NTP เก็บ ts=0 และ ms ภายใน เมื่อส่งจริงจะคำนวณ ts ใหม่ จึงต้องเก็บ mapping เวลาจาก log หากใช้ --expected-events ให้ใช้รูปแบบ event ปลายทางหลังแปลงเวลา พร้อมบันทึกวิธีแปลงและต้นฉบับไว้
