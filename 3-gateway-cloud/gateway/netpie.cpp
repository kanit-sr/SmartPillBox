#include "netpie.h"
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include "store_forward.h"
#include "line_notify.h"
#include "secrets.h"

// ---------- ค่าตั้ง ----------
#define NETPIE_HOST        "mqtt.netpie.io"
#define NETPIE_PORT        1884        // mqtts (MQTT over TLS) — 1883 ใช้ตอนดีบักเท่านั้น (E5)
#define TOPIC_EVENT        "@msg/spb/event"
#define TOPIC_CMD          "@msg/spb/cmd"
#define TOPIC_SHADOW_UPD   "@shadow/data/update"
#define TOPIC_SHADOW_GET   "@shadow/data/get"
#define TOPIC_SHADOW_CHG   "@shadow/data/updated"
#define TOPIC_SHADOW_RESP  "@private/shadow/data/get/response"
#define LOCAL_TZ           "ICT-7"     // เวลาไทย
#define RECONNECT_MS       5000UL
#define FLUSH_BACKOFF_MS   5000UL      // ส่ง event ไม่ผ่าน รอเท่านี้ก่อนลองใหม่
#define LINE_RETRY_MS      10000UL     // LINE ส่งไม่ผ่านชั่วคราว รอเท่านี้ก่อนลองใหม่
#define NET_QUEUE_LEN      10
#define NODE_JSON_LEN      384         // field ของ node 1 packet (STATUS ของ node 1 ~260 ตัวอักษร)
#define LINE_QUEUE_LEN     10

// secrets.h รุ่นเก่าไม่มี CA → เข้ารหัสแต่ไม่ตรวจ server (setInsecure)
#ifndef NETPIE_CA_CERT
#define NETPIE_CA_CERT ""
#endif

// ---------- queue / mutex ----------
enum NetItemKind : uint8_t { NET_SHADOW, NET_EVENT };
struct NetItem {                       // net_queue: link_task, box_task → netpie_task
  NetItemKind kind;
  char json[NODE_JSON_LEN];
};
struct LineItem {                      // line_queue: link_task, box_task → LINE_task
  char     ev[20];
  char     d[96];
  time_t   ts;                         // 0 = ยังไม่มีเวลา NTP ใช้ ms แทน
  uint32_t ms;
  uint32_t id;
  uint8_t  node;
};

static QueueHandle_t netQueue, lineQueue, cmdQueue;
static SemaphoreHandle_t snapMtx;      // box_snapshot: box_task เขียน, netpie_task อ่าน
static SemaphoreHandle_t miscMtx;      // evId, ข้อมูล restore
static TaskHandle_t netpieTaskH, lineTaskH;

static BoxSnapshot box;                // ป้องกันด้วย snapMtx
static uint8_t boxNodes[MAX_NODES];
static uint8_t boxNodeN = 0;
static bool boxDirty = true;           // field สำคัญของกล่องเปลี่ยน รอ publish

static uint32_t evId = 0;              // ป้องกันด้วย miscMtx
static bool restoreReady = false;
static uint8_t restoreIds[MAX_NODES], restoreStates[MAX_NODES];
static int restoreN = 0;

static volatile bool online = false;

// ---------- ฝั่ง netpie_task เท่านั้น ----------
static WiFiClientSecure net;
static PubSubClient mqtt(net);
static char sched[MAX_PILL_SLOTS][6];
static int schedN = 0;
static bool gotFirstGet = false;
static long clearReqSeen = -1;         // box_clear_alarm_req ล่าสุดที่เห็น (-1 = ยังไม่รู้)
static uint32_t lastPublishMs = 0, lastBoxPublishMs = 0;

static bool timeValid() { return time(nullptr) > 1700000000; }
time_t netpieNow() { return timeValid() ? time(nullptr) : 0; }
bool netpieOnline() { return online; }

// =====================================================================
// API ฝั่ง link_task / box_task
// =====================================================================

void netpieBoxUpdate(const BoxSnapshot& s) {
  xSemaphoreTake(snapMtx, portMAX_DELAY);
  bool changed = s.lidOpen != box.lidOpen || s.locked != box.locked || s.person != box.person ||
                 strcmp(s.state, box.state) != 0 || s.alarmN != box.alarmN ||
                 memcmp(s.alarmNodes, box.alarmNodes, s.alarmN) != 0;
  box = s;
  if (changed) boxDirty = true;
  xSemaphoreGive(snapMtx);
}

