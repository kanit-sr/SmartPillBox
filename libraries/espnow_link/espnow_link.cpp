#include "espnow_link.h"
#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>

#define MAX_PKT          32                   // packet ใหญ่สุดใน protocol.h = 25 bytes (FALL_CONFIRMED)
#define RX_QUEUE_LEN     8
#define SCAN_AFTER       3                    // ไม่ได้ ACK ติดกันกี่ครั้งถึงจะ scan channel
#define CMD_BITS         4                    // รองรับ bit0–bit3 ของ cmd ใน ACK
#define BCAST_CMD_TTL_MS (STATUS_INTERVAL * 2)  // คำสั่งส่งทุก node หมดอายุใน 2 รอบ STATUS (กัน node ที่เปิดทีหลังได้คำสั่งเก่า)
#define NODE_CMD_TTL_MS  (STATUS_INTERVAL * 5)  // คำสั่งเฉพาะ node หมดอายุใน 5 นาที (กัน node ที่ดับไปนานตื่นมาสั่นคำสั่งเก่า)

static const uint8_t BROADCAST[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

static uint8_t  peer[6];
static uint16_t mySeq;
static uint8_t  failCount = 0;

// ACK ที่รออยู่ (กำไล) — เขียนจาก WiFi task อ่านจาก loop
static volatile bool     ackWaiting = false;
static volatile bool     ackGot = false;
static volatile uint16_t ackWaitSeq = 0;
static volatile uint8_t  ackWaitNode = 0;  // node_id ของ packet ที่รอ ACK (บอร์ดจำลองเล่นหลาย node ได้ ACK กลับ MAC เดียวกัน)
static volatile uint8_t  ackWaitType = 0;
static volatile uint8_t  lastCmd = 0;

// ฝั่งกล่อง (callback ESP-NOW คัดลอกลง rxQueue เท่านั้น — linkLoop ใน link_task ตอบ ACK + กันซ้ำ)
static LinkRecvCallback  userCb = nullptr;
static QueueHandle_t     rxQueue = nullptr;
static SemaphoreHandle_t ackCmdMtx = nullptr;  // mutex ack_cmd (state-diagram.md หัวข้อ 0)

// คำสั่งฝากกับ ACK: แยกต่อ node_id (1–254) + broadcast ทุก node (nodeId == 0)
static uint8_t  pendingCmdNode[256];
static uint32_t pendingNodeAtMs[256];
static uint8_t  bcastSeq[CMD_BITS];
static uint32_t bcastAtMs[CMD_BITS];
static uint8_t  nodeBcastSeen[256][CMD_BITS];

// กันรับซ้ำแยกต่อ node_id (index = node_id) — เข้าถึงเฉพาะใน linkLoop
struct LastRx {
  uint16_t seq;
  uint8_t  type;
  uint8_t  lastAckCmd;  // คำสั่งที่ส่งไปกับ ACK ของ (seq, type) ล่าสุด (ส่งซ้ำเมื่อ isDup ถ้า ACK แรกหาย)
  bool     have;
};
static LastRx lastRx[256];

struct RxItem {
  uint8_t mac[6];
  uint8_t len;
  uint8_t data[MAX_PKT];
};

static void addPeer(const uint8_t* mac) {
  if (esp_now_is_peer_exist(mac)) return;
  esp_now_peer_info_t p = {};
  memcpy(p.peer_addr, mac, 6);
  p.channel = 0;  // 0 = channel ปัจจุบัน
  p.encrypt = false;
  esp_now_add_peer(&p);
}

static uint8_t takeAckCmd(uint8_t nodeId, uint8_t pktType) {
  if (!ackCmdMtx) return 0;

  // คำสั่งฝากเฉพาะ ACK ของ PKT_STATUS (state-diagram.md) ไม่ปนกับ alert/cancel/power_off
  if (pktType == PKT_POWER_OFF) {
    xSemaphoreTake(ackCmdMtx, portMAX_DELAY);
    pendingCmdNode[nodeId] = 0;  // ปิดเครื่องแล้ว ล้างคำสั่งเก่าค้างของ node นี้
    xSemaphoreGive(ackCmdMtx);
    return 0;
  }
  if (pktType == PKT_FALL_CONFIRMED || pktType == PKT_SOS) {
    xSemaphoreTake(ackCmdMtx, portMAX_DELAY);
    pendingCmdNode[nodeId] &= (uint8_t)~CMD_FALL_CLEARED;  // เหตุใหม่แล้ว ล้าง "เคลียร์แล้ว" ของเหตุเก่าออก
    xSemaphoreGive(ackCmdMtx);
    return 0;
  }
  if (pktType != PKT_STATUS) return 0;

  uint8_t out = 0;
  xSemaphoreTake(ackCmdMtx, portMAX_DELAY);
  uint32_t now = millis();
  if (pendingCmdNode[nodeId] != 0) {
    if (now - pendingNodeAtMs[nodeId] <= NODE_CMD_TTL_MS) out |= pendingCmdNode[nodeId];
    pendingCmdNode[nodeId] = 0;
  }
  for (uint8_t b = 0; b < CMD_BITS; b++) {
    if (bcastSeq[b] != 0 && nodeBcastSeen[nodeId][b] != bcastSeq[b]) {
      nodeBcastSeen[nodeId][b] = bcastSeq[b];
      if (now - bcastAtMs[b] <= BCAST_CMD_TTL_MS) out |= (uint8_t)(1U << b);
    }
  }
  xSemaphoreGive(ackCmdMtx);
  return out;
}

static void sendAck(const uint8_t* mac, const PacketHeader* h, uint8_t cmd) {
  AckPacket a;
  a.hdr.ver     = PROTO_VER;
  a.hdr.type    = PKT_ACK;
  a.hdr.node_id = h->node_id;  // node ปลายทาง = node ที่ส่ง packet นี้มา
  a.hdr.seq     = mySeq++;
  a.ack_seq     = h->seq;
  a.ack_type    = h->type;
  a.cmd         = cmd;
  addPeer(mac);
  esp_now_send(mac, (const uint8_t*)&a, sizeof(a));
}

// รันใน Wi-Fi task: ห้าม publish / delay / แตะตาราง node — คัดลอกลง rxQueue เท่านั้น (message-format.md)
static void handleRx(const uint8_t* mac, const uint8_t* data, int len) {
  if (len < (int)sizeof(PacketHeader) || len > MAX_PKT) return;
  const PacketHeader* h = (const PacketHeader*)data;
  if (h->ver != PROTO_VER) return;  // เวอร์ชันไม่ตรง ทิ้ง

  if (h->type == PKT_ACK) {  // กำไลได้ ACK
    if (len < (int)sizeof(AckPacket)) return;
    const AckPacket* a = (const AckPacket*)data;
    if (ackWaiting && a->hdr.node_id == ackWaitNode && a->ack_seq == ackWaitSeq &&
        a->ack_type == ackWaitType) {
      lastCmd = a->cmd;
      ackWaiting = false;  // กัน ACK ซ้ำที่ตามมาทีหลังเขียนทับ lastCmd
      ackGot = true;
    }
    return;
  }

  // node_id 0 (= กล่อง) และ 255 สงวนไว้ ทิ้งโดยไม่ตอบ ACK
  if (h->node_id == NODE_ID_BOX || h->node_id == NODE_ID_RESERVED) return;

  if (!rxQueue) return;
  RxItem item;
  memcpy(item.mac, mac, 6);
  item.len = (uint8_t)len;
  memcpy(item.data, data, len);
  xQueueSend(rxQueue, &item, 0);
}

// signature ของ callback เปลี่ยนใน ESP32 core 3.x
#if ESP_ARDUINO_VERSION_MAJOR >= 3
static void onRecv(const esp_now_recv_info_t* info, const uint8_t* data, int len) {
  handleRx(info->src_addr, data, len);
}
#else
static void onRecv(const uint8_t* mac, const uint8_t* data, int len) {
  handleRx(mac, data, len);
}
#endif

static void setChannel(uint8_t ch) {
  esp_wifi_set_promiscuous(true);
  esp_wifi_set_channel(ch, WIFI_SECOND_CHAN_NONE);
  esp_wifi_set_promiscuous(false);
}

bool linkBegin(const uint8_t* peerMac) {
  if (WiFi.getMode() == WIFI_OFF) WiFi.mode(WIFI_STA);
  if (!rxQueue) rxQueue = xQueueCreate(RX_QUEUE_LEN, sizeof(RxItem));
  if (!ackCmdMtx) ackCmdMtx = xSemaphoreCreateMutex();
  if (!rxQueue || !ackCmdMtx) return false;

  mySeq = (uint16_t)esp_random();  // สุ่มเลขเริ่ม กันชน seq เดิมหลังรีบูต
  failCount = 0;
  ackWaiting = false;
  ackGot = false;
  lastCmd = 0;
  memset(lastRx, 0, sizeof(lastRx));
  memset(pendingCmdNode, 0, sizeof(pendingCmdNode));
  memset(pendingNodeAtMs, 0, sizeof(pendingNodeAtMs));
  memset(bcastSeq, 0, sizeof(bcastSeq));
  memset(bcastAtMs, 0, sizeof(bcastAtMs));
  memset(nodeBcastSeen, 0, sizeof(nodeBcastSeen));

  if (esp_now_init() != ESP_OK) return false;
  esp_now_register_recv_cb(onRecv);
  memcpy(peer, peerMac ? peerMac : BROADCAST, 6);
  if (peerMac) addPeer(peer);
  return true;
}

// ส่ง 1 รอบแล้วรอ ACK
static bool sendOnce(const uint8_t* pkt, size_t len, uint16_t seq) {
  const PacketHeader* h = (const PacketHeader*)pkt;
  ackWaiting = false;
  ackGot = false;
  ackWaitSeq = seq;
  ackWaitNode = h->node_id;
  ackWaitType = h->type;
  ackWaiting = true;

  if (esp_now_send(peer, pkt, len) != ESP_OK) {
    ackWaiting = false;
    return false;
  }
  unsigned long t0 = millis();
  while (millis() - t0 < ACK_TIMEOUT) {
    if (ackGot) return true;
    delay(2);
  }
  ackWaiting = false;
  return ackGot;
}

static bool scanChannels(const uint8_t* pkt, size_t len, uint16_t seq) {
  uint8_t origCh = linkChannel();
  for (uint8_t ch = 1; ch <= 13; ch++) {
    setChannel(ch);
    if (sendOnce(pkt, len, seq)) return true;
  }
  if (origCh >= 1 && origCh <= 13) setChannel(origCh);  // หาไม่เจอ คืน channel เดิมไว้
  return false;
}

bool linkSend(uint8_t type, void* pkt, size_t len, uint8_t tries, bool sameSeq) {
  if (!pkt || len < sizeof(PacketHeader) || len > MAX_PKT) return false;
  if (tries == 0) tries = 1;
  PacketHeader* h = (PacketHeader*)pkt;
  if (h->node_id == NODE_ID_RESERVED) return false;
  if (h->node_id == NODE_ID_BOX) h->node_id = 1;  // ผู้ส่งไม่ได้ตั้ง node_id → ถือเป็นกำไลจริง (node 1)

  if (!sameSeq) mySeq++;
  lastCmd = 0;  // ไม่ได้ ACK รอบนี้ = ไม่มีคำสั่ง (กันสั่นซ้ำจาก ACK เก่า)
  h->ver = PROTO_VER;
  h->type = type;
  h->seq = mySeq;

  for (uint8_t i = 0; i < tries; i++) {
    if (sendOnce((uint8_t*)pkt, len, mySeq)) {
      failCount = 0;
      return true;
    }
  }

  // ไม่ได้ ACK: ถ้าติดกันหลายครั้ง กล่องอาจย้าย channel ตาม router → ไล่หา
  if (++failCount >= SCAN_AFTER) {
    failCount = 0;
    return scanChannels((uint8_t*)pkt, len, mySeq);
  }
  return false;
}

uint8_t linkLastCmd() { return lastCmd; }

void linkOnReceive(LinkRecvCallback cb) { userCb = cb; }

void linkSetAckCmd(uint8_t cmd, uint8_t nodeId) {
  if (!cmd || !ackCmdMtx || nodeId == NODE_ID_RESERVED) return;
  xSemaphoreTake(ackCmdMtx, portMAX_DELAY);
  if (nodeId == NODE_ID_BOX) {
    uint32_t now = millis();
    for (uint8_t b = 0; b < CMD_BITS; b++) {
      if (cmd & (1U << b)) {
        uint8_t next = bcastSeq[b] + 1;
        if (next == 0) next = 1;
        bcastSeq[b] = next;
        bcastAtMs[b] = now;
      }
    }
  } else {
    pendingCmdNode[nodeId] |= cmd;
    pendingNodeAtMs[nodeId] = millis();
  }
  xSemaphoreGive(ackCmdMtx);
}

void linkLoop() {
  if (!rxQueue) return;
  RxItem item;
  while (xQueueReceive(rxQueue, &item, 0) == pdTRUE) {
    const PacketHeader* h = (const PacketHeader*)item.data;
    LastRx& last = lastRx[h->node_id];
    bool isDup = last.have && h->seq == last.seq && h->type == last.type;
    // ถ้าเป็น packet ซ้ำ ส่ง cmd เดิมของรอบแรกซ้ำ (กัน ACK ที่มี cmd หายกลางอากาศ — E4)
    uint8_t cmd = isDup ? last.lastAckCmd : takeAckCmd(h->node_id, h->type);
    sendAck(item.mac, h, cmd);
    if (!isDup) {
      last.seq = h->seq;
      last.type = h->type;
      last.lastAckCmd = cmd;
      last.have = true;
    }
    if (userCb) userCb(h->type, item.data, item.len, isDup);
  }
}

uint8_t linkChannel() {
  uint8_t ch;
  wifi_second_chan_t second;
  esp_wifi_get_channel(&ch, &second);
  return ch;
}
