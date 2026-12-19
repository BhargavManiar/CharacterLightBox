#include <NimBLEDevice.h>
#include <Update.h>
#include <esp_system.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <mbedtls/md.h>
#include "ble_ota.h"
#include "secrets.h"
#include "config.h"
#include "matrix.h"
#include "anim_control.h"
#include "ota.h"
#include "credentials.h"

// ---------------------------------------------------------------------------
// Protocol (must match ble_ota.html). All numbers are little-endian.
//
//   nonce char (READ)   : every read returns 16 fresh random bytes
//   ctrl  char (WRITE, NOTIFY)
//        START  = 0x01, size(4), crc32(4), hmac(32)
//                 hmac = HMAC-SHA256(key = admin password, msg = nonce(16) + size(4) + crc32(4))
//        END    = 0x02
//        ABORT  = 0x03
//        notifications: one status byte (see ST_* below)
//   data  char (WRITE, WRITE_NR) : offset(4) + firmware bytes. The client streams these with
//        write-without-response (fast). Packets can get lost, so every packet carries its offset:
//        the device only accepts the packet that continues exactly where it stopped, ignores
//        duplicates, and answers a gap with RESEND so the client goes back and sends it again.
//   READY notification  = 0x00, chunk(2), window(2)   chunk = bytes per write, window = max unacknowledged bytes
//   ACK    notification = 0x02, bytesReceived(4)       sent every few KB (and repeated while idle)
//   RESEND notification = 0x03, expectedOffset(4)      a packet was missed: continue from this offset
// ---------------------------------------------------------------------------
#define SERVICE_UUID "d7a3a8e0-4b6f-4a3e-9c1d-5e2f8b7a1c01"
#define NONCE_UUID   "d7a3a8e0-4b6f-4a3e-9c1d-5e2f8b7a1c02"
#define CTRL_UUID    "d7a3a8e0-4b6f-4a3e-9c1d-5e2f8b7a1c03"
#define DATA_UUID    "d7a3a8e0-4b6f-4a3e-9c1d-5e2f8b7a1c04"

enum : uint8_t { CMD_START = 0x01, CMD_END = 0x02, CMD_ABORT = 0x03 };
enum : uint8_t {
  ST_READY = 0x00, ST_DONE = 0x01,
  ST_BAD_AUTH = 0xE0, ST_BEGIN_FAIL = 0xE1, ST_WRITE_FAIL = 0xE2,
  ST_CRC_FAIL = 0xE3, ST_SIZE_FAIL = 0xE4, ST_BUSY = 0xE5, ST_BAD_REQUEST = 0xE6, ST_OVERRUN = 0xE7
};
enum : uint8_t { ST_ACK = 0x02, ST_RESEND = 0x03 };
#define QUEUE_DEPTH 40

#if BLE_OTA_ENABLED

#if BLE_OTA_DEBUG
#define DBG(...) Serial.printf(__VA_ARGS__)
#else
#define DBG(...) do {} while (0)
#endif

// Work is handed from the Bluetooth callbacks to a worker task through this queue,
// so slow flash writes never block the Bluetooth stack.
enum : uint8_t { ITEM_DATA, ITEM_CTRL, ITEM_DISCONNECT };
struct Item { uint8_t type; uint16_t len; uint8_t data[512]; };

static QueueHandle_t         queue = nullptr;
static NimBLECharacteristic* nonceChar = nullptr;
static NimBLECharacteristic* ctrlChar  = nullptr;
static NimBLECharacteristic* dataChar  = nullptr;

static uint8_t nonce[16];
static volatile uint16_t peerMtu = 23;   // updated when the phone/PC negotiates a bigger packet size
static volatile bool nonceValid = false;

static volatile bool overrun = false;   // set if the queue was full and data had to be dropped

static void enqueue(uint8_t type, const uint8_t* d, size_t n) {
  if (n > sizeof(((Item*)0)->data)) return;
  Item* it = (Item*)malloc(offsetof(Item, data) + n);
  if (!it) { overrun = true; return; }
  it->type = type;
  it->len = n;
  if (n) memcpy(it->data, d, n);
  if (xQueueSend(queue, &it, pdMS_TO_TICKS(100)) != pdTRUE) {   // the client is meant to pace itself, so this is an error
    free(it);
    overrun = true;
  }
}