void netpieSetNodeList(const uint8_t* ids, int n) {
  xSemaphoreTake(snapMtx, portMAX_DELAY);
  boxNodeN = n > MAX_NODES ? MAX_NODES : n;
  memcpy(boxNodes, ids, boxNodeN);
  boxDirty = true;
  xSemaphoreGive(snapMtx);
}

bool netpiePublishNode(const char* fieldsJson) {
  NetItem it;
  it.kind = NET_SHADOW;
  if (strlen(fieldsJson) >= sizeof(it.json)) return false;
  strcpy(it.json, fieldsJson);
  return xQueueSend(netQueue, &it, 0) == pdTRUE;
}

bool netpieEvent(const char* ev, const char* dJson, time_t ts, uint8_t node) {
  if (!dJson) dJson = "{}";
  if (ts == 0) ts = netpieNow();
  xSemaphoreTake(miscMtx, portMAX_DELAY);
  uint32_t id = ++evId;
  xSemaphoreGive(miscMtx);
  uint32_t ms = millis();

  NetItem it;
  it.kind = NET_EVENT;
  int n;
  if (ts > 0) {
    n = snprintf(it.json, SF_LEN, "{\"ev\":\"%s\",\"ts\":%ld,\"id\":%lu,\"node\":%u,\"d\":%s}", ev,
                 (long)ts, (unsigned long)id, node, dJson);
  } else {
    // ยังไม่ได้เวลาจาก NTP: จำ millis ไว้ แล้วคำนวณ ts ตอนส่ง
    n = snprintf(it.json, SF_LEN, "{\"ev\":\"%s\",\"ts\":0,\"ms\":%lu,\"id\":%lu,\"node\":%u,\"d\":%s}", ev,
                 (unsigned long)ms, (unsigned long)id, node, dJson);
  }
  if (n >= SF_LEN) return false;
  bool ok = xQueueSend(netQueue, &it, 0) == pdTRUE;

  if (lineWantsEvent(ev)) {
    LineItem li = {};
    strncpy(li.ev, ev, sizeof(li.ev) - 1);
    strncpy(li.d, dJson, sizeof(li.d) - 1);
    li.ts = ts;
    li.ms = ms;
    li.id = id;
    li.node = node;
    if (xQueueSend(lineQueue, &li, 0) != pdTRUE) Serial.printf("[LINE] คิวเต็ม ทิ้ง %s\n", ev);
  }
  return ok;
}

bool netpieTakeCmd(NetCmd* out) { return xQueueReceive(cmdQueue, out, 0) == pdTRUE; }

bool netpieTakeNodeRestore(uint8_t ids[MAX_NODES], uint8_t states[MAX_NODES], int* n) {
  xSemaphoreTake(miscMtx, portMAX_DELAY);
  bool ready = restoreReady;
  if (ready) {
    memcpy(ids, restoreIds, restoreN);
    memcpy(states, restoreStates, restoreN);
    *n = restoreN;
    restoreReady = false;
  }
  xSemaphoreGive(miscMtx);
  return ready;
}

void netpiePrintTasks() {
  Serial.printf("  stack เหลือ: netpie_task %u, LINE_task %u bytes, คิว event %d, LINE %u\n",
                netpieTaskH ? (unsigned)uxTaskGetStackHighWaterMark(netpieTaskH) : 0u,
                lineTaskH ? (unsigned)uxTaskGetStackHighWaterMark(lineTaskH) : 0u, sfSize(),
                (unsigned)uxQueueMessagesWaiting(lineQueue));
}

// =====================================================================
// ตารางยา (จำไว้ใน flash ด้วย เปิดเครื่องตอนเน็ตหลุดก็ยังมีตาราง)
// =====================================================================

static bool validHHMM(const char* s) {
  return s && strlen(s) == 5 && isdigit(s[0]) && isdigit(s[1]) && s[2] == ':' && isdigit(s[3]) &&
         isdigit(s[4]) && atoi(s) < 24 && atoi(s + 3) < 60;
}

static void sendScheduleCmd() {
  NetCmd c = {};
  c.kind = NETCMD_SCHEDULE;
  c.n = schedN;
  memcpy(c.slots, sched, sizeof(sched));
  xQueueSend(cmdQueue, &c, pdMS_TO_TICKS(100));
}

