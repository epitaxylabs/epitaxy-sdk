// Wi-Fi: joins the test network, gets the time over NTP, calls an HTTP API every two seconds, and talks MQTT.
// All servers are on the gateway, which the test station runs.
#include <Arduino.h>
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
                  int(WiFi.RSSI()), int(WiFi.channel()));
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

void setup() {
  Serial.begin(115200);
  wifi_setup();
  Serial.println("wifi ready");
}

void loop() {
  static uint32_t n;
  wifi_loop(n++);
  delay(100);
}
