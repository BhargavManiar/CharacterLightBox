#include <NimBLEDevice.h>
#include <Update.h>
#include <WiFi.h>
#include <mbedtls/gcm.h>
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
//        WIFI   = 0x04, AES-256-GCM(ciphertext + 16-byte tag) of [ssidLen][ssid][pwLen][pw]
//                 key = PBKDF2-HMAC-SHA256(admin password, "character-light-box-wifi" + nonce, 5000 iterations), IV = nonce[0..11]
//                 the board tests the Wi-Fi login, saves it only if it works, then restarts
//        SCAN   = 0x05 : the board replies with SCAN_ITEM notifications, then SCAN_DONE
//        PASSWORD = 0x06, AES-256-GCM(ciphertext + tag) of [newLen][new password], same scheme but the key salt is
//                 "ledmatrix-pass" + nonce and the key comes from the CURRENT admin password (so decrypting proves it)
//   FACTORY_RESET = 0x07, AES-256-GCM tag over an empty payload, key salt "ledmatrix-wipe" + nonce
//   READY notification  = 0x00, chunk(2), window(2)   chunk = bytes per write, window = max unacknowledged bytes
//   ACK    notification = 0x02, bytesReceived(4)       sent every few KB (and repeated while idle)
//   RESEND notification = 0x03, expectedOffset(4)      a packet was missed: continue from this offset
// ---------------------------------------------------------------------------
#define SERVICE_UUID "d7a3a8e0-4b6f-4a3e-9c1d-5e2f8b7a1c01"
#define NONCE_UUID   "d7a3a8e0-4b6f-4a3e-9c1d-5e2f8b7a1c02"
#define CTRL_UUID    "d7a3a8e0-4b6f-4a3e-9c1d-5e2f8b7a1c03"
#define DATA_UUID    "d7a3a8e0-4b6f-4a3e-9c1d-5e2f8b7a1c04"

enum : uint8_t { CMD_START = 0x01, CMD_END = 0x02, CMD_ABORT = 0x03, CMD_WIFI = 0x04, CMD_SCAN = 0x05, CMD_PASSWORD = 0x06, CMD_FACTORY_RESET = 0x07 };
enum : uint8_t {
  ST_READY = 0x00, ST_DONE = 0x01,
  ST_BAD_AUTH = 0xE0, ST_BEGIN_FAIL = 0xE1, ST_WRITE_FAIL = 0xE2,
  ST_CRC_FAIL = 0xE3, ST_SIZE_FAIL = 0xE4, ST_BUSY = 0xE5, ST_BAD_REQUEST = 0xE6, ST_OVERRUN = 0xE7
};
enum : uint8_t { ST_ACK = 0x02, ST_RESEND = 0x03, ST_SCAN_ITEM = 0x06, ST_SCAN_DONE = 0x07, ST_WIFI_OK = 0x08, ST_PASSWORD_OK = 0x09, ST_RESET_OK = 0x0A, ST_WIFI_FAIL = 0xE8, ST_RESET_FAIL = 0xE9 };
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
  if (otaActive)     { notifyStatus(ST_BUSY); return; }          // Wi-Fi update running, or already started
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

// ---------- Wi-Fi setup over Bluetooth ----------
#define WIFI_PBKDF2_ITER 5000

static bool pbkdf2Sha256(const char* pw, size_t pwLen, const uint8_t* salt, size_t saltLen, uint32_t iterations, uint8_t out[32]) {
  const mbedtls_md_info_t* info = mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
  mbedtls_md_context_t ctx;
  mbedtls_md_init(&ctx);
  if (mbedtls_md_setup(&ctx, info, 1) != 0) { mbedtls_md_free(&ctx); return false; }
  uint8_t block[64], u[32], t[32];
  if (saltLen > 60) { mbedtls_md_free(&ctx); return false; }
  memcpy(block, salt, saltLen);
  block[saltLen] = 0; block[saltLen + 1] = 0; block[saltLen + 2] = 0; block[saltLen + 3] = 1;   // block counter = 1
  bool ok = mbedtls_md_hmac_starts(&ctx, (const uint8_t*)pw, pwLen) == 0 &&
            mbedtls_md_hmac_update(&ctx, block, saltLen + 4) == 0 &&
            mbedtls_md_hmac_finish(&ctx, u) == 0;
  if (ok) {
    memcpy(t, u, 32);
    for (uint32_t i = 1; i < iterations && ok; i++) {
      ok = mbedtls_md_hmac_reset(&ctx) == 0 &&
           mbedtls_md_hmac_update(&ctx, u, 32) == 0 &&
           mbedtls_md_hmac_finish(&ctx, u) == 0;
      for (int k = 0; k < 32; k++) t[k] ^= u[k];
    }
    memcpy(out, t, 32);
  }
  mbedtls_md_free(&ctx);
  return ok;
}

