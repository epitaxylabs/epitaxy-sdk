// Bluetooth LE peripheral "epx-s3-A": battery service 180f (2a19 = 87 %) and a custom service e5710001 with a text to read (..02),
// a value to write (..03) and a counter that notifies five times a second (..04).
// Boards share the air: give your own firmware a name of its own.
#include <Arduino.h>
#include <BLE.h>
#define EPX(n) BLEUUID("e571000" n "-6570-6974-6178-790000000001")
static BLECharacteristic cnt;

static void ble_setup() {
  bool ok = (bool)BLE.begin("epx-s3-A");
  BLEServer srv = BLE.createServer();
  srv.onConnect([](BLEServer, const BLEConnInfo &) { Serial.println("ble connected"); });
  srv.onDisconnect([](BLEServer, const BLEConnInfo &, uint8_t) {
    Serial.println("ble disconnected");
    BLE.startAdvertising();
  });
  BLEService bat = srv.createService(BLEUUID("180f"));
  uint8_t level = 87;
  bat.createCharacteristic(BLEUUID("2a19"), BLEProperty::Read, BLEPermission::ReadOpen).setValue(&level, 1);
  BLEService s = srv.createService(EPX("1"));
  s.createCharacteristic(EPX("2"), BLEProperty::Read, BLEPermission::ReadOpen).setValue(String("hello from s3"));
  BLECharacteristic rw = s.createCharacteristic(EPX("3"), BLEProperty::Read | BLEProperty::Write, BLEPermission::ReadWriteOpen);
  rw.setValue(String("-"));
  rw.onWrite([](BLECharacteristic c, const BLEConnInfo &) { Serial.printf("ble write %s\r\n", c.getStringValue().c_str()); });
  cnt = s.createCharacteristic(EPX("4"), BLEProperty::Read | BLEProperty::Notify, BLEPermission::ReadOpen);
  ok = ok && (bool)srv.start();
  BLEAdvertising a = BLE.getAdvertising();
  a.addServiceUUID(BLEUUID("180f"));
  a.setInterval(100, 100);  // ms
  ok = ok && (bool)a.start();
  Serial.println(ok ? "ble advertising epx-s3-A" : "ble FAILED");
}

void setup() {
  Serial.begin(115200);
  ble_setup();
  Serial.println("ble ready");
}

void loop() {
  static uint32_t v;
  delay(200);
  cnt.setValue(v++);
  if (cnt.getSubscribedCount()) cnt.notify();
}
