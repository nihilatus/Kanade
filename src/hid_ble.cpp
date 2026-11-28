#include "hid_ble.h"

#include <atomic>
#include <string.h>

#include <Arduino.h>
#include <freertos/task.h>
#include <BLE2902.h>
#include <BLEDevice.h>
#include <BLEHIDDevice.h>
#include <BLESecurity.h>
#include <BLEServer.h>
#include "class/hid/hid_device.h"

#include "console_log.h"
#include "host_layout.h"

// Same 8-byte boot keyboard report USBHIDKeyboard sends, without a report-id
// prefix. The id lives in the report map and in the Report Reference
// descriptor. Usages run 0–255 so pressRaw of Henkan and the other JIS keys
// matches the USB descriptor.
static uint8_t g_report_map[] = {TUD_HID_REPORT_DESC_KEYBOARD(HID_REPORT_ID(1))};

static constexpr uint8_t kReportId = 1;
static constexpr uint16_t kNotifyBit = 0x0001;
static constexpr uint32_t kInflightTimeoutMs = 100;

struct KeyReport {
  uint8_t modifiers;
  uint8_t reserved;
  uint8_t keys[6];
};
static_assert(sizeof(KeyReport) == 8, "BLE input report matches the USB keyboard report");

// Notifications accepted by NimBLE and not yet reported back by NOTIFY_TX.
// Bluedroid has no transmit-complete event, so inflight stays zero there.
// A completion that never arrives is expired so the queued report can be
// sent again. discard is that expired notify: the next completion eats it
// and must not retire the report submitted after the expiry. If that
// completion never shows up, discard itself times out.
struct BleState {
  KeyReport report{};
  BLECharacteristic *input = nullptr;
  std::atomic<bool> connected{false};
  std::atomic<bool> subscribed{false};
  std::atomic<bool> drop{false};
  bool started = false;
  std::atomic<uint8_t> inflight{0};
  std::atomic<uint8_t> discard{0};
  std::atomic<uint32_t> inflight_since{0};
  std::atomic<uint32_t> discard_since{0};
  // Set to the caller around notify(). The synchronous onStatus runs on that
  // task; NOTIFY_TX runs on the NimBLE host task. A plain flag would hide the
  // completion if it arrived before notify() returned.
  std::atomic<TaskHandle_t> notify_task{nullptr};
  std::atomic<bool> notify_ok{false};
};

static BleState g_ble;

static bool notifications_on() {
  if (!g_ble.connected.load()) return false;
#if defined(CONFIG_BLUEDROID_ENABLED)
  if (g_ble.input == nullptr) return false;
  BLE2902 *cccd = static_cast<BLE2902 *>(
      g_ble.input->getDescriptorByUUID(BLEUUID((uint16_t)0x2902)));
  return cccd != nullptr && cccd->getNotifications();
#else
  return g_ble.subscribed.load();
#endif
}

static void clear_inflight() {
  g_ble.inflight.store(0);
  g_ble.discard.store(0);
}

static void release_one() {
  uint8_t cur = g_ble.inflight.load();
  while (cur > 0 && !g_ble.inflight.compare_exchange_weak(cur, static_cast<uint8_t>(cur - 1))) {
  }
}

static void note_complete() {
  uint8_t discard = g_ble.discard.load();
  if (discard > 0 &&
      g_ble.discard.compare_exchange_strong(discard, static_cast<uint8_t>(discard - 1)))
    return;
  release_one();
}

static void expire_inflight() {
  if (g_ble.inflight.exchange(0) == 0) return;
  g_ble.discard.fetch_add(1);
  g_ble.discard_since.store(millis());
}

static void note_subscription(bool now) {
  const bool was = g_ble.subscribed.exchange(now);
  if (was == now) return;
  clear_inflight();
  if (now) console_println("BLE subscribed");
  else g_ble.drop.store(true);
}

