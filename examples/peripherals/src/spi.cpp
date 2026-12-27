// SPI master: SCK GPIO12, MOSI GPIO11, MISO GPIO16, CS GPIO10.  Sends a message in mode 0 at 1 MHz and one in mode 3 at 2 MHz,
// and compares what comes back.  The test joins MOSI and MISO, so a good receiver gets exactly what was sent.
#include <Arduino.h>
#include <SPI.h>

static const int SCK_PIN = 12, MOSI_PIN = 11, MISO_PIN = 16, CS_PIN = 10;

static bool exchange(const SPISettings &how, const uint8_t *tx, size_t n) {
  uint8_t rx[32] = {};
  SPI.beginTransaction(how);
  digitalWrite(CS_PIN, LOW);
  SPI.transferBytes(tx, rx, n);
  digitalWrite(CS_PIN, HIGH);
  SPI.endTransaction();
  Serial.print(" rx");
  for (size_t i = 0; i < n; i++) Serial.printf(" %02x", rx[i]);
  return memcmp(tx, rx, n) == 0;
}

void setup() {
  Serial.begin(115200);
  pinMode(CS_PIN, OUTPUT);
  digitalWrite(CS_PIN, HIGH);
  pinMode(MISO_PIN, INPUT_PULLUP);
  SPI.begin(SCK_PIN, MISO_PIN, MOSI_PIN, -1);
  Serial.println("spi ready");
}

void loop() {
  static const uint8_t a[] = {0x9f, 0x00, 0xa5, 0x5a}, b[] = {'E', 'p', 'i', 't', 'a', 'x', 'y'};
  bool ok0 = exchange(SPISettings(1000000, MSBFIRST, SPI_MODE0), a, sizeof a);
  bool ok3 = exchange(SPISettings(2000000, MSBFIRST, SPI_MODE3), b, sizeof b);
  Serial.printf("\r\nspi mode 0 %s, mode 3 %s\r\n", ok0 ? "ok" : "BAD", ok3 ? "ok" : "BAD");
  delay(50);
}
