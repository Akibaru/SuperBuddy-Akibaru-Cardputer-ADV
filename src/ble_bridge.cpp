#include "ble_bridge.h"
#include <NimBLEDevice.h>
#include <Arduino.h>
#include <string.h>
#include <atomic>

// NUS UUIDs — match upstream exactly so Claude Desktop's picker finds us.
#define NUS_SERVICE_UUID "6e400001-b5a3-f393-e0a9-e50e24dcca9e"
#define NUS_RX_UUID      "6e400002-b5a3-f393-e0a9-e50e24dcca9e"
#define NUS_TX_UUID      "6e400003-b5a3-f393-e0a9-e50e24dcca9e"

// 2KB ring buffer: sized for one heartbeat snapshot JSON with headroom.
// SPSC: rxHead written only by rxPush (NimBLE task), rxTail written only by
// bleRead (main task). std::atomic with acquire/release gives correct memory
// ordering without disabling interrupts, avoiding conflicts with keyboard I2C.
static const size_t RX_CAP = 2048;
static uint8_t rxBuf[RX_CAP];
static std::atomic<size_t> rxHead{0};
static std::atomic<size_t> rxTail{0};

static NimBLEServer*         server = nullptr;
static NimBLECharacteristic* txChar = nullptr;
static NimBLECharacteristic* rxChar = nullptr;
static volatile bool      connected = false;
static volatile uint16_t  mtu = 23;

static void rxPush(const uint8_t* p, size_t n) {
  size_t head = rxHead.load(std::memory_order_relaxed);
  size_t dropped = 0;
  for (size_t i = 0; i < n; i++) {
    size_t next = (head + 1) % RX_CAP;
    if (next == rxTail.load(std::memory_order_acquire)) { dropped = n - i; break; }
    rxBuf[head] = p[i];
    head = next;
  }
  rxHead.store(head, std::memory_order_release);
  if (dropped) Serial.printf("[ble] rx overflow, dropped %zu bytes\n", dropped);
}

class RxCallbacks : public NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic* c) override {
    std::string v = c->getValue();
    if (!v.empty()) rxPush((const uint8_t*)v.data(), v.size());
  }
};

class ServerCallbacks : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer* s, ble_gap_conn_desc* desc) override {
    connected = true;
    mtu = 23;  // will bump on ATT_MTU exchange
    Serial.println("[ble] connected");
  }
  void onDisconnect(NimBLEServer* s) override {
    connected = false;
    mtu = 23;
    Serial.println("[ble] disconnected — resuming advertising");
    NimBLEDevice::startAdvertising();
  }
  void onMTUChange(uint16_t newMtu, ble_gap_conn_desc* desc) override {
    mtu = newMtu;
    Serial.printf("[ble] mtu=%u\n", mtu);
  }
};

void bleInit(const char* deviceName) {
  NimBLEDevice::init(deviceName);
  NimBLEDevice::setPower(ESP_PWR_LVL_P9);
  NimBLEDevice::setMTU(185);  // macOS negotiates ~185 in practice

  server = NimBLEDevice::createServer();
  server->setCallbacks(new ServerCallbacks());

  NimBLEService* svc = server->createService(NUS_SERVICE_UUID);

  txChar = svc->createCharacteristic(
    NUS_TX_UUID,
    NIMBLE_PROPERTY::NOTIFY
  );

  rxChar = svc->createCharacteristic(
    NUS_RX_UUID,
    NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR
  );
  rxChar->setCallbacks(new RxCallbacks());

  svc->start();

  NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
  adv->addServiceUUID(NUS_SERVICE_UUID);
  adv->setScanResponse(true);
  adv->setMinPreferred(0x06);   // iOS-friendly 7.5ms connection interval
  adv->setMaxPreferred(0x12);
  NimBLEDevice::startAdvertising();
  Serial.printf("[ble] advertising as '%s'\n", deviceName);
}

bool bleConnected() { return connected; }

void bleClearBonds() {
  NimBLEDevice::deleteAllBonds();
}

size_t bleAvailable() {
  size_t h = rxHead.load(std::memory_order_acquire);
  size_t t = rxTail.load(std::memory_order_relaxed);
  return (h + RX_CAP - t) % RX_CAP;
}

int bleRead() {
  size_t t = rxTail.load(std::memory_order_relaxed);
  if (rxHead.load(std::memory_order_acquire) == t) return -1;
  int b = rxBuf[t];
  rxTail.store((t + 1) % RX_CAP, std::memory_order_release);
  return b;
}

size_t bleWrite(const uint8_t* data, size_t len) {
  if (!connected || !txChar) return 0;
  // ATT notify payload = MTU - 3. Cap at 180 to stay well under any peer's limit.
  size_t chunk = mtu > 3 ? mtu - 3 : 20;
  if (chunk > 180) chunk = 180;
  size_t sent = 0;
  while (sent < len) {
    size_t n = len - sent;
    if (n > chunk) n = chunk;
    txChar->setValue(const_cast<uint8_t*>(data + sent), n);
    txChar->notify();
    sent += n;
    delay(4);  // small yield so BLE stack flushes between chunks
  }
  return sent;
}
