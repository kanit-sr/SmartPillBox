# Dashboard

## Widget
- สถานะกำไล: online, แบต, HR/SpO2
- สถานะกล่อง: อุณหภูมิ/ความชื้น, เน็ต
- ประวัติ event, กราฟ HR/SpO2, อัตรากินยาตรงเวลา
- หน้าตั้งตารางยา (เขียนลง shadow)
- ปุ่มเคลียร์ alarm

// อ่านค่าชีพจรในช่อง VALUE ของ widget (field แยกต่อ node: node1_hr, ... ดูชื่อทั้งหมดใน netpie-schema.md)
#["pillbox"]["shadow"]["node1_hr"]

// Action ของปุ่มเคลียร์ alarm
#["pillbox"].publishMsg(
  "spb/cmd",
  JSON.stringify({ cmd: "clear_alarm" })
);

// เขียนตารางยา
#["pillbox"].writeShadow(
  "box_schedule",
  ["08:00", "12:00", "19:00"]
);