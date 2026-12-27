// TWAI (CAN) at 500 kbit/s: TX GPIO17, RX GPIO18.  Self-test mode: the controller receives its own frames and needs nobody to
// acknowledge them, so no transceiver and no second node are needed.  The test joins TX and RX.
#include <Arduino.h>
#include <driver/twai.h>

static bool start() {
  twai_general_config_t g = TWAI_GENERAL_CONFIG_DEFAULT(GPIO_NUM_17, GPIO_NUM_18, TWAI_MODE_NO_ACK);
  twai_timing_config_t t = TWAI_TIMING_CONFIG_500KBITS();
  twai_filter_config_t f = TWAI_FILTER_CONFIG_ACCEPT_ALL();
  return twai_driver_install(&g, &t, &f) == ESP_OK && twai_start() == ESP_OK;
}

static bool send(uint32_t id, bool extended, const uint8_t *data, uint8_t n) {
  twai_message_t m = {};
  m.identifier = id;
  m.extd = extended;
  m.self = 1;
  m.data_length_code = n;
  memcpy(m.data, data, n);
  return twai_transmit(&m, pdMS_TO_TICKS(20)) == ESP_OK;
}

void setup() {
  Serial.begin(115200);
  Serial.println(start() ? "twai ready" : "twai FAILED");
}

void loop() {
  static uint32_t good;
  twai_status_info_t st;
  twai_get_status_info(&st);
  if (st.state == TWAI_STATE_BUS_OFF || st.state == TWAI_STATE_STOPPED) {  // too many errors, e.g. RX not connected
    twai_driver_uninstall();
    start();
  }
  const uint8_t speed[] = {0x02, 0x01, 0x0d}, zeros[8] = {};
  send(0x123, false, speed, sizeof speed);
  send(0x18daf110, true, zeros, sizeof zeros);  // long runs of equal bits: needs bit stuffing
  twai_message_t m;
  while (twai_receive(&m, pdMS_TO_TICKS(5)) == ESP_OK) {
    bool ok = m.extd ? m.identifier == 0x18daf110 && m.data_length_code == 8 && !memcmp(m.data, zeros, 8)
                     : m.identifier == 0x123 && m.data_length_code == 3 && !memcmp(m.data, speed, 3);
    good = ok ? good + 1 : 0;
  }
  static uint32_t next;
  if (millis() > next) {
    next = millis() + 250;
    Serial.printf("twai received %lu good frames in a row\r\n", good);
  }
  delay(20);
}
