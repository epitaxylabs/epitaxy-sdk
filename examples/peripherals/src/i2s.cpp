// I2S audio at 16 kHz, 16-bit stereo: plays 1000 Hz (left, half volume) and 500 Hz (right, quarter volume), and measures what
// it records.  BCLK GPIO5, WS GPIO6, DOUT GPIO4 (to a speaker amplifier), DIN GPIO7 (from a microphone).
// The test joins DOUT and DIN.
#include <Arduino.h>
#include <driver/i2s_std.h>

static const int RATE = 16000, FRAMES = 160;  // 10 ms
static i2s_chan_handle_t tx, rx;

struct Meter {
  int last = 0, crossings = 0, peak = 0;
  void add(int v) {
    if (last < 0 && v >= 0) crossings++;
    last = v;
    peak = max(peak, abs(v));
  }
};

void setup() {
  Serial.begin(115200);
  i2s_chan_config_t cc = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
  ESP_ERROR_CHECK(i2s_new_channel(&cc, &tx, &rx));
  i2s_std_config_t sc = {
      .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(RATE),
      .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
      .gpio_cfg = {.mclk = I2S_GPIO_UNUSED, .bclk = GPIO_NUM_5, .ws = GPIO_NUM_6, .dout = GPIO_NUM_4, .din = GPIO_NUM_7},
  };
  ESP_ERROR_CHECK(i2s_channel_init_std_mode(tx, &sc));
  ESP_ERROR_CHECK(i2s_channel_init_std_mode(rx, &sc));
  ESP_ERROR_CHECK(i2s_channel_enable(tx));
  ESP_ERROR_CHECK(i2s_channel_enable(rx));
  Serial.println("i2s ready");
}

void loop() {
  static int16_t out[FRAMES][2], in[FRAMES][2];
  for (int i = 0; i < FRAMES; i++) {
    out[i][0] = lroundf(16384 * sinf(2 * PI * 1000 * i / RATE));
    out[i][1] = lroundf(8192 * sinf(2 * PI * 500 * i / RATE));
  }
  Meter left, right;
  for (int k = 0; k < 50; k++) {  // half a second
    size_t n;
    i2s_channel_write(tx, out, sizeof out, &n, portMAX_DELAY);
    i2s_channel_read(rx, in, sizeof in, &n, portMAX_DELAY);
    for (size_t i = 0; i < n / 4; i++) {
      left.add(in[i][0]);
      right.add(in[i][1]);
    }
  }
  Serial.printf("i2s recorded left %d Hz peak %d %%, right %d Hz peak %d %%\r\n", left.crossings * 2, left.peak * 100 / 32768,
                right.crossings * 2, right.peak * 100 / 32768);
}