static void loadSchedule() {
  Preferences p;
  p.begin("spb", true);
  String csv = p.getString("sched", "");
  p.end();
  schedN = 0;
  int start = 0;
  while (start < (int)csv.length() && schedN < MAX_PILL_SLOTS) {
    int comma = csv.indexOf(',', start);
    if (comma < 0) comma = csv.length();
    String s = csv.substring(start, comma);
    if (validHHMM(s.c_str())) strcpy(sched[schedN++], s.c_str());
    start = comma + 1;
  }
  if (schedN > 0) sendScheduleCmd();
}

static void applySchedule(JsonArrayConst arr) {
  char tmp[MAX_PILL_SLOTS][6];
  int n = 0;
  for (JsonVariantConst v : arr) {
    const char* s = v.as<const char*>();
    if (n < MAX_PILL_SLOTS && validHHMM(s)) strcpy(tmp[n++], s);
  }
  bool diff = n != schedN;
  for (int i = 0; !diff && i < n; i++) diff = strcmp(tmp[i], sched[i]) != 0;
  if (!diff) return;
  memcpy(sched, tmp, sizeof(tmp));
  schedN = n;
  String csv;
  for (int i = 0; i < schedN; i++) { if (i) csv += ','; csv += sched[i]; }
  Preferences p;
  p.begin("spb", false);
  p.putString("sched", csv);
  p.end();
  Serial.printf("[netpie] ตารางยาใหม่ %d มื้อ\n", n);
  sendScheduleCmd();
}

// =====================================================================
// MQTT (netpie_task)
// =====================================================================

static void sendClearCmd(const char* from) {
  NetCmd c = {};
  c.kind = NETCMD_CLEAR_ALARM;
  xQueueSend(cmdQueue, &c, pdMS_TO_TICKS(100));
  Serial.printf("[netpie] ได้คำสั่ง clear_alarm (%s)\n", from);
}

// กล่องรีบูต: อ่าน box_nodes + node<n>_state + box_alarm_nodes จากคำตอบ @shadow/data/get ครั้งแรก
static void restoreFromShadow(JsonObjectConst data) {
  xSemaphoreTake(miscMtx, portMAX_DELAY);
  restoreN = 0;
  for (JsonVariantConst v : data["box_nodes"].as<JsonArrayConst>()) {
    int id = v | 0;
    if (id <= NODE_ID_BOX || id >= NODE_ID_RESERVED || restoreN >= MAX_NODES) continue;
    char key[20];
    snprintf(key, sizeof(key), "node%d_state", id);
    restoreIds[restoreN] = id;
    restoreStates[restoreN] = data[key] | (int)STATE_NORMAL;
    restoreN++;
  }
  restoreReady = true;
  xSemaphoreGive(miscMtx);

  NetCmd c = {};
  c.kind = NETCMD_RESTORE_ALARM;
  for (JsonVariantConst v : data["box_alarm_nodes"].as<JsonArrayConst>()) {
    int id = v | 0;
    if (id > NODE_ID_BOX && id < NODE_ID_RESERVED && c.n < MAX_NODES) c.nodes[c.n++] = id;
  }
  if (c.n > 0) xQueueSend(cmdQueue, &c, pdMS_TO_TICKS(100));
  Serial.printf("[netpie] คืนค่าจาก shadow: %d node, alarm ค้าง %u node\n", restoreN, c.n);
}

static void onMessage(char* topic, byte* payload, unsigned int len) {
  JsonDocument doc;
  if (deserializeJson(doc, payload, len)) return;

  if (!strcmp(topic, TOPIC_CMD)) {
    // dashboard: #["pillbox"].publishMsg("spb/cmd", '{"cmd":"clear_alarm"}')
    if (doc["cmd"] == "clear_alarm") sendClearCmd("dashboard msg");
    return;
  }

  bool isGet = !strcmp(topic, TOPIC_SHADOW_RESP);
  if (!isGet && strcmp(topic, TOPIC_SHADOW_CHG) != 0) return;
  JsonObjectConst data = doc["data"].as<JsonObjectConst>();
  if (data.isNull()) return;

  JsonArrayConst arr = data["box_schedule"].as<JsonArrayConst>();
  if (!arr.isNull()) applySchedule(arr);

  // ทางสำรองของปุ่มเคลียร์: dashboard เขียน box_clear_alarm_req (epoch) ใหม่
  JsonVariantConst reqV = data["box_clear_alarm_req"];
  if (!reqV.isNull()) {
    long req = (long)reqV.as<double>();  // dashboard อาจเขียนเป็นทศนิยม (Date.now()/1000)
    if (!isGet && clearReqSeen >= 0 && req != clearReqSeen) sendClearCmd("dashboard shadow");
    clearReqSeen = req;  // ค่าตอนบูต (get) ถือเป็นค่าเดิม ไม่เคลียร์
  } else if (isGet && clearReqSeen < 0) {
    clearReqSeen = 0;
  }

  if (isGet && !gotFirstGet) {
    gotFirstGet = true;
    restoreFromShadow(data);
  }
}