class InputCallbacks : public BLECharacteristicCallbacks {
  void onStatus(BLECharacteristic *characteristic, Status status, uint32_t code) override {
    (void)characteristic;
    (void)code;
    if (g_ble.notify_task.load() == xTaskGetCurrentTaskHandle()) {
      g_ble.notify_ok.store(status == BLECharacteristicCallbacks::Status::SUCCESS_NOTIFY);
      return;
    }
#if defined(CONFIG_NIMBLE_ENABLED)
    // Success or failure: the controller is done with this buffer.
    // A discard count belongs to a notify that already timed out.
    (void)status;
    note_complete();
#else
    (void)status;
#endif
  }
#if defined(CONFIG_NIMBLE_ENABLED)
  void onSubscribe(BLECharacteristic *characteristic, ble_gap_conn_desc *desc,
                   uint16_t subValue) override {
    (void)characteristic;
    (void)desc;
    note_subscription((subValue & kNotifyBit) != 0);
  }
#endif
};

class ServerCallbacks : public BLEServerCallbacks {
  void onConnect(BLEServer *server) override {
    (void)server;
    g_ble.connected.store(true);
    console_println("BLE connected");
  }
  void onDisconnect(BLEServer *server) override {
    g_ble.connected.store(false);
    g_ble.subscribed.store(false);
    clear_inflight();
    g_ble.drop.store(true);
    console_println("BLE disconnected");
    if (server != nullptr) server->startAdvertising();
    else BLEDevice::startAdvertising();
  }
};

class SecurityCallbacks : public BLESecurityCallbacks {
  bool onSecurityRequest() override { return true; }
  uint32_t onPassKeyRequest() override { return 0; }
  bool onConfirmPIN(uint32_t pin) override {
    (void)pin;
    return false;
  }
  bool onAuthorizationRequest(uint16_t connHandle, uint16_t attrHandle, bool isRead) override {
    (void)connHandle;
    (void)attrHandle;
    (void)isRead;
    return true;
  }
#if defined(CONFIG_NIMBLE_ENABLED)
  void onAuthenticationComplete(ble_gap_conn_desc *desc, int status) override {
    (void)desc;
    console_println(status == 0 ? "BLE encrypted" : "BLE auth failed");
  }
#elif defined(CONFIG_BLUEDROID_ENABLED)
  void onAuthenticationComplete(esp_ble_auth_cmpl_t desc) override {
    console_println(desc.success ? "BLE encrypted" : "BLE auth failed");
  }
#endif
};

static InputCallbacks g_input_cb;
static ServerCallbacks g_server_cb;
static SecurityCallbacks g_security_cb;

static bool send_report() {
  if (g_ble.input == nullptr || !notifications_on()) return false;
  g_ble.input->setValue(reinterpret_cast<uint8_t *>(&g_ble.report), sizeof(g_ble.report));
  g_ble.notify_ok.store(false);
#if defined(CONFIG_NIMBLE_ENABLED)
  // Count this attempt before notify(). A completion that arrives inside the
  // call must not be stranded after a later increment.
  const uint8_t prev = g_ble.inflight.fetch_add(1);
  if (prev == 0) g_ble.inflight_since.store(millis());
#endif
  g_ble.notify_task.store(xTaskGetCurrentTaskHandle());
  g_ble.input->notify();
  g_ble.notify_task.store(nullptr);
  if (g_ble.notify_ok.load()) return true;
#if defined(CONFIG_NIMBLE_ENABLED)
  // The caller saw the reject. The host task does not also complete this one.
  release_one();
#endif
  return false;
}

static bool slot_free(uint8_t usage) {
  if (usage == 0 || usage >= 0xA5) return true;
  for (uint8_t slot : g_ble.report.keys) {
    if (slot == usage || slot == 0) return true;
  }
  return false;
}

