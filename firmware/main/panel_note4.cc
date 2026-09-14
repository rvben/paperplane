#include "panel.h"
#include "zectrix_epd.h"
#include "esp_attr.h"
#include "esp_timer.h"
#include <algorithm>
#include <cstring>

static zectrix_epd_handle_t panel;
EXT_RAM_BSS_ATTR static uint8_t mono[15000], previous[15000], patch[15000];
static bool base_valid = false;
static unsigned partial_count = 0;
static int elapsed_ms = 0;
static const char *mode = "none";
int panel_refresh_ms() { return elapsed_ms; }
const char *panel_refresh_mode() { return mode; }
bool panel_init() {
  base_valid = false;
  partial_count = 0;
  elapsed_ms = 0;
  mode = "none";
  zectrix_epd_config_t cfg;
  zectrix_epd_get_default_config(&cfg);
  return zectrix_epd_new(&cfg, &panel) == ESP_OK;
}
bool panel_show(const uint8_t *pixels) {
  memset(mono, 0xff, sizeof(mono));
  // Preserve semantic contrast: red ink becomes black, yellow paper white.
  for (int i = 0; i < 120000; ++i) {
    int c = (pixels[i / 4] >> (6 - 2 * (i % 4))) & 3;
    if (c == 0 || c == 3) mono[i / 8] &= ~(0x80 >> (i % 8));
  }
  int x0 = 50, x1 = -1, y0 = 300, y1 = -1;
  if (base_valid) {
    for (int y = 0; y < 300; ++y) for (int x = 0; x < 50; ++x) {
      if (mono[y * 50 + x] != previous[y * 50 + x]) {
        x0 = std::min(x0, x); x1 = std::max(x1, x);
        y0 = std::min(y0, y); y1 = std::max(y1, y);
      }
    }
    if (x1 < 0) { mode = "unchanged"; elapsed_ms = 0; return true; }
  }
  int64_t start = esp_timer_get_time();
  esp_err_t err = zectrix_epd_power_on(panel);
  if (err == ESP_OK && base_valid && partial_count < 12) {
    int stride = x1 - x0 + 1;
    for (int y = y0; y <= y1; ++y)
      memcpy(patch + (y - y0) * stride, mono + y * 50 + x0, stride);
    zectrix_epd_rect_t r = {x0 * 8, y0, stride * 8, y1 - y0 + 1};
    mode = "partial";
    err = zectrix_epd_refresh_partial_1bpp(panel, &r, patch, stride * r.height);
    ++partial_count;
  } else if (err == ESP_OK) {
    mode = "full";
    err = zectrix_epd_refresh_full_1bpp(panel, mono, sizeof(mono));
    partial_count = 0;
  }
  esp_err_t off = zectrix_epd_power_off(panel);
  base_valid = err == ESP_OK && off == ESP_OK;
  if (base_valid) memcpy(previous, mono, sizeof(mono));
  elapsed_ms = (esp_timer_get_time() - start) / 1000;
  return base_valid;
}
bool panel_show_gray(const uint8_t *pixels) {
  int64_t start = esp_timer_get_time();
  esp_err_t err = zectrix_epd_power_on(panel);
  memset(mono, 0xff, sizeof(mono));
  if (err == ESP_OK) err = zectrix_epd_refresh_full_1bpp(panel, mono, sizeof(mono));
  if (err == ESP_OK) err = zectrix_epd_refresh_full_4bpp(panel, pixels, 60000);
  esp_err_t off = zectrix_epd_power_off(panel);
  base_valid = false;
  partial_count = 0;
  mode = "grayscale";
  elapsed_ms = (esp_timer_get_time() - start) / 1000;
  return err == ESP_OK && off == ESP_OK;
}