enum SealResult { SEAL_OK, SEAL_BAD_REQUEST, SEAL_BAD_AUTH };

// Opens a command whose payload is encrypted with a key made from the admin password.
// Layout: command(1) + ciphertext(n) + tag(16). 'purpose' (14 bytes) keeps the keys for different
// commands apart, so a packet made for one command can't be replayed as another.
// A successful decrypt proves the sender knows the current admin password.
static SealResult openSealed(const Item* it, const char* purpose, uint8_t* plain, size_t* plainLen) {
  if (it->len < 1 + 16 || it->len > 1 + 97 + 16) return SEAL_BAD_REQUEST;
  size_t n = it->len - 1 - 16;
  if (!nonceValid) return SEAL_BAD_AUTH;
  nonceValid = false;                                              // each challenge works once

  char adminPw[ADMIN_PASSWORD_MAX + 1];
  adminPasswordCopy(adminPw, sizeof(adminPw));
  uint8_t salt[14 + 16];
  memcpy(salt, purpose, 14);
  memcpy(salt + 14, nonce, 16);
  uint8_t key[32];
  bool derived = pbkdf2Sha256(adminPw, strlen(adminPw), salt, sizeof(salt), WIFI_PBKDF2_ITER, key);
  memset(adminPw, 0, sizeof(adminPw));
  if (!derived) return SEAL_BAD_REQUEST;

  mbedtls_gcm_context gcm;
  mbedtls_gcm_init(&gcm);
  int rc = mbedtls_gcm_setkey(&gcm, MBEDTLS_CIPHER_ID_AES, key, 256);
  if (rc == 0) rc = mbedtls_gcm_auth_decrypt(&gcm, n, nonce, 12, nullptr, 0, it->data + 1 + n, 16, it->data + 1, plain);
  mbedtls_gcm_free(&gcm);
  memset(key, 0, sizeof(key));
  if (rc != 0) {                                                   // wrong password, or the data was tampered with
    vTaskDelay(pdMS_TO_TICKS(1000));                               // slows down password guessing
    return SEAL_BAD_AUTH;
  }
  *plainLen = n;
  return SEAL_OK;
}

static void handleWifi(const Item* it) {
  if (receiving || otaActive) { notifyStatus(ST_BUSY); return; }
  uint8_t plain[100];
  size_t n = 0;
  SealResult sr = openSealed(it, "ledmatrix-wifi", plain, &n);     // plaintext = ssidLen, ssid, pwLen, pw
  if (sr != SEAL_OK) {
    DBG("BLE OTA: WiFi request rejected\n");
    notifyStatus(sr == SEAL_BAD_AUTH ? ST_BAD_AUTH : ST_BAD_REQUEST);
    return;
  }

  if (n < 2) { notifyStatus(ST_BAD_REQUEST); return; }
  size_t ssidLen = plain[0];
  if (1 + ssidLen + 1 > n) { notifyStatus(ST_BAD_REQUEST); return; }
  size_t pwLen = plain[1 + ssidLen];
  if (2 + ssidLen + pwLen != n || ssidLen < 1 || ssidLen > 32 || (pwLen != 0 && (pwLen < 8 || pwLen > 63))) {
    notifyStatus(ST_BAD_REQUEST);
    return;
  }
  char ssid[33], wifiPw[64];
  memcpy(ssid, plain + 1, ssidLen);          ssid[ssidLen] = 0;
  memcpy(wifiPw, plain + 2 + ssidLen, pwLen); wifiPw[pwLen] = 0;
  memset(plain, 0, sizeof(plain));

  // Try the network before saving it, so a typo can't lock you out
  DBG("BLE OTA: testing WiFi \"%s\"\n", ssid);
  String oldSsid = wifiSsid(), oldPw = wifiPassword();
  WiFi.begin(ssid, wifiPw);
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) vTaskDelay(pdMS_TO_TICKS(250));

  if (WiFi.status() == WL_CONNECTED) {
    wifiSave(String(ssid), String(wifiPw));
    IPAddress ip = WiFi.localIP();
    uint8_t ok[5] = { ST_WIFI_OK, ip[0], ip[1], ip[2], ip[3] };
    ctrlChar->notify(ok, sizeof(ok));
    DBG("BLE OTA: WiFi works, saved. Restarting\n");
    vTaskDelay(pdMS_TO_TICKS(1000));                               // let the notification go out
    ESP.restart();
  } else {
    DBG("BLE OTA: could not join that network\n");
    WiFi.disconnect();
    if (oldSsid.length()) WiFi.begin(oldSsid.c_str(), oldPw.c_str());   // go back to what worked before
    notifyStatus(ST_WIFI_FAIL);
  }
  memset(wifiPw, 0, sizeof(wifiPw));
}

