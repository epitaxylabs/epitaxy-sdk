// Input triggers: an interrupt on GPIO15 copies the input to GPIO6 at once, and the pulse counter (PCNT) counts falling
// edges in hardware.  Edges closer together than 300 ms belong to one burst.
#include <Arduino.h>
#include <driver/pulse_cnt.h>

static const int TRIGGER = 15, ECHO_PIN = 6;
static pcnt_unit_handle_t counter;

static void IRAM_ATTR on_edge() { digitalWrite(ECHO_PIN, digitalRead(TRIGGER)); }

void setup() {
  Serial.begin(115200);
  pinMode(ECHO_PIN, OUTPUT);
  digitalWrite(ECHO_PIN, HIGH);

  pcnt_unit_config_t uc = {};
  uc.high_limit = 32000;
  uc.low_limit = -1;
  ESP_ERROR_CHECK(pcnt_new_unit(&uc, &counter));
  pcnt_chan_config_t cc = {};
  cc.edge_gpio_num = TRIGGER;
  cc.level_gpio_num = -1;
  pcnt_channel_handle_t ch;
  ESP_ERROR_CHECK(pcnt_new_channel(counter, &cc, &ch));
  ESP_ERROR_CHECK(pcnt_channel_set_edge_action(ch, PCNT_CHANNEL_EDGE_ACTION_HOLD, PCNT_CHANNEL_EDGE_ACTION_INCREASE));
  ESP_ERROR_CHECK(pcnt_unit_enable(counter));
  ESP_ERROR_CHECK(pcnt_unit_clear_count(counter));
  ESP_ERROR_CHECK(pcnt_unit_start(counter));

  pinMode(TRIGGER, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(TRIGGER), on_edge, CHANGE);
  Serial.println("interrupt ready");
}

void loop() {
  static int seen, burst;
  static uint32_t changed, next_print;
  int n;
  pcnt_unit_get_count(counter, &n);
  if (n != seen) {
    seen = n;
    changed = millis();
  } else if (n && millis() - changed > 300) {
    burst = n;
    seen = 0;
    pcnt_unit_clear_count(counter);
  }
  if (millis() > next_print) {
    next_print = millis() + 250;
    Serial.printf("last burst: %d pulses\r\n", burst);
  }
}
