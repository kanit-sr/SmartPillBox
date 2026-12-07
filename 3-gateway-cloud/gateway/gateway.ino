// gateway.ino — กล่องยา (ESP32 DevKit)
// รับ packet จากกำไลทาง ESP-NOW, เตือนยา, กลอนฝา, alarm ล้ม, เฝ้าที่เก็บยา แล้วส่งขึ้น NETPIE + LINE
// spec: system-flow.md, 1-system-architect/docs/state-diagram.md (หัวข้อ 0 = โครง task)
//
// FreeRTOS 4 task (E1) ทุกตัวอยู่ core 1, core 0 ปล่อยให้ Wi-Fi / ESP-NOW, loop() ถูกลบทิ้ง
//   link_task   (4) packet จากกำไล → ตาราง node / shadow ของ node / event ของ node, node timeout
//                   (ตอบ ACK ทันทีใน linkLoop ผ่าน mutex ack_cmd)
//   box_task    (3) ปุ่ม + reed (ISR, E2), DHT11, ultrasonic, ตารางยา, fall alarm, กลอน, LED / buzzer
//   netpie_task (2) MQTT over TLS (E5), shadow / event, store_forward, NTP     — netpie.cpp
//   LINE_task   (1) HTTPS LINE ทีละข้อความ                                     — netpie.cpp
//
// คำสั่งทดสอบใน Serial Monitor (115200):
//   p = เริ่มเตือนยาทันที   f = จำลองล้ม (node 1)   s = จำลอง SOS (node 1)   c = จำลองกำไลยกเลิก
//   b = จำลอง STATUS ปกติ (node 1)   t = บังคับที่เก็บยาร้อนเกิน   u = ปลดกลอนฉุกเฉิน
//   x = เคลียร์ alarm (เหมือนกดปุ่มสั้น)   ? = พิมพ์สถานะ
#include <WiFi.h>
#include "protocol.h"
#include "espnow_link.h"
#include "config.h"
#include "netpie.h"
#include "sensors.h"
#include "inputs.h"
#include "indicator.h"
#include "latch.h"
#include "node_monitor.h"
#include "fall_alarm.h"
#include "pill_schedule.h"

// Declare the template before Arduino generates sketch prototypes.
template <typename P>
static void simulate(uint8_t type, P& p);

static QueueHandle_t alarmQueue;  // link_task → box_task (AlarmMsg)
static QueueHandle_t simQueue;    // box_task → link_task (packet จำลองจากคำสั่ง Serial)
static TaskHandle_t linkTaskH, boxTaskH;
static volatile bool printNodesReq = false;

struct SimPacket {
  uint8_t len;
  uint8_t data[32];
};

// =====================================================================
// link_task
// =====================================================================

static void onPacket(uint8_t type, const uint8_t* data, int len, bool isDup) {
  nodeOnPacket(type, data, len, isDup);
}

