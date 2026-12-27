// UART: talks to a modem on GPIO17 (TX) / GPIO18 (RX) at 115200 8N1, and sends telemetry on GPIO7 at 921600 8E1.
#include <Arduino.h>

static const int MODEM_TX = 17, MODEM_RX = 18, TELEMETRY_TX = 7;
static const char *state = "no answer";

static String command(const char *cmd) {
  while (Serial1.available()) Serial1.read();
  Serial1.printf("%s\r\n", cmd);
  String line;
  uint32_t t0 = millis();
  while (millis() - t0 < 300) {
    if (!Serial1.available()) continue;
    char c = Serial1.read();
    if (c == '\n') return line;
    if (c != '\r') line += c;
  }
  return "";
}

void setup() {
  Serial.begin(115200);
  Serial1.begin(115200, SERIAL_8N1, MODEM_RX, MODEM_TX);
  Serial2.begin(921600, SERIAL_8E1, -1, TELEMETRY_TX);
  Serial.println("uart ready");
}

void loop() {
  static uint32_t n;
  Serial2.printf("$TEMP,%lu,21.5*\r\n", n++);
  if (command("AT") == "OK") {
    String signal = command("AT+CSQ");  // signal quality
    if (signal.length()) Serial.printf("modem answered: %s\r\n", signal.c_str());
  } else {
    Serial.println("modem: no answer");
  }
  delay(100);
}
