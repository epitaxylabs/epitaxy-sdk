// Smart lamp: a dimmable LED with a button, a serial remote and over-temperature protection.
//
//   GPIO4   lamp, 1 kHz PWM        GPIO17/18  UART to the remote (TX/RX, 115200): it answers "READY" with "SET <percent>"
//   GPIO15  button to ground       GPIO8/9    I2C (SDA/SCL): TMP102-style temperature sensor at 0x48
//
// The button steps the lamp 25 -> 50 -> 75 -> 25 %.  Above 60 C the lamp is held at 5 % until it cools down.
#include <Arduino.h>
#include <Wire.h>

static const int LAMP = 4, BUTTON = 15, SDA_PIN = 8, SCL_PIN = 9, TX_PIN = 17, RX_PIN = 18;
static const int SENSOR = 0x48;
static const float HOT_C = 60;
static const int HOT_LEVEL = 5, DEBOUNCE_MS = 20;

static int level = 25;    // what the user asked for, percent
static bool hot = false;  // protection active
static bool paired = false;

static void apply() { ledcWrite(LAMP, (hot ? HOT_LEVEL : level) * 1024 / 100); }

static bool read_temperature(float &celsius) {
  Wire.beginTransmission(SENSOR);
  Wire.write(0);
  if (Wire.endTransmission() != 0 || Wire.requestFrom(SENSOR, 2) != 2) return false;
  int hi = Wire.read(), lo = Wire.read();
#ifdef DEMO_BUG
  celsius = ((hi << 4) | (lo >> 4)) * 0.0625f / 2;  // wrong scale: 80 C reads as 40 C, so the lamp never protects itself
#else
  celsius = ((hi << 4) | (lo >> 4)) * 0.0625f;  // 12 bits, 1/16 C each
#endif
  return true;
}

static void check_button() {
  static int stable = HIGH, last = HIGH;
  static uint32_t changed;
  int now = digitalRead(BUTTON);
  if (now != last) {
    last = now;
    changed = millis();
  }
  if (now == stable || millis() - changed < DEBOUNCE_MS) return;
  stable = now;
  if (stable == LOW) {
    level = level >= 75 ? 25 : level + 25;
    apply();
    Serial.printf("button: level %d\r\n", level);
  }
}

static void check_remote() {
  static String line;
  while (Serial1.available()) {
    char c = Serial1.read();
    if (c != '\n') {
      if (c != '\r' && line.length() < 32) line += c;
      continue;
    }
    int v;
    if (sscanf(line.c_str(), "SET %d", &v) == 1 && v >= 0 && v <= 100) {
      level = v;
      paired = true;
      apply();
      Serial1.printf("OK %d\r\n", level);
      Serial.printf("remote: level %d\r\n", level);
    }
    line = "";
  }
}

static void check_temperature() {
  float c;
  if (!read_temperature(c)) {
    Serial.println("temp: no sensor");
    return;
  }
  bool was = hot;
  hot = c > HOT_C;
  if (hot != was) apply();
  Serial.printf("temp: %.1f C%s\r\n", c, hot ? " TOO HOT" : "");
}

void setup() {
  Serial.begin(115200);  // the DevKit's COM port: the test plan's `console`
  Serial1.begin(115200, SERIAL_8N1, RX_PIN, TX_PIN);
  pinMode(BUTTON, INPUT_PULLUP);
  ledcAttach(LAMP, 1000, 10);
  apply();
  Wire.begin(SDA_PIN, SCL_PIN, 100000);
  Wire.setTimeOut(10);
  Serial.println("lamp ready");
}

void loop() {
  static uint32_t next_temp = 500, next_hello = 250;
  check_button();
  check_remote();
  if ((int32_t)(millis() - next_temp) >= 0) {
    next_temp = millis() + 500;
    check_temperature();
  }
  if (!paired && (int32_t)(millis() - next_hello) >= 0) {
    next_hello = millis() + 500;
    Serial1.print("READY\r\n");
  }
}