static HidSend press_raw(uint8_t k) {
  if (!slot_free(k)) return HidSend::Skip;
  if (k >= 0xE0 && k < 0xE8) {
    g_ble.report.modifiers = static_cast<uint8_t>(g_ble.report.modifiers | (1u << (k - 0xE0)));
  } else if (k != 0 && k < 0xA5) {
    bool found = false;
    for (uint8_t slot : g_ble.report.keys) {
      if (slot == k) {
        found = true;
        break;
      }
    }
    if (!found) {
      bool placed = false;
      for (uint8_t &slot : g_ble.report.keys) {
        if (slot == 0) {
          slot = k;
          placed = true;
          break;
        }
      }
      if (!placed) return HidSend::Skip;
    }
  } else if (g_ble.report.modifiers == 0) {
    return HidSend::Skip;
  }
  return send_report() ? HidSend::Sent : HidSend::Retry;
}

static HidSend press_ascii(uint8_t code) {
  const LayoutPress key = layout_resolve_press(&kLayoutJis, code);
  if (!key.present) return HidSend::Skip;
  if (!slot_free(key.usage)) return HidSend::Skip;
  g_ble.report.modifiers = static_cast<uint8_t>(g_ble.report.modifiers | key.modifiers);
  return press_raw(key.usage);
}

bool hid_ble_ready() { return g_ble.started && notifications_on(); }

bool hid_ble_can_send() {
  if (!notifications_on()) return false;
#if defined(CONFIG_NIMBLE_ENABLED)
  if (g_ble.discard.load() != 0) {
    if (static_cast<uint32_t>(millis() - g_ble.discard_since.load()) < kInflightTimeoutMs) {
      return false;
    }
    g_ble.discard.store(0);
  }
  if (g_ble.inflight.load() == 0) return true;
  if (static_cast<uint32_t>(millis() - g_ble.inflight_since.load()) < kInflightTimeoutMs) {
    return false;
  }
  expire_inflight();
  return false;
#else
  return true;
#endif
}

bool hid_ble_take_drop() { return g_ble.drop.exchange(false); }

HidSend hid_ble_press(uint8_t code) { return press_ascii(code); }

HidSend hid_ble_press_raw(uint8_t code) { return press_raw(code); }

HidSend hid_ble_release_all() {
  memset(&g_ble.report, 0, sizeof(g_ble.report));
  if (!notifications_on()) return HidSend::Retry;
  return send_report() ? HidSend::Sent : HidSend::Retry;
}

bool hid_ble_begin() {
  if (g_ble.started) return true;
#if !defined(CONFIG_NIMBLE_ENABLED) && !defined(CONFIG_BLUEDROID_ENABLED)
  console_println("BLE stack missing");
  return false;
#else
  if (!BLEDevice::init("Kanade")) {
    console_println("BLE init failed");
    return false;
  }
  // init() leaves the bonding flag off. Turn on Just Works bonding after it,
  // and distribute the identity key so a later boot can reconnect a bonded
  // host. Nothing here erases the stack's bond store.
  BLESecurity security;
  security.setCapability(ESP_IO_CAP_NONE);
  security.setAuthenticationMode(true, false, true);
  security.setInitEncryptionKey(ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK);
  security.setRespEncryptionKey(ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK);
  BLEDevice::setSecurityCallbacks(&g_security_cb);

  BLEServer *server = BLEDevice::createServer();
  server->setCallbacks(&g_server_cb);
  BLEHIDDevice *hid = new BLEHIDDevice(server);
  hid->manufacturer()->setValue(String("Kanade"));
  hid->pnp(0x02, 0x303A, 0x4004, 0x0100);
  hid->hidInfo(0x00, 0x02);
  hid->reportMap(g_report_map, sizeof(g_report_map));
  hid->setBatteryLevel(100);
  g_ble.input = hid->inputReport(kReportId);
  g_ble.input->setCallbacks(&g_input_cb);
  hid->startServices();

  BLEAdvertising *advertising = BLEDevice::getAdvertising();
  advertising->addServiceUUID(BLEUUID((uint16_t)0x1812));
  advertising->setAppearance(HID_KEYBOARD);
  advertising->setScanResponse(true);
  advertising->setMaxPreferred(0x0C);
  advertising->setMinPreferred(0x06);
  if (!advertising->start()) {
    console_println("BLE advertising failed");
    return false;
  }
  g_ble.started = true;
  console_println("BLE advertising");
  return true;
#endif
}