static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

// publish 1 message: field ของ node (ถ้ามี) + field ของกล่องทั้งหมด
static bool publishShadow(const char* nodeJson) {
  JsonDocument doc;
  JsonObject data = doc["data"].to<JsonObject>();
  if (nodeJson) {
    JsonDocument n;
    if (!deserializeJson(n, nodeJson)) {
      for (JsonPair kv : n.as<JsonObject>()) data[kv.key()] = kv.value();
    }
  }
  xSemaphoreTake(snapMtx, portMAX_DELAY);
  if (!isnan(box.temp)) data["box_temp"] = roundf(box.temp * 10) / 10;
  if (!isnan(box.hum)) data["box_hum"] = roundf(clampf(box.hum, 0, 100));
  data["box_lid_open"] = box.lidOpen;
  data["box_locked"] = box.locked;
  data["box_person"] = box.person;
  data["box_state"] = box.state;
  JsonArray an = data["box_alarm_nodes"].to<JsonArray>();
  for (int i = 0; i < box.alarmN; i++) an.add(box.alarmNodes[i]);
  JsonArray bn = data["box_nodes"].to<JsonArray>();
  for (int i = 0; i < boxNodeN; i++) bn.add(boxNodes[i]);
  boxDirty = false;
  xSemaphoreGive(snapMtx);

  String body;
  serializeJson(doc, body);
  bool ok = mqtt.publish(TOPIC_SHADOW_UPD, body.c_str());
  if (!ok) {
    xSemaphoreTake(snapMtx, portMAX_DELAY);
    boxDirty = true;
    xSemaphoreGive(snapMtx);
  }
  lastPublishMs = lastBoxPublishMs = millis();
  return ok;
}

// callback ของ sfFlush: publish event ไป @msg/spb/event (LINE แยกไปทาง LINE_task)
static bool publishEvent(const char* json) {
  JsonDocument e;
  if (deserializeJson(e, json)) return true;  // JSON เสีย ทิ้งไปเลย
  if ((e["ts"] | 0L) == 0) {
    time_t now = netpieNow();
    if (!now) return false;  // รอ NTP ก่อน
    e["ts"] = (long)(now - (time_t)((millis() - (uint32_t)(e["ms"] | 0UL)) / 1000UL));
    e.remove("ms");
  }
  String body;
  serializeJson(e, body);
  return mqtt.publish(TOPIC_EVENT, body.c_str());
}

static bool connectMqtt() {
  if (!mqtt.connect(NETPIE_CLIENT_ID, NETPIE_TOKEN, NETPIE_SECRET)) {
    Serial.printf("[netpie] ต่อ MQTT ไม่ได้ state=%d\n", mqtt.state());
    return false;
  }
  mqtt.subscribe(TOPIC_CMD);
  mqtt.subscribe(TOPIC_SHADOW_CHG);
  mqtt.subscribe("@private/#");
  mqtt.publish(TOPIC_SHADOW_GET, "");  // ตารางยา + node เดิม + alarm ค้าง (สำคัญตอนบูต)
  Serial.println("[netpie] ต่อ NETPIE (TLS 1884) แล้ว");
  return true;
}

