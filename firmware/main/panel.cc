// Four-color command sequence derived from LazyYoun's MIT NOTE4C 2bp reference.
#include "panel.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
static spi_device_handle_t spi;
static void delay(int n) { vTaskDelay(pdMS_TO_TICKS(n)); }
static bool wait_ready() {
  int64_t end = esp_timer_get_time() + 120000000;
  while (!gpio_get_level(GPIO_NUM_8)) {
    if (esp_timer_get_time() > end)
      return false;
    delay(20);
  }
  return true;
}
static bool send(bool data, const uint8_t *p, int n) {
  gpio_set_level(GPIO_NUM_10, data);
  gpio_set_level(GPIO_NUM_11, 0);
  spi_transaction_t t = {};
  t.length = n * 8;
  t.tx_buffer = p;
  auto err = spi_device_polling_transmit(spi, &t);
  gpio_set_level(GPIO_NUM_11, 1);
  return err == ESP_OK;
}
static void cmd(uint8_t c) { send(false, &c, 1); }
static void val(uint8_t c) { send(true, &c, 1); }
bool panel_init() {
  gpio_config_t c = {};
  c.pin_bit_mask = (1ULL << 6) | (1ULL << 9) | (1ULL << 10) | (1ULL << 11);
  c.mode = GPIO_MODE_OUTPUT;
  if (gpio_config(&c) != ESP_OK)
    return false;
  gpio_set_level(GPIO_NUM_11, 1);
  c.pin_bit_mask = 1ULL << 8;
  c.mode = GPIO_MODE_INPUT;
  c.pull_up_en = GPIO_PULLUP_ENABLE;
  gpio_config(&c);
  spi_bus_config_t b = {};
  b.mosi_io_num = 13;
  b.miso_io_num = -1;
  b.sclk_io_num = 12;
  b.quadwp_io_num = -1;
  b.quadhd_io_num = -1;
  b.max_transfer_sz = 4000;
  spi_device_interface_config_t d = {};
  d.clock_speed_hz = 8000000;
  d.spics_io_num = -1;
  d.queue_size = 1;
  return spi_bus_initialize(SPI3_HOST, &b, SPI_DMA_CH_AUTO) == ESP_OK &&
         spi_bus_add_device(SPI3_HOST, &d, &spi) == ESP_OK;
}
bool panel_show(const uint8_t *pixels) {
  gpio_set_level(GPIO_NUM_6, 1);
  delay(10);
  gpio_set_level(GPIO_NUM_9, 1);
  delay(10);
  gpio_set_level(GPIO_NUM_9, 0);
  delay(20);
  gpio_set_level(GPIO_NUM_9, 1);
  delay(10);
  bool ok = wait_ready();
  if (ok) {
    cmd(0xE9);
    val(1);
    cmd(0x10);
    ok = wait_ready();
  }
  if (ok) {
    for (int y = 0; y < 300; y++) {
      if (!send(true, pixels + y * 100, 100)) {
        ok = false;
        break;
      }
      if (y % 16 == 15)
        vTaskDelay(1);
    }
  }
  if (ok) {
    cmd(4);
    ok = wait_ready();
  }
  if (ok) {
    delay(10);
    cmd(0x12);
    val(0);
    delay(10);
    ok = wait_ready();
  }
  if (ok) {
    cmd(2);
    val(0);
    ok = wait_ready();
    delay(20);
    cmd(7);
    val(0xA5);
  }
  gpio_set_level(GPIO_NUM_6, 0);
  return ok;
}