static void handlePassword(const Item* it) {
  if (receiving || otaActive) { notifyStatus(ST_BUSY); return; }
  uint8_t plain[100];
  size_t n = 0;
  SealResult sr = openSealed(it, "ledmatrix-pass", plain, &n);     // plaintext = newLen, new password
  if (sr != SEAL_OK) {
    DBG("BLE OTA: password change rejected\n");
    notifyStatus(sr == SEAL_BAD_AUTH ? ST_BAD_AUTH : ST_BAD_REQUEST);
    return;
  }
  if (n < 1) { notifyStatus(ST_BAD_REQUEST); return; }
  size_t len = plain[0];
  if (len < ADMIN_PASSWORD_MIN || len > ADMIN_PASSWORD_MAX || 1 + len != n) { notifyStatus(ST_BAD_REQUEST); return; }

  char newPw[ADMIN_PASSWORD_MAX + 1];
  memcpy(newPw, plain + 1, len);
  newPw[len] = 0;
  memset(plain, 0, sizeof(plain));
  bool ok = adminPasswordSet(String(newPw));                       // saved in flash; the web page, Arduino IDE and Bluetooth use it from now on
  memset(newPw, 0, sizeof(newPw));
  if (!ok) { notifyStatus(ST_BAD_REQUEST); return; }
  otaApplyPassword();
  DBG("BLE OTA: admin password changed\n");
  notifyStatus(ST_PASSWORD_OK);
}

static void handleFactoryReset(const Item* it) {
  if (receiving || otaActive) { notifyStatus(ST_BUSY); return; }
  uint8_t plain[1];
  size_t n = 0;
  SealResult sr = openSealed(it, "ledmatrix-wipe", plain, &n);
  if (sr != SEAL_OK) {
    DBG("BLE OTA: factory reset request rejected\n");
    notifyStatus(sr == SEAL_BAD_AUTH ? ST_BAD_AUTH : ST_BAD_REQUEST);
    return;
  }
  if (n != 0) { notifyStatus(ST_BAD_REQUEST); return; }

  setSettingsSavingEnabled(false);
  if (!clearLedPreferences()) {
    setSettingsSavingEnabled(true);
    notifyStatus(ST_RESET_FAIL);
    return;
  }
  DBG("BLE OTA: saved data cleared, restarting\n");
  notifyStatus(ST_RESET_OK);
  vTaskDelay(pdMS_TO_TICKS(800));
  ESP.restart();
}

static void handleScanCmd() {
  if (receiving || otaActive) { notifyStatus(ST_BUSY); return; }
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_RUNNING) {                                    // the web page started a scan: wait for it
    uint32_t t0 = millis();
    while ((n = WiFi.scanComplete()) == WIFI_SCAN_RUNNING && millis() - t0 < 15000) vTaskDelay(pdMS_TO_TICKS(100));
  } else {
    n = WiFi.scanNetworks();                                       // blocks for a few seconds
  }

  uint16_t maxSsid = peerMtu > 6 ? peerMtu - 6 : 0;                // what fits in one notification
  String seen[20];
  int sent = 0;
  for (int i = 0; i < n && sent < 20; i++) {
    String s = WiFi.SSID(i);
    if (s.length() == 0 || s.length() > 32 || s.length() > maxSsid) continue;
    bool dup = false;
    for (int k = 0; k < sent; k++) if (seen[k] == s) dup = true;
    if (dup) continue;
    seen[sent++] = s;
    uint8_t buf[3 + 32];
    buf[0] = ST_SCAN_ITEM;
    buf[1] = (uint8_t)(int8_t)WiFi.RSSI(i);
    buf[2] = WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? 1 : 0;
    memcpy(buf + 3, s.c_str(), s.length());
    ctrlChar->notify(buf, 3 + s.length());
    vTaskDelay(pdMS_TO_TICKS(25));                                 // don't flood the notification queue
  }
  WiFi.scanDelete();
  uint8_t done[2] = { ST_SCAN_DONE, (uint8_t)sent };
  ctrlChar->notify(done, sizeof(done));
}

static void handleCtrl(const Item* it) {
  switch (it->data[0]) {
    case CMD_START: handleStart(it); break;
    case CMD_END:   handleEnd();     break;
    case CMD_ABORT: abortQuietly();  break;
    case CMD_WIFI:  handleWifi(it);  break;
    case CMD_PASSWORD: handlePassword(it); break;
    case CMD_FACTORY_RESET: handleFactoryReset(it); break;
    case CMD_SCAN:  handleScanCmd(); break;
  }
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
        handleCtrl(it);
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
  ctrlChar  = svc->createCharacteristic(CTRL_UUID, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::NOTIFY, 160);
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
