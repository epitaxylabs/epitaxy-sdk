// Display on an 8-bit parallel ("i80") bus, driven by the ESP32-S3's LCD controller at 5 MHz.
// D0-D7 GPIO4,5,6,7,15,16,17,18   WR GPIO12   DC GPIO9   CS GPIO10   RESET GPIO8
#include <Arduino.h>
#include <esp_lcd_panel_io.h>
#include "picture.h"

static const int RESET_PIN = 8;
static esp_lcd_panel_io_handle_t io;

static void window(int cmd, int from, int size) {
  int to = from + size - 1;
  const uint8_t d[] = {uint8_t(from >> 8), uint8_t(from), uint8_t(to >> 8), uint8_t(to)};
  ESP_ERROR_CHECK(esp_lcd_panel_io_tx_param(io, cmd, d, sizeof d));
}

static uint8_t *image;

static void draw() {
  for (int i = 0; i < WIDTH * HEIGHT; i++) {
    uint16_t c = pixel(i % WIDTH, i / WIDTH);
    image[2 * i] = c >> 8;
    image[2 * i + 1] = c;
  }
  digitalWrite(RESET_PIN, LOW);
  delayMicroseconds(20);
  digitalWrite(RESET_PIN, HIGH);
  delayMicroseconds(200);
  ESP_ERROR_CHECK(esp_lcd_panel_io_tx_param(io, 0x11, nullptr, 0));  // sleep out
  const uint8_t rgb565 = 0x55;
  ESP_ERROR_CHECK(esp_lcd_panel_io_tx_param(io, 0x3a, &rgb565, 1));
  ESP_ERROR_CHECK(esp_lcd_panel_io_tx_param(io, 0x29, nullptr, 0));  // display on
  window(0x2a, LEFT, WIDTH);
  window(0x2b, TOP, HEIGHT);
  ESP_ERROR_CHECK(esp_lcd_panel_io_tx_color(io, 0x2c, image, WIDTH * HEIGHT * 2));
}

void setup() {
  Serial.begin(115200);
  digitalWrite(RESET_PIN, HIGH);
  pinMode(RESET_PIN, OUTPUT);
  image = (uint8_t *)heap_caps_malloc(WIDTH * HEIGHT * 2, MALLOC_CAP_DMA);

  esp_lcd_i80_bus_handle_t bus;
  esp_lcd_i80_bus_config_t bc = {};
  bc.dc_gpio_num = GPIO_NUM_9;
  bc.wr_gpio_num = GPIO_NUM_12;
  bc.clk_src = LCD_CLK_SRC_DEFAULT;
  const int d[] = {4, 5, 6, 7, 15, 16, 17, 18};
  for (int i = 0; i < 8; i++) bc.data_gpio_nums[i] = gpio_num_t(d[i]);
  bc.bus_width = 8;
  bc.max_transfer_bytes = WIDTH * HEIGHT * 2;
  ESP_ERROR_CHECK(esp_lcd_new_i80_bus(&bc, &bus));

  esp_lcd_panel_io_i80_config_t ic = {};
  ic.cs_gpio_num = GPIO_NUM_10;
  ic.pclk_hz = 5000000;
  ic.trans_queue_depth = 4;
  ic.dc_levels.dc_data_level = 1;
  ic.lcd_cmd_bits = 8;
  ic.lcd_param_bits = 8;
  ESP_ERROR_CHECK(esp_lcd_new_panel_io_i80(bus, &ic, &io));
  Serial.println("lcd ready");
}

void loop() {
  draw();
  delay(500);
}