static void netpieTask(void*) {
  uint32_t tReconnect = 0, tFlushRetry = 0;
  bool ntpStarted = false;
  bool wasConnected = false;

  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(20));

    // ----- ต่อเน็ต -----
    bool conn = false;
    if (WiFi.status() == WL_CONNECTED) {
      if (!ntpStarted) { configTzTime(LOCAL_TZ, "pool.ntp.org", "time.google.com"); ntpStarted = true; }
      if (!mqtt.connected() && millis() - tReconnect >= RECONNECT_MS) {
        tReconnect = millis();
        connectMqtt();
      }
      conn = mqtt.connected();
    }
    online = conn;

    // ----- net_queue: event → store_forward เสมอ, shadow → publish หรือทิ้ง -----
    NetItem it;
    while (xQueueReceive(netQueue, &it, 0) == pdTRUE) {
      if (it.kind == NET_EVENT) sfPush(it.json);
      else if (conn) publishShadow(it.json);
      // เน็ตหลุด: shadow ไม่ส่งตามทีหลัง (Feed จะลงเวลาผิด) เน็ตกลับมาส่งค่าปัจจุบันแทน
    }
    if (!conn) { wasConnected = false; continue; }

    mqtt.loop();
    uint32_t now = millis();

    bool dirty;
    xSemaphoreTake(snapMtx, portMAX_DELAY);
    dirty = boxDirty;
    xSemaphoreGive(snapMtx);
    if (!wasConnected) {
      publishShadow(nullptr);  // เน็ตเพิ่งกลับ: ค่าปัจจุบันของกล่อง
      wasConnected = true;
    } else if (dirty && now - lastBoxPublishMs >= BOX_PUBLISH_MIN_MS) {
      publishShadow(nullptr);  // เปิดฝา / ล็อก / เคลียร์ alarm ฯลฯ ต้องเห็นทันที
    } else if (now - lastPublishMs >= STATUS_INTERVAL) {
      publishShadow(nullptr);  // เงียบเกิน 60 วิ (ไม่มี node online) ให้ box_temp / box_hum ไม่ค้าง
    }

    if (sfSize() > 0 && (int32_t)(now - tFlushRetry) >= 0) {
      sfFlush(publishEvent);
      if (sfSize() > 0) tFlushRetry = millis() + FLUSH_BACKOFF_MS;
    }
  }
}

// =====================================================================
// LINE_task
// =====================================================================

static void lineTask(void*) {
  for (;;) {
    LineItem it;
    // peek: ลบออกจากคิวเมื่อส่งสำเร็จ (หรือผิดถาวร) เท่านั้น
    if (xQueuePeek(lineQueue, &it, portMAX_DELAY) != pdTRUE) continue;
    time_t now = netpieNow();
    time_t ts = it.ts;
    if (ts == 0) {
      if (!now) { vTaskDelay(pdMS_TO_TICKS(1000)); continue; }  // รอ NTP ก่อน
      ts = now - (time_t)((millis() - it.ms) / 1000UL);
    }
    char text[320];
    if (lineTextForEvent(it.ev, ts, it.d, now, it.node, text, sizeof(text))) {
      char key[32];  // ค่าคงที่ต่อ event → retry แล้ว LINE ไม่ส่งซ้ำ
      snprintf(key, sizeof(key), "%lu_%lu", it.ts ? (unsigned long)it.ts : (unsigned long)it.ms,
               (unsigned long)it.id);
      if (lineSend(text, key) == LINE_RETRY) {
        vTaskDelay(pdMS_TO_TICKS(LINE_RETRY_MS));
        continue;
      }
      Serial.printf("[LINE] ส่งแล้ว %s\n", it.ev);
    }
    xQueueReceive(lineQueue, &it, 0);
  }
}

// =====================================================================

void netpieBegin() {
  snapMtx = xSemaphoreCreateMutex();
  miscMtx = xSemaphoreCreateMutex();
  netQueue = xQueueCreate(NET_QUEUE_LEN, sizeof(NetItem));
  lineQueue = xQueueCreate(LINE_QUEUE_LEN, sizeof(LineItem));
  cmdQueue = xQueueCreate(6, sizeof(NetCmd));
  box.temp = box.hum = NAN;
  strcpy(box.state, "idle");
  box.locked = true;
  loadSchedule();

  // ESP-NOW ต้องใช้ WIFI_STA และ channel เดียวกับ router → เรียกก่อน linkBegin()
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  if (strlen(NETPIE_CA_CERT) > 0) {
    net.setCACert(NETPIE_CA_CERT);
    Serial.println("[netpie] TLS ตรวจ certificate ของ server (setCACert)");
  } else {
    net.setInsecure();
    Serial.println("[netpie] TLS แบบไม่ตรวจ certificate (ยังไม่ได้ใส่ NETPIE_CA_CERT)");
  }
  mqtt.setServer(NETPIE_HOST, NETPIE_PORT);
  mqtt.setCallback(onMessage);
  mqtt.setBufferSize(2048);  // คำตอบ shadow ทั้งก้อนตอน get
  mqtt.setKeepAlive(30);
  mqtt.setSocketTimeout(5);

  xTaskCreatePinnedToCore(netpieTask, "netpie_task", STACK_NETPIE, nullptr, PRIO_NETPIE, &netpieTaskH,
                          TASK_CORE);
  xTaskCreatePinnedToCore(lineTask, "LINE_task", STACK_LINE, nullptr, PRIO_LINE, &lineTaskH, TASK_CORE);
}
