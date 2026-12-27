// ESP32-S3 smoke test for an R1/P1 slot (pins: benchmark/boards/esp32-s3-devkitc.yaml).
// OUT0 1 kHz 50 %, OUT1 100 Hz 25 %, OUT2 follows IN0, OUT3 high, UART1 TX "T=<n>" at 10 Hz and echoes RX.
#include <Arduino.h>
#ifdef RADIO  // BLE peripheral "epx-s3-A": battery 180f/2a19 = 87; service e5710001: ..02 read, ..03 read/write, ..04 counter notify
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
#endif

#ifdef WIFI  // joins WIFI_SSID; NTP + HTTP + MQTT against the gateway (the test network's server), see platformio.ini
#include <WiFi.h>
#include <HTTPClient.h>
#include <PubSubClient.h>
#include <esp_sntp.h>
static WiFiClient mqtt_net;
static PubSubClient mqtt(mqtt_net);
static bool had_ip;

static void wifi_setup() {
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  mqtt.setCallback([](char *topic, uint8_t *p, unsigned int n) {
    String v((const char *)p, n);
    Serial.printf("mqtt %s %s\r\n", topic, v.c_str());
    mqtt.publish("epx/A/ack", v.c_str());
  });
  Serial.println("wifi joining " WIFI_SSID);
}

static void wifi_loop(uint32_t n) {  // called at 10 Hz
  bool up = WiFi.status() == WL_CONNECTED;
  if (up != had_ip) {
    had_ip = up;
    if (!up) {
      Serial.println("wifi lost");
      return;
    }
    IPAddress gw = WiFi.gatewayIP();
    Serial.printf("wifi ip %s gw %s rssi %d ch %d\r\n", WiFi.localIP().toString().c_str(), gw.toString().c_str(),
                  WiFi.RSSI(), WiFi.channel());
    static String ntp_server;  // kept: configTime stores the pointer, it does not copy the name
    ntp_server = gw.toString();
    configTime(0, 0, ntp_server.c_str(), "pool.ntp.org");  // the gateway may not serve time
    mqtt.setServer(gw, 1883);
  }
  if (!up) return;
  if (!mqtt.connected() && n % 10 == 0) {
    if (mqtt.connect("epx-s3-A")) {
      mqtt.subscribe("epx/A/cmd");
      Serial.println("mqtt connected");
    }
  }
  mqtt.loop();
  if (n % 10 == 5 && mqtt.connected()) mqtt.publish("epx/A/temp", "21.5");
  if (n % 20 == 0) {
    HTTPClient http;
    String base = "http://" + WiFi.gatewayIP().toString();
    http.setTimeout(1500);
    http.begin(base + "/api/time");
    int code = http.GET();
    Serial.printf("http get %d %s\r\n", code, code > 0 ? http.getString().c_str() : "");
    http.end();
    http.begin(base + "/api/report");
    http.addHeader("Content-Type", "text/plain");
    code = http.POST(String("n=") + n / 10);
    Serial.printf("http post %d\r\n", code);
    http.end();
  }
  static bool timed;
  if (!timed && sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED) {
    timed = true;
    Serial.printf("ntp time %ld\r\n", (long)time(nullptr));
  }
}
#endif

static const int OUT0 = 4, OUT1 = 5, OUT2 = 6, OUT3 = 7, IN0 = 15, UTX = 17, URX = 18;

static void IRAM_ATTR on_in0() { digitalWrite(OUT2, digitalRead(IN0)); }

void setup() {
  Serial.begin(115200);  // UART0 -> CH343 "COM" port
  Serial1.begin(115200, SERIAL_8N1, URX, UTX);
  pinMode(OUT2, OUTPUT);
  pinMode(OUT3, OUTPUT);
  digitalWrite(OUT3, HIGH);
  pinMode(IN0, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(IN0), on_in0, CHANGE);
  on_in0();
  ledcAttach(OUT0, 1000, 10);
  ledcWrite(OUT0, 512);
  ledcAttach(OUT1, 100, 10);
  ledcWrite(OUT1, 256);
#ifdef RADIO
  ble_setup();
#endif
#ifdef WIFI
  wifi_setup();
#endif
  Serial.println("smoke ready v1");
}

void loop() {
  static uint32_t n, next;
  if ((int32_t)(millis() - next) >= 0) {
    next = millis() + 100;
    Serial1.printf("T=%lu\r\n", (unsigned long)n);
    if (n % 10 == 0) Serial.printf("alive %lu\r\n", (unsigned long)(n / 10));
#ifdef WIFI
    wifi_loop(n);
#endif
#ifdef RADIO
    if (n % 2 == 0) {  // 5 Hz
      uint32_t v = n / 2;
      cnt.setValue(v);
      if (cnt.getSubscribedCount()) cnt.notify();
    }
#endif
    n++;
  }
  while (Serial1.available()) Serial1.write(Serial1.read());
}