static void linkTask(void*) {
  uint32_t lastCheck = 0;
  for (;;) {
    linkLoop();  // packet จาก rx_queue ของ espnow_link → onPacket (ทีละอัน)

    SimPacket sp;
    while (xQueueReceive(simQueue, &sp, 0) == pdTRUE) onPacket(sp.data[1], sp.data, sp.len, false);

    if (millis() - lastCheck >= 200) {
      lastCheck = millis();
      nodeMonitorLoop();  // node timeout + คืนตาราง node จาก shadow
    }
    if (printNodesReq) {
      printNodesReq = false;
      nodeMonitorPrint();
      Serial.printf("  stack เหลือ: link_task %u, box_task %u bytes\n", (unsigned)uxTaskGetStackHighWaterMark(linkTaskH),
                    (unsigned)uxTaskGetStackHighWaterMark(boxTaskH));
      netpiePrintTasks();
    }
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

// =====================================================================
// box_task
// =====================================================================

static bool storageWarned = false;  // ส่ง storage_warn ไปแล้ว (รอให้กลับมาปกติก่อนส่งอีก)
static uint16_t simSeq = 0;

// เลือกไฟ / เสียง / box_state ตามลำดับความสำคัญ (state-diagram.md หัวข้อ 3)
static const char* updateOutputs() {
  PillState pill = pillState();
  const char* boxState;
  LedMode led;
  BeepMode beep;

  if (fallActive()) {
    boxState = "fall_alarm";    led = LED_RED_BLINK;  beep = fallBeep();
  } else if (pill == PILL_ESCALATE) {
    boxState = "pill_escalate"; led = LED_BLUE_BLINK; beep = BEEP_PILL_FAST;
  } else if (pill == PILL_REMIND) {
    boxState = "pill_remind";   led = LED_BLUE_BLINK; beep = BEEP_PILL;
  } else if (pill == PILL_MUTED) {
    boxState = "pill_remind";   led = LED_BLUE;       beep = BEEP_OFF;
  } else if (storageBad()) {
    boxState = "storage_warn";  led = LED_YELLOW;     beep = BEEP_OFF;
  } else if (!netpieOnline()) {
    boxState = "idle";          led = LED_YELLOW;     beep = BEEP_OFF;
  } else {
    boxState = "idle";          led = LED_GREEN;      beep = BEEP_OFF;
  }
  indicatorSet(led, beep);
  return boxState;
}

// ที่เก็บยาร้อน/ชื้นเกิน: แจ้งครั้งเดียวต่อรอบ
static void checkStorage() {
  bool bad = storageBad();
  if (bad && !storageWarned) {
    char d[48];
    snprintf(d, sizeof(d), "{\"temp\":%.1f,\"hum\":%.0f}", isnan(boxTemp()) ? 0 : boxTemp(),
             isnan(boxHum()) ? 0 : boxHum());
    netpieEvent("storage_warn", d);
    Serial.printf("[box] storage_warn %s\n", d);
  }
  storageWarned = bad;
}

static void publishBox(const char* boxState) {
  BoxSnapshot s = {};
  s.temp = boxTemp();
  s.hum = boxHum();
  s.lidOpen = lidOpen();
  s.locked = latchLocked();
  s.person = personNear();
  strncpy(s.state, boxState, sizeof(s.state) - 1);
  s.alarmN = fallNodes(s.alarmNodes, MAX_NODES);
  netpieBoxUpdate(s);  // publish ทันทีถ้า field สำคัญเปลี่ยน
}

// packet จำลองจากกำไล #1 ผ่านทางเดียวกับ packet จริง (link_task)
template <typename P>
static void simulate(uint8_t type, P& p) {
  p.hdr.ver = PROTO_VER;
  p.hdr.type = type;
  p.hdr.node_id = 1;
  p.hdr.seq = ++simSeq;
  SimPacket sp;
  sp.len = sizeof(p);
  memcpy(sp.data, &p, sizeof(p));
  xQueueSend(simQueue, &sp, 0);
}

static void printStatus() {
  static const char* latchNames[] = {"LOCKED", "UNLOCKED", "EMERGENCY"};
  Serial.printf("[box] net=%s ch=%u time=%ld alarm=%d lid=%d held=%d person=%d (%.0fcm) latch=%s inSlot=%d "
                "temp=%.1f hum=%.0f storageBad=%d\n",
                netpieOnline() ? "online" : "offline", linkChannel(), (long)netpieNow(), fallActive(), lidOpen(),
                lidOpenHeld(), personNear(), sonarCm(), latchNames[latchState()], pillInSlot(), boxTemp(),
                boxHum(), storageBad());
  pillPrint();
  printNodesReq = true;  // ตาราง node อยู่ใน link_task ให้ link_task พิมพ์เอง
}

static void handleSerial() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == 'p') pillStartNow(fallActive());
    if (c == 't') sensorsForceStorageBad();
    if (c == 'u') latchEmergency(pillInSlot());
    if (c == 'x') fallClear("button");
    if (c == '?') printStatus();
    if (c == 'f') {
      FallConfirmedPacket p = {};
      p.hr = 110; p.spo2 = 95; p.conf = 91;
      simulate(PKT_FALL_CONFIRMED, p);
    }
    if (c == 's') {
      SosPacket p = {};
      p.hr = 100; p.spo2 = 96;
      simulate(PKT_SOS, p);
    }
    if (c == 'c') {
      FallCancelledPacket p = {};
      p.conf = 72;
      simulate(PKT_FALL_CANCELLED, p);
    }
    if (c == 'b') {
      StatusPacket p = {};  // batt_pct / batt_mv = 0 ตาม spec 2026-12-06
      p.hr = 75; p.spo2 = 97;
      p.flags = FLAG_MAX30102_OK | FLAG_MPU6050_OK | FLAG_MODEL_OK;
      p.imu.acc_z = 1000;
      simulate(PKT_STATUS, p);
    }
  }
}

