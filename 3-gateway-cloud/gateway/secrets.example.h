// copy ไฟล์นี้เป็น secrets.h แล้วใส่ค่าจริง (secrets.h ไม่ขึ้น git)
#pragma once

// Wi-Fi (ESP32 ใช้ได้แค่ 2.4 GHz)
#define WIFI_SSID        ""
#define WIFI_PASS        ""

// NETPIE2020 → Device ของกล่องยา (alias "pillbox") → Key
#define NETPIE_CLIENT_ID ""
#define NETPIE_TOKEN     ""
#define NETPIE_SECRET    ""
// root CA ของ mqtt.netpie.io:8883 (PEM) สำหรับ setCACert — เว้นว่าง = TLS แบบไม่ตรวจ server (setInsecure)
// ดึงเอง: openssl s_client -connect mqtt.netpie.io:8883 -showcerts แล้ว copy cert ตัวสุดท้าย (root) มาใส่
#define NETPIE_CA_CERT   ""
// ตัวอย่างรูปแบบ (แต่ละบรรทัดของ PEM เป็น string ต่อกัน ปิดท้ายด้วย \n):
//   #define NETPIE_CA_CERT "-----BEGIN CERTIFICATE-----\n" "MIIF...\n" "-----END CERTIFICATE-----\n"

// LINE Developers → channel Messaging API → Messaging API → Channel access token (long-lived)
#define LINE_TOKEN       ""
// เว้นว่าง = broadcast ถึงทุกคนที่แอด LINE OA เป็นเพื่อน (ง่ายสุด)
// หรือใส่ userId "U..." / groupId "C..." เพื่อส่งหาคน/กลุ่มเดียว
#define LINE_TO          ""
