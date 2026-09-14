#include "site_config.h"
#include "network.h"
#include "esp_crt_bundle.h"
#include "esp_event.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_sntp.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
#include <atomic>
#include <cstring>
#include <ctime>
#include <mutex>
static std::atomic<bool> configured{false}, connected{false}, requested{true};
static std::atomic<int> phase{0};
static std::mutex lock;
static std::mutex operations;
static bool started = false, audio_paused = false;
static Forecast forecast = {};
static bool valid = false;
static unsigned generation = 0;
static const char *url = PAPERPLANE_FORECAST_URL;
static void connection_event(void *, esp_event_base_t base, int32_t id,
                             void *) {
  if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
    connected = true;
    requested = true;
    phase = 2;
  }
  if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
    connected = false;
    phase = configured ? 1 : 0;
  }
}
static bool fetch() {
  if (!url[0]) return false;
  char *body =
      (char *)heap_caps_malloc(16385, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!body)
    return false;
  esp_http_client_config_t c = {};
  c.url = url;
  c.crt_bundle_attach = esp_crt_bundle_attach;
  c.timeout_ms = 12000;
  c.user_agent = "paperplane-device/1.0";
  c.buffer_size = 2048;
  auto client = esp_http_client_init(&c);
  bool ok = false;
  if (client && esp_http_client_open(client, 0) == ESP_OK) {
    esp_http_client_fetch_headers(client);
    int total = 0, n = 0;
    while (total < 16384 &&
           (n = esp_http_client_read(client, body + total, 16384 - total)) > 0)
      total += n;
    body[total] = 0;
    Forecast candidate = {};
    ok = n >= 0 && total < 16384 &&
         esp_http_client_is_complete_data_received(client) &&
         esp_http_client_get_status_code(client) == 200 &&
         forecast_parse(body, total, candidate);
    if (ok) {
      {
        std::lock_guard<std::mutex> guard(lock);
        forecast = candidate;
        valid = true;
        generation++;
      }
      nvs_handle_t store;
      if (nvs_open("paperplane", NVS_READWRITE, &store) == ESP_OK) {
        nvs_set_blob(store, "forecast_v1", &candidate, sizeof(candidate));
        nvs_commit(store);
        nvs_close(store);
      }
    }
  }
  if (client) {
    esp_http_client_close(client);
    esp_http_client_cleanup(client);
  }
  free(body);
  return ok;
}
static void worker(void *) {
  int64_t next_connect = 0, next_fetch = 0;
  bool time_started = false;
  while (true) {
    {
      std::lock_guard<std::mutex> operation(operations);
      int64_t now = esp_timer_get_time();
      if (!audio_paused && configured && !connected && now >= next_connect) {
        esp_wifi_connect();
        next_connect = now + 30000000;
      }
      if (!audio_paused && connected && url[0]) {
        if (!time_started) {
          esp_sntp_setoperatingmode(SNTP_OPMODE_POLL);
          esp_sntp_setservername(0, "pool.ntp.org");
          esp_sntp_init();
          time_started = true;
        }
        if (time(nullptr) > 1700000000 &&
            (requested.exchange(false) || now >= next_fetch)) {
          phase = 3;
          bool ok = fetch();
          phase = ok ? 2 : 4;
          next_fetch = esp_timer_get_time() + (ok ? 900000000LL : 60000000LL);
        }
      }
    }
    vTaskDelay(pdMS_TO_TICKS(1000));
  }
}
void network_start() {
  nvs_handle_t store;
  if (nvs_open("paperplane", NVS_READONLY, &store) == ESP_OK) {
    Forecast cached = {};
    size_t n = sizeof(cached);
    if (nvs_get_blob(store, "forecast_v1", &cached, &n) == ESP_OK &&
        n == sizeof(cached) && cached.observed > 1700000000 &&
        cached.temperature >= -90 && cached.temperature <= 65) {
      forecast = cached;
      valid = true;
      generation++;
    }
    nvs_close(store);
  }
  esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED,
                             connection_event, nullptr);
  esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, connection_event,
                             nullptr);
  esp_wifi_set_storage(WIFI_STORAGE_FLASH);
  esp_wifi_set_mode(WIFI_MODE_STA);
  wifi_config_t c = {};
  if (esp_wifi_get_config(WIFI_IF_STA, &c) == ESP_OK)
    configured = c.sta.ssid[0] != 0;
  started = esp_wifi_start() == ESP_OK;
  esp_wifi_set_ps(WIFI_PS_MIN_MODEM);
  phase = configured ? 1 : 0;
  xTaskCreate(worker, "paperplane_weather", 12288, nullptr, 3, nullptr);
}
bool network_configure(const char *ssid, const char *password) {
  std::lock_guard<std::mutex> operation(operations);
  size_t s = strlen(ssid), p = strlen(password);
  if (s == 0 || s > 32 || p > 63 || (p > 0 && p < 8))
    return false;
  wifi_config_t c = {};
  memcpy(c.sta.ssid, ssid, s);
  memcpy(c.sta.password, password, p);
  c.sta.pmf_cfg.capable = true;
  esp_wifi_disconnect();
  if (esp_wifi_set_config(WIFI_IF_STA, &c) != ESP_OK)
    return false;
  configured = true;
  requested = true;
  phase = 1;
  esp_wifi_connect();
  return true;
}
void network_forget() {
  std::lock_guard<std::mutex> operation(operations);
  configured = false;
  connected = false;
  esp_wifi_disconnect();
  wifi_config_t c = {};
  esp_wifi_set_config(WIFI_IF_STA, &c);
  phase = 0;
}
void network_refresh() { requested = true; }
bool network_audio_pause(bool paused) {
  // Serialize against HTTPS fetches and reconnect attempts. Stop the Wi-Fi
  // radio during microphone capture; credentials and cached weather remain.
  std::lock_guard<std::mutex> operation(operations);
  if (!started || paused == audio_paused)
    return true;
  if (paused) {
    if (esp_wifi_stop() != ESP_OK)
      return false;
    audio_paused = true;
    connected = false;
  } else {
    if (esp_wifi_start() != ESP_OK)
      return false;
    audio_paused = false;
    requested = true;
    if (configured)
      esp_wifi_connect();
  }
  return true;
}
NetworkState network_snapshot(Forecast *out) {
  std::lock_guard<std::mutex> guard(lock);
  if (out && valid)
    *out = forecast;
  if (!url[0]) return {configured, connected, valid, generation, "Set a weather location and rebuild firmware"};
  static const char *messages[] = {
      "Set up Wi-Fi for unplugged weather", "Connecting to Wi-Fi",
      "Wi-Fi connected", "Updating forecast",
      "Forecast update failed; keeping saved forecast"};
  int p = phase;
  return {configured, connected, valid, generation,
          messages[p >= 0 && p < 5 ? p : 0]};
}