class NonceCallbacks : public NimBLECharacteristicCallbacks {
  void onRead(NimBLECharacteristic* c, NimBLEConnInfo& connInfo) override {
    esp_fill_random(nonce, sizeof(nonce));
    nonceValid = true;
    DBG("BLE OTA: challenge read\n");
    c->setValue(nonce, sizeof(nonce));
  }
} nonceCallbacks;

class WriteCallbacks : public NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic* c, NimBLEConnInfo& connInfo) override {
    const NimBLEAttValue& v = c->getValue();
    enqueue(c == dataChar ? ITEM_DATA : ITEM_CTRL, v.data(), v.length());
  }
} writeCallbacks;

class ServerCallbacks : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer* s, NimBLEConnInfo& connInfo) override {
    peerMtu = 23;
    DBG("BLE OTA: client connected\n");
    s->updateConnParams(connInfo.getConnHandle(), 6, 12, 0, 200);    // ask for 7.5-15 ms: faster transfers
  }
  void onMTUChange(uint16_t mtu, NimBLEConnInfo& connInfo) override {
    peerMtu = mtu;
    DBG("BLE OTA: MTU is now %u\n", mtu);
  }
  void onDisconnect(NimBLEServer* s, NimBLEConnInfo& connInfo, int reason) override {
    DBG("BLE OTA: client disconnected (reason %d)\n", reason);
    enqueue(ITEM_DISCONNECT, nullptr, 0);
    NimBLEDevice::startAdvertising();
  }
} serverCallbacks;

