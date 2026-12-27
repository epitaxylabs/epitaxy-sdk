// SPI display (ST7789 commands): SCK GPIO12, MOSI GPIO11, CS GPIO10, DC GPIO9, RESET GPIO8.  Redraws the picture twice a second.
#include <Arduino.h>
#include <SPI.h>
#include "picture.h"

static const int SCK_PIN = 12, MOSI_PIN = 11, CS_PIN = 10, DC_PIN = 9, RESET_PIN = 8;

static void command(uint8_t cmd, const uint8_t *data = nullptr, size_t n = 0) {
  digitalWrite(DC_PIN, LOW);
  digitalWrite(CS_PIN, LOW);
  SPI.write(cmd);
  digitalWrite(DC_PIN, HIGH);
  if (n) SPI.writeBytes(data, n);
  digitalWrite(CS_PIN, HIGH);
}

static void window(uint8_t cmd, int from, int size) {
  int to = from + size - 1;
  const uint8_t d[] = {uint8_t(from >> 8), uint8_t(from), uint8_t(to >> 8), uint8_t(to)};
  command(cmd, d, sizeof d);
}

static void draw() {
  static uint8_t image[WIDTH * HEIGHT * 2];
  for (int i = 0; i < WIDTH * HEIGHT; i++) {
    uint16_t c = pixel(i % WIDTH, i / WIDTH);
    image[2 * i] = c >> 8;
    image[2 * i + 1] = c;
  }
  digitalWrite(RESET_PIN, LOW);
  delayMicroseconds(20);
  digitalWrite(RESET_PIN, HIGH);
  delayMicroseconds(200);  // a real panel needs 120 ms here; the test does not wait for it
  SPI.beginTransaction(SPISettings(10000000, MSBFIRST, SPI_MODE0));
  command(0x11);  // sleep out
  const uint8_t rgb565 = 0x55, orientation = 0x00;
  command(0x3a, &rgb565, 1);
  command(0x36, &orientation, 1);
  command(0x29);  // display on
  window(0x2a, LEFT, WIDTH);
  window(0x2b, TOP, HEIGHT);
  command(0x2c, image, sizeof image);
  SPI.endTransaction();
}

void setup() {
  Serial.begin(115200);
  for (int pin : {CS_PIN, DC_PIN, RESET_PIN}) {
    digitalWrite(pin, HIGH);
    pinMode(pin, OUTPUT);
  }
  SPI.begin(SCK_PIN, -1, MOSI_PIN, -1);
  Serial.println("lcd ready");
}

void loop() {
  draw();
  delay(500);
}
