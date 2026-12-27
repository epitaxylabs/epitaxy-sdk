// I2C master: finds a memory chip at 0x50 on GPIO8 (SDA) / GPIO9 (SCL), writes four bytes to address 0x10 and reads them back.
#include <Arduino.h>
#include <Wire.h>

static const int SDA_PIN = 8, SCL_PIN = 9, CHIP = 0x50, WHERE = 0x10;

void setup() {
  Serial.begin(115200);
  Wire.begin(SDA_PIN, SCL_PIN, 100000);
  Wire.setTimeOut(20);
  Serial.println("i2c ready");
}

void loop() {
  static uint8_t round_no;
  const uint8_t tx[] = {0xde, 0xad, 0xbe, round_no++};
  delay(200);
  Wire.beginTransmission(CHIP);
  Wire.write(WHERE);
  Wire.write(tx, sizeof tx);
  if (Wire.endTransmission() != 0) {
    Serial.println("i2c: no chip");
    return;
  }
  Wire.beginTransmission(CHIP);
  Wire.write(WHERE);
  Wire.endTransmission(false);
  uint8_t rx[sizeof tx] = {};
  size_t n = Wire.requestFrom(CHIP, sizeof rx);
  for (size_t i = 0; i < n; i++) rx[i] = Wire.read();
  bool ok = n == sizeof rx && !memcmp(tx, rx, n);
  Serial.printf("i2c wrote and read %02x %02x %02x %02x: %s\r\n", rx[0], rx[1], rx[2], rx[3], ok ? "ok" : "BAD");
}