// ---------- helpers ----------
static uint32_t rd32(const uint8_t* p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint32_t crc32Update(uint32_t crc, const uint8_t* d, size_t n) {   // same as zlib's crc32()
  crc = ~crc;
  while (n--) {
    crc ^= *d++;
    for (int k = 0; k < 8; k++) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
  }
  return ~crc;
}

static bool authOk(const uint8_t* size4, const uint8_t* crc4, const uint8_t* mac) {
  uint8_t msg[24];
  memcpy(msg, nonce, 16);
  memcpy(msg + 16, size4, 4);
  memcpy(msg + 20, crc4, 4);
  uint8_t expect[32];
  const mbedtls_md_info_t* info = mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
  char pw[ADMIN_PASSWORD_MAX + 1];
  adminPasswordCopy(pw, sizeof(pw));                   // the current admin password (may have been changed on the web page)
  if (mbedtls_md_hmac(info, (const uint8_t*)pw, strlen(pw),
                      msg, sizeof(msg), expect) != 0) return false;
  uint8_t diff = 0;                                    // constant-time compare
  for (int i = 0; i < 32; i++) diff |= expect[i] ^ mac[i];
  return diff == 0;
}

static void notifyStatus(uint8_t st) { ctrlChar->notify(&st, 1); }

// ---------- worker: runs the update state machine ----------
static bool     receiving = false;
static uint32_t expectSize = 0, expectCrc = 0, received = 0, runningCrc = 0;
static int      lastLit = -1;
static uint32_t lastActivityMs = 0;
static uint32_t ackEvery = 0, lastAck = 0;
static bool     endPending = false;   // END arrived before the last data packets
static uint32_t lastAckMs = 0;
static uint32_t lastResendMs = 0, lastResendOffset = 0xFFFFFFFF;

static void sendAck() {                                           // tell the client how many bytes we have written
  lastAck = received;
  lastAckMs = millis();
  uint8_t ack[5] = { ST_ACK, (uint8_t)received, (uint8_t)(received >> 8), (uint8_t)(received >> 16), (uint8_t)(received >> 24) };
  if (!ctrlChar->notify(ack, sizeof(ack))) DBG("BLE OTA: ACK notification could not be sent\n");
}

static void finishUpdateMode() {        // give the matrix back to the animations
  otaActive = false;
  currentAnim = lastAnim;
}

static void failUpdate(uint8_t status) {
  endPending = false;
  DBG("BLE OTA: update failed, status 0x%02x (received %u of %u bytes)\n", status, (unsigned)received, (unsigned)expectSize);
  Update.abort();
  receiving = false;
  notifyStatus(status);
  finishUpdateMode();
}

static void abortQuietly() {
  if (!receiving) return;
  endPending = false;
  DBG("BLE OTA: update aborted\n");
  Update.abort();
  receiving = false;
  finishUpdateMode();
}

static void handleStart(const Item* it) {
  DBG("BLE OTA: START received (%u bytes, MTU %u)\n", it->len, (unsigned)peerMtu);
  if (it->len != 41) { notifyStatus(ST_BAD_REQUEST); return; }
  if (otaActive)     { notifyStatus(ST_BUSY); return; }          // WiFi update running, or already started
  if (!nonceValid)   { notifyStatus(ST_BAD_AUTH); return; }
  nonceValid = false;                                              // each nonce works once
  if (!authOk(it->data + 1, it->data + 5, it->data + 9)) {
    DBG("BLE OTA: wrong password\n");
    notifyStatus(ST_BAD_AUTH);
    return;
  }

  expectSize = rd32(it->data + 1);
  expectCrc  = rd32(it->data + 5);
  DBG("BLE OTA: password OK, firmware %u bytes, erasing flash...\n", (unsigned)expectSize);
  enterUpdateMode();
  if (expectSize == 0 || !Update.begin(expectSize)) {              // erases the new slot: can take a few seconds
    Update.abort();
    notifyStatus(ST_BEGIN_FAIL);
    finishUpdateMode();
    return;
  }
  receiving = true;
  received = 0;
  runningCrc = 0;
  lastLit = -1;
  overrun = false;
  endPending = false;
  lastResendOffset = 0xFFFFFFFF;

  // Tell the client how big each write can be (negotiated packet size minus 3 bytes of overhead)
  // and how many bytes it may have in flight before waiting for an ACK.
  uint16_t chunk = peerMtu > 23 ? peerMtu - 3 : 20;
  if (chunk > 240) chunk = 240;
  uint16_t window = (QUEUE_DEPTH - 8) * chunk;
  ackEvery = (uint32_t)chunk * 8;
  lastAck = 0;
  uint8_t ready[5] = { ST_READY, (uint8_t)(chunk & 255), (uint8_t)(chunk >> 8),
                       (uint8_t)(window & 255), (uint8_t)(window >> 8) };
  ctrlChar->notify(ready, sizeof(ready));
  DBG("BLE OTA: ready, chunk %u bytes, window %u bytes\n", chunk, window);
}

static void finishUpdate();

static void handleData(const Item* it) {
  if (!receiving) return;
  if (overrun) { overrun = false; DBG("BLE OTA: input queue overflowed, relying on resend\n"); }
  if (it->len < 5) return;                                         // 4-byte offset + at least 1 data byte

  uint32_t offset = rd32(it->data);
  const uint8_t* payload = it->data + 4;
  uint16_t n = it->len - 4;

  if (offset != received) {
    // A packet went missing: ask for it again, once per gap (repeat after 500 ms in case the request itself got lost)
    if (offset > received && (received != lastResendOffset || millis() - lastResendMs >= 500)) {
      lastResendOffset = received;
      lastResendMs = millis();
      DBG("BLE OTA: gap, got offset %u but expected %u, asking for a resend\n", (unsigned)offset, (unsigned)received);
      uint8_t rs[5] = { ST_RESEND, (uint8_t)received, (uint8_t)(received >> 8), (uint8_t)(received >> 16), (uint8_t)(received >> 24) };
      ctrlChar->notify(rs, sizeof(rs));
    }
    return;                                                        // duplicates (offset < received) are simply ignored
  }

  if (received + n > expectSize) { failUpdate(ST_SIZE_FAIL); return; }
  if (Update.write((uint8_t*)payload, n) != n) { failUpdate(ST_WRITE_FAIL); return; }
  runningCrc = crc32Update(runningCrc, payload, n);
  received += n;
  if (received - lastAck >= ackEvery || received == expectSize) sendAck();
  if ((received & 0xFFFF) < n) DBG("BLE OTA: %u / %u bytes\n", (unsigned)received, (unsigned)expectSize);
  if (endPending && received == expectSize) finishUpdate();       // the early END can complete now

  int lit = (uint64_t)received * NUM_LEDS / expectSize;
  if (lit != lastLit) { lastLit = lit; showProgress(received, expectSize); }
}

static void finishUpdate() {
  endPending = false;
  if (received != expectSize)  { failUpdate(ST_SIZE_FAIL); return; }
  if (runningCrc != expectCrc) { failUpdate(ST_CRC_FAIL); return; }
  if (!Update.end(true))       { failUpdate(ST_WRITE_FAIL); return; }
  receiving = false;
  DBG("BLE OTA: update verified, restarting\n");
  notifyStatus(ST_DONE);
  vTaskDelay(pdMS_TO_TICKS(800));                                  // let the notification go out
  ESP.restart();
}

static void handleEnd() {
  if (!receiving) { notifyStatus(ST_BAD_REQUEST); return; }
  if (received < expectSize) {                      // END can overtake the last streamed data packets
    endPending = true;
    DBG("BLE OTA: END arrived early (%u of %u bytes), waiting for the rest\n", (unsigned)received, (unsigned)expectSize);
    return;
  }
  finishUpdate();
}

static void onIdle() {
  uint32_t idle = millis() - lastActivityMs;
  if (endPending && idle > 5000) {
    failUpdate(ST_SIZE_FAIL);                                      // END came but the data never completed
  } else if (idle > 30000) {
    abortQuietly();                                                // client went quiet
  } else if (millis() - lastAckMs >= 500) {
    DBG("BLE OTA: idle, %u of %u bytes written\n", (unsigned)received, (unsigned)expectSize);
    sendAck();                                                     // repeat the ACK so one lost notification can't stall the client
  }
}

static void bleOtaTask(void*) {
  for (;;) {
    Item* it = nullptr;
    if (xQueueReceive(queue, &it, pdMS_TO_TICKS(200)) == pdTRUE && it) {
      lastActivityMs = millis();
      if (it->type == ITEM_DATA) {
        handleData(it);
      } else if (it->type == ITEM_CTRL && it->len >= 1) {
        switch (it->data[0]) {
          case CMD_START: handleStart(it); break;
          case CMD_END:   handleEnd();     break;
          case CMD_ABORT: abortQuietly();  break;
        }
      } else if (it->type == ITEM_DISCONNECT) {
        abortQuietly();                                            // phone walked away mid-update
      }
      free(it);
    } else if (receiving) {
      onIdle();                                                    // nothing to do right now
    }
  }
}

void bleOtaBegin() {
  queue = xQueueCreate(QUEUE_DEPTH, sizeof(Item*));

  NimBLEDevice::init(OTA_HOSTNAME);
  NimBLEDevice::setMTU(247);
  NimBLEServer* bleServer = NimBLEDevice::createServer();
  bleServer->setCallbacks(&serverCallbacks);

  NimBLEService* svc = bleServer->createService(SERVICE_UUID);
  nonceChar = svc->createCharacteristic(NONCE_UUID, NIMBLE_PROPERTY::READ, 16);
  nonceChar->setCallbacks(&nonceCallbacks);
  ctrlChar  = svc->createCharacteristic(CTRL_UUID, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::NOTIFY, 64);
  ctrlChar->setCallbacks(&writeCallbacks);
  dataChar  = svc->createCharacteristic(DATA_UUID, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR, 512);
  dataChar->setCallbacks(&writeCallbacks);

  NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
  adv->setName(OTA_HOSTNAME);
  adv->addServiceUUID(SERVICE_UUID);
  adv->enableScanResponse(true);
  adv->setMinInterval(400);          // 250-500 ms: light on the radio, still quick to find
  adv->setMaxInterval(800);
  adv->start();

  xTaskCreate(bleOtaTask, "bleota", 8192, NULL, 1, NULL);
  Serial.printf("Bluetooth update service ready as \"%s\" (open ble_ota.html in Chrome)\n", OTA_HOSTNAME);
}

#else
void bleOtaBegin() {}
#endif
