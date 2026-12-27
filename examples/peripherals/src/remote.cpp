// Remote control (RMT): sends an NEC infrared code on GPIO4 with a 38 kHz carrier, five times a second, and decodes codes that
// arrive on GPIO15 from an infrared receiver (idle high).
#include <Arduino.h>

static const int IR_LED = 4, IR_RECEIVER = 15;
static const uint8_t ADDRESS = 0x04, COMMAND = 0x08;

static rmt_data_t mark_space(int on_us, int off_us) {
  rmt_data_t d;
  d.level0 = 1;
  d.duration0 = on_us;
  d.level1 = 0;
  d.duration1 = off_us;
  return d;
}

static void send(uint8_t address, uint8_t command) {
  uint32_t v = address | uint32_t(uint8_t(~address)) << 8 | uint32_t(command) << 16 | uint32_t(uint8_t(~command)) << 24;
  rmt_data_t s[34];
  s[0] = mark_space(9000, 4500);
  for (int i = 0; i < 32; i++) s[i + 1] = mark_space(560, v >> i & 1 ? 1690 : 560);
  s[33] = mark_space(560, 100);
  rmtWrite(IR_LED, s, 34, RMT_WAIT_FOR_EVER);
}

static bool near(int us, int want) { return abs(us - want) < want / 4; }

static bool decode(const rmt_data_t *s, size_t n, uint8_t &address, uint8_t &command) {
  if (n < 33 || !near(s[0].duration0, 9000) || !near(s[0].duration1, 4500)) return false;
  uint32_t v = 0;
  for (int i = 0; i < 32; i++) {
    if (!near(s[i + 1].duration0, 560)) return false;
    if (near(s[i + 1].duration1, 1690)) v |= 1UL << i;
    else if (!near(s[i + 1].duration1, 560)) return false;
  }
  address = v;
  command = v >> 16;
  return uint8_t(v >> 8) == uint8_t(~address) && uint8_t(v >> 24) == uint8_t(~command);
}

void setup() {
  Serial.begin(115200);
  pinMode(IR_RECEIVER, INPUT_PULLUP);
  rmtInit(IR_LED, RMT_TX_MODE, RMT_MEM_NUM_BLOCKS_1, 1000000);
  rmtSetCarrier(IR_LED, true, false, 38000, 0.33);
  rmtInit(IR_RECEIVER, RMT_RX_MODE, RMT_MEM_NUM_BLOCKS_2, 1000000);
  rmtSetRxMinThreshold(IR_RECEIVER, 3);      // ignore spikes under 3 us: one of them would cut a pulse in two
  rmtSetRxMaxThreshold(IR_RECEIVER, 12000);  // a longer pause ends the code
  Serial.println("remote ready");
}

void loop() {
  static rmt_data_t rx[96];
  static size_t n;
  static bool listening;
  static String last = "nothing yet";
  if (!listening) {
    n = 96;
    listening = rmtReadAsync(IR_RECEIVER, rx, &n);
  } else if (rmtReceiveCompleted(IR_RECEIVER)) {
    listening = false;
    uint8_t a, c;
    if (decode(rx, n, a, c)) {
      char t[40];
      snprintf(t, sizeof t, "address 0x%02x command 0x%02x", a, c);
      last = t;
    }
  }
  static uint32_t next;
  if (millis() > next) {
    next = millis() + 200;
    send(ADDRESS, COMMAND);
    Serial.printf("remote received: %s\r\n", last.c_str());
  }
}