static void boxTask(void*) {
  TickType_t wake = xTaskGetTickCount();
  for (;;) {
    vTaskDelayUntil(&wake, pdMS_TO_TICKS(BOX_PERIOD_MS));
    handleSerial();
    sensorsLoop();

    // คำสั่งจาก cloud
    NetCmd cmd;
    while (netpieTakeCmd(&cmd)) {
      if (cmd.kind == NETCMD_CLEAR_ALARM) fallClear("dashboard");
      else if (cmd.kind == NETCMD_SCHEDULE) pillSetSchedule(cmd.slots, cmd.n);
      else if (cmd.kind == NETCMD_RESTORE_ALARM) { fallRestore(cmd.nodes, cmd.n); netpieRestoreApplied(); }
    }

    // เหตุล้ม / SOS / ยกเลิก จาก link_task
    AlarmMsg am;
    while (xQueueReceive(alarmQueue, &am, 0) == pdTRUE) fallOnAlarm(am.node, am.type);

    // ปุ่มกล่อง (ISR → btn_queue → ตรงนี้)
    switch (inputsPoll()) {
      case BTN_SHORT:  // เคลียร์ alarm ล้มก่อน ไม่มี alarm ถึงจะปิดเสียงเตือนยา
        if (fallActive()) fallClear("button");
        else pillMute();
        break;
      case BTN_LONG_READY:
        indicatorChirp();  // ครบ 3 วิ ปล่อยได้แล้ว
        break;
      case BTN_LONG:  // ปลดกลอนฉุกเฉินอย่างเดียว (ไม่เคลียร์ alarm ไม่ mute)
        latchEmergency(pillInSlot());
        break;
      default:
        break;
    }

    fallAlarmLoop();
    pillLoop(fallActive());
    latchLoop(pillInSlot());
    checkStorage();
    publishBox(updateOutputs());
    indicatorLoop();
  }
}

// =====================================================================

void setup() {
  Serial.begin(115200);
  Serial.println("\n== SmartPillBox gateway ==");
  indicatorBegin();
  inputsBegin();
  sensorsBegin();
  latchBegin();
  pillBegin();
  fallAlarmBegin();

  alarmQueue = xQueueCreate(8, sizeof(AlarmMsg));
  simQueue = xQueueCreate(4, sizeof(SimPacket));
  nodeMonitorBegin(alarmQueue);

  netpieBegin();  // ต้องก่อน linkBegin (ESP-NOW ใช้ Wi-Fi STA + channel เดียวกับ router)
  linkBegin(nullptr);
  linkOnReceive(onPacket);
  Serial.printf("MAC กล่อง %s (ใส่ใน GATEWAY_MAC ของกำไล)\n", WiFi.macAddress().c_str());

  xTaskCreatePinnedToCore(linkTask, "link_task", STACK_LINK, nullptr, PRIO_LINK, &linkTaskH, TASK_CORE);
  xTaskCreatePinnedToCore(boxTask, "box_task", STACK_BOX, nullptr, PRIO_BOX, &boxTaskH, TASK_CORE);
  vTaskDelete(NULL);  // ไม่ใช้ loop()
}

void loop() {}
