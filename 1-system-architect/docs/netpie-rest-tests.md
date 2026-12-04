# NETPIE REST tests (Feed timestamp)

> เทส 2 เรื่องที่กฎ "1 packet = 1 message" ใน [netpie-schema.md](netpie-schema.md) พึ่งอยู่ รันใน PowerShell
> อ้างอิง: https://docs.netpie.io/device-api.html, https://docs.netpie.io/mqtt-api.html, https://docs.netpie.io/device-config.html

## ก่อนเริ่ม

- ใช้ **PUT** เขียน shadow เท่านั้น (PUT = merge เฉพาะ field ที่ส่ง) **ห้ามใช้ POST** เพราะ POST = เขียนทับทั้ง shadow (`box_schedule` และ field อื่นจะหายหมด)
- ใช้ `node2_state` / `node3_state` (node จำลอง) เป็นตัวเทส ไม่แตะ field ของ node 1 เพื่อไม่ให้จุดเทสไปปนข้อมูลกำไลจริงที่ใช้วิเคราะห์ จุดเทสจะอยู่ใน Feed 30 วัน จดเวลาที่เทสไว้ในตารางผลด้านล่าง
- ห้ามวาง Token ลงในแชตหรือ commit ลง git

```powershell
$cid = "<ClientID>"
$h = @{ Authorization = "Device ${cid}:<Token>" }
$shadow = "https://api.netpie.io/v2/device/shadow/data"
$feed = "https://ds.netpie.io/feed/api/v1/datapoints/query"
```

ฟังก์ชันอ่าน Feed ย้อนหลัง 10 นาที แสดง 3 จุดล่าสุดของแต่ละ field พร้อมเวลา (ms และเวลาเครื่อง)

```powershell
function Get-FeedLast {
  $q = @"
{"start_relative":{"value":10,"unit":"minutes"},
 "metrics":[{"name":"$cid","tags":{"attr":["node2_state","node3_state"]},
             "group_by":[{"name":"tag","tags":["attr"]}]}]}
"@
  $r = Invoke-RestMethod -Method Post -Uri $feed -Headers $h -ContentType "application/json" -Body $q
  foreach ($s in $r.queries[0].results) {
    foreach ($v in ($s.values | Select-Object -Last 3)) {
      [pscustomobject]@{ field = $s.tags.attr[0]; ts = $v[0]; time = [DateTimeOffset]::FromUnixTimeMilliseconds($v[0]).LocalDateTime; value = $v[1] }
    }
  }
}
```

## เทส 1: field ใน message เดียวกันได้เวลาเดียวกันใน Feed ไหม

```powershell
Invoke-RestMethod -Method Put -Uri $shadow -Headers $h -ContentType "application/json" -Body '{"data":{"node2_state":0,"node3_state":0}}'
```

รอ ~5 วิ แล้ว

```powershell
Get-FeedLast
```

ผ่าน = จุดล่าสุดของ `node2_state` กับ `node3_state` มี `ts` **เท่ากันทุกหลัก** (แปลว่า IMU / state / conf ที่ส่งใน message เดียวกันจะอยู่แถวเดียวกันใน Feed)

## เทส 2: ใส่ timestamp เองได้ไหม และ shadow ยังอัปเดตไหม

ส่ง `node3_state` = 4 พร้อมเวลาย้อนหลัง 2 นาที (4 เป็นค่าที่มองเห็นง่าย เดี๋ยวตั้งกลับเป็น 0)

**2a. เขียนครั้งเดียวพร้อม `timestamp`** (เอกสารบอกว่าใช้ได้กับ MQTT `@shadow/data/update` ส่วน REST เอกสารไม่ได้บอก จึงต้องเทส)

```powershell
$ts = [DateTimeOffset]::UtcNow.ToUnixTimeMilliseconds() - 120000
Invoke-RestMethod -Method Put -Uri $shadow -Headers $h -ContentType "application/json" -Body "{`"data`":{`"node3_state`":4},`"timestamp`":$ts}"
```

```powershell
Get-FeedLast
```

```powershell
(Invoke-RestMethod -Method Get -Uri $shadow -Headers $h).data.node3_state
```

**2b. batch พร้อม `ts`** (เอกสารบอกว่ารองรับ, ค่าติดลบ = ย้อนหลังจากตอนนี้เป็น ms)

```powershell
Invoke-RestMethod -Method Put -Uri "https://api.netpie.io/v2/device/shadow/batch" -Headers $h -ContentType "application/json" -Body '{"batch":[{"data":{"node3_state":4},"ts":-120000}],"merged":true}'
```

แล้วรัน `Get-FeedLast` กับคำสั่งอ่าน shadow ซ้ำ

**คืนค่าหลังเทส**

```powershell
Invoke-RestMethod -Method Put -Uri $shadow -Headers $h -ContentType "application/json" -Body '{"data":{"node3_state":0}}'
```

อ่านผล
- Feed มีจุด `node3_state` = 4 ที่เวลา ~2 นาทีก่อน = NETPIE ใช้ timestamp ที่เราส่ง
- shadow ยังเป็น 0 = ค่าที่มี timestamp เก่ากว่า shadow **ไม่ถูกเขียนลง shadow** (ตามเอกสาร) ยืนยันกฎว่ากล่องห้ามใส่ timestamp เวลาล้มจริงตอน publish ปกติ ไม่งั้น dashboard ไม่เห็น state 2
- ถ้าจุดอยู่ที่เวลาปัจจุบัน = ไม่สนใจ timestamp

## ผลเทส

| เทส | วันเวลา | ผล | หมายเหตุ |
|---|---|---|---|
| 1 เวลาเดียวกันใน message เดียว | | | |
| 2a REST + `timestamp`: Feed ใช้เวลาที่ส่ง? / shadow อัปเดต? | | | |
| 2b batch + `ts`: Feed ใช้เวลาที่ส่ง? / shadow อัปเดต? | | | |
