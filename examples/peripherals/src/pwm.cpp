// PWM three ways: a servo pulse (50 Hz, 1.5 ms) on GPIO4, a fan (25 kHz, 40 %) on GPIO5, and a motor half-bridge on
// GPIO6 / GPIO7: 20 kHz, never both on, with 1 us of dead time between them (MCPWM).
#include <Arduino.h>
#include <driver/mcpwm_prelude.h>

static const int SERVO = 4, FAN = 5, BRIDGE_HI = 6, BRIDGE_LO = 7;

static void half_bridge() {
  mcpwm_timer_handle_t timer;
  mcpwm_timer_config_t tc = {};
  tc.clk_src = MCPWM_TIMER_CLK_SRC_DEFAULT;
  tc.resolution_hz = 10000000;  // 0.1 us
  tc.count_mode = MCPWM_TIMER_COUNT_MODE_UP;
  tc.period_ticks = 500;  // 20 kHz
  ESP_ERROR_CHECK(mcpwm_new_timer(&tc, &timer));

  mcpwm_oper_handle_t oper;
  mcpwm_operator_config_t oc = {};
  ESP_ERROR_CHECK(mcpwm_new_operator(&oc, &oper));
  ESP_ERROR_CHECK(mcpwm_operator_connect_timer(oper, timer));

  mcpwm_cmpr_handle_t cmp;
  mcpwm_comparator_config_t cc = {};
  cc.flags.update_cmp_on_tez = true;
  ESP_ERROR_CHECK(mcpwm_new_comparator(oper, &cc, &cmp));
  ESP_ERROR_CHECK(mcpwm_comparator_set_compare_value(cmp, 200));  // 40 %

  mcpwm_gen_handle_t hi, lo;
  mcpwm_generator_config_t gc = {};
  gc.gen_gpio_num = BRIDGE_HI;
  ESP_ERROR_CHECK(mcpwm_new_generator(oper, &gc, &hi));
  gc.gen_gpio_num = BRIDGE_LO;
  ESP_ERROR_CHECK(mcpwm_new_generator(oper, &gc, &lo));
  ESP_ERROR_CHECK(mcpwm_generator_set_action_on_timer_event(
      hi, MCPWM_GEN_TIMER_EVENT_ACTION(MCPWM_TIMER_DIRECTION_UP, MCPWM_TIMER_EVENT_EMPTY, MCPWM_GEN_ACTION_HIGH)));
  ESP_ERROR_CHECK(mcpwm_generator_set_action_on_compare_event(
      hi, MCPWM_GEN_COMPARE_EVENT_ACTION(MCPWM_TIMER_DIRECTION_UP, cmp, MCPWM_GEN_ACTION_LOW)));

  mcpwm_dead_time_config_t dead = {};
  dead.posedge_delay_ticks = 10;  // 1 us before the high side turns on
  ESP_ERROR_CHECK(mcpwm_generator_set_dead_time(hi, hi, &dead));
  dead.posedge_delay_ticks = 0;
  dead.negedge_delay_ticks = 10;  // ... and before the low side turns on
  dead.flags.invert_output = true;
  ESP_ERROR_CHECK(mcpwm_generator_set_dead_time(hi, lo, &dead));

  ESP_ERROR_CHECK(mcpwm_timer_enable(timer));
  ESP_ERROR_CHECK(mcpwm_timer_start_stop(timer, MCPWM_TIMER_START_NO_STOP));
}

void setup() {
  Serial.begin(115200);
  ledcAttachChannel(SERVO, 50, 14, 0);
  ledcWrite(SERVO, 16384 * 1500 / 20000);
  ledcAttachChannel(FAN, 25000, 10, 2);  // another timer: its own frequency
  ledcWrite(FAN, 1024 * 40 / 100);
  half_bridge();
  Serial.println("pwm ready");
}

void loop() { delay(1000); }
