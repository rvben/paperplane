#include "site_config.h"
#ifdef PAPERPLANE_SIM
#include "sim_platform.h"
#else
#include "audio_codec.h"
#include "cJSON.h"
#include "canvas.h"
#include "driver/usb_serial_jtag.h"
#include "esp_attr.h"
#include "esp_chip_info.h"
#include "esp_event.h"
#include "esp_heap_caps.h"
#include "esp_netif.h"
#include "esp_sleep.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "host/ble_hs.h"
#include "mbedtls/base64.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "panel.h"
#include "rtc_pcf8563.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"
#include "zectrix_board.h"
#include "zectrix_nfc.h"
#endif
#include "memo_store.h"
#include "network.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>
#include <sys/time.h>
#include <vector>
extern const uint8_t today_asset[] asm("_binary_today_bin_start");
extern const uint8_t outlook_asset[] asm("_binary_outlook_bin_start");
extern const uint8_t art_asset[] asm("_binary_art_bin_start");
static ZectrixBoard board;
static int output_volume = 80;
static std::atomic<uint32_t> ble_power{0};
static std::atomic<uint8_t> ble_volume{80};
static QueueHandle_t commands;
static std::atomic<int> current_page{0};
static std::atomic<bool> ble_ready{false};
#ifdef PAPERPLANE_NOTE4
static constexpr const char *device_model = "NOTE4";
static constexpr const char *ble_name = "Paperplane NOTE4";
static constexpr int64_t refresh_idle_us = 250000;
static constexpr int64_t timer_refresh_us = 1000000;
EXT_RAM_BSS_ATTR static uint8_t gray_frame[60000];
static bool gray_valid = false;
static int gray_received = 0;
#else
static constexpr const char *device_model = "NOTE4C";
static constexpr const char *ble_name = "Paperplane";
static constexpr int64_t refresh_idle_us = 15000000;
static constexpr int64_t timer_refresh_us = 60000000;
#endif
static bool quiet_mode = true;
static bool busy = false, dirty = true, focus_active = false,
            focus_done = false, recorded = false, rtc_ok = false,
            nfc_written = false;
static int64_t focus_end = 0, last_refresh = 0;
static int focus_minutes = 25, memo_samples = 0, wifi_count = -1,
           strongest = -127;
static int16_t *memo = nullptr;
EXT_RAM_BSS_ATTR static uint8_t frames[3][30000];
static std::vector<uint8_t> original_ndef;
static char wifi_name[34] = "Not scanned", notice[96] = "Ready",
            nfc_url[220] = PAPERPLANE_NFC_URL;
static bool original_ndef_valid = false;
static bool weather_override[2]={false,false};
static unsigned weather_generation=0;
static bool weather_stale=false;
static void load_memo(){
  if(!memo)memo=(int16_t*)heap_caps_malloc(256000,MALLOC_CAP_SPIRAM);
  memo_samples=memo?memo_store_load(memo_storage(),memo,128000):0;
  recorded=memo_samples>0;
}

static void emit(cJSON *j) {
  char *s = cJSON_PrintUnformatted(j);
  if (s) {
    std::string line = "\n";
    line += s;
    line += '\n';
    usb_serial_jtag_write_bytes(line.data(), line.size(), pdMS_TO_TICKS(2000));
    free(s);
  }
  cJSON_Delete(j);
}
static void event(const char *name, const char *detail = "") {
  auto j = cJSON_CreateObject();
  cJSON_AddStringToObject(j, "event", name);
  cJSON_AddStringToObject(j, "detail", detail);
  emit(j);
}
static void status() {
  auto p = board.ReadPowerSnapshot();
  ble_power = uint32_t(p.battery_mv) | (uint32_t(p.battery_valid) << 16) |
              (uint32_t(p.charge.charging) << 17);
  auto j = cJSON_CreateObject();
  cJSON_AddStringToObject(j, "event", "status");
  cJSON_AddStringToObject(j, "firmware", "paperplane-1.0");
  cJSON_AddStringToObject(j, "model", device_model);
#ifdef PAPERPLANE_NOTE4
  cJSON_AddNumberToObject(j, "refresh_ms", panel_refresh_ms());
  cJSON_AddStringToObject(j, "refresh_mode", panel_refresh_mode());
#endif
  cJSON_AddNumberToObject(j, "page", current_page);
  cJSON_AddBoolToObject(j, "busy", busy);
  cJSON_AddBoolToObject(j, "quiet_mode", quiet_mode);
  cJSON_AddNumberToObject(j, "output_volume", output_volume);
  cJSON_AddNumberToObject(j, "battery_mv", p.battery_mv);
  cJSON_AddNumberToObject(j, "battery_percent_estimate", p.battery_percent);
  cJSON_AddBoolToObject(j, "battery_valid", p.battery_valid);
  cJSON_AddBoolToObject(j, "charging", p.charge.charging);
  cJSON_AddBoolToObject(j, "rtc", board.rtc() != nullptr);
  cJSON_AddBoolToObject(j, "nfc", board.nfc() != nullptr);
  cJSON_AddBoolToObject(j, "ble", ble_ready);
  cJSON_AddNumberToObject(j, "wifi_count", wifi_count);
  cJSON_AddNumberToObject(j, "free_heap", esp_get_free_heap_size());
  cJSON_AddNumberToObject(j, "internal_free",
                          heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
  cJSON_AddNumberToObject(j, "dma_largest",
                          heap_caps_get_largest_free_block(MALLOC_CAP_DMA));
  cJSON_AddNumberToObject(j, "psram_size",
                          heap_caps_get_total_size(MALLOC_CAP_SPIRAM));
  cJSON_AddBoolToObject(j, "memo_persistent", true);
  Forecast forecast={};auto net=network_snapshot(&forecast);
  cJSON_AddBoolToObject(j,"wifi_configured",net.configured);
  cJSON_AddBoolToObject(j,"wifi_connected",net.connected);
  cJSON_AddStringToObject(j,"network_status",net.message);
  cJSON_AddBoolToObject(j,"forecast_on_device",net.forecast_valid);
  cJSON_AddNumberToObject(j,"forecast_epoch",net.forecast_valid?double(forecast.observed):0);
  cJSON_AddNumberToObject(j, "memo_samples", memo_samples);
  cJSON_AddNumberToObject(
      j, "focus_remaining",
      focus_active
          ? std::max<int64_t>(0, (focus_end - esp_timer_get_time()) / 1000000)
          : 0);
  cJSON_AddStringToObject(j, "notice", notice);
  tm t = {};
  if (board.rtc() && board.rtc()->GetTime(t)) {
    char s[40];
    strftime(s, sizeof(s), "%Y-%m-%d %H:%M:%S", &t);
    cJSON_AddStringToObject(j, "rtc_time", s);
  }
  emit(j);
}
static void set_notice(const char *s) {
  snprintf(notice, sizeof(notice), "%s", s);
  event("notice", s);
}
static void enqueue(const char *s) {
  char *cp = strdup(s);
  if (cp && xQueueSend(commands, &cp, 0) != pdTRUE)
    free(cp);
}
static AudioCodec *audio() {
  auto a = board.PrepareAudio();
  if (!a || !a->valid()) {
    set_notice("Audio codec unavailable");
    return nullptr;
  }
  // The codec's percentage is a -50..0 dB curve, not linear amplitude.
  a->SetOutputVolume(output_volume);
  return a;
}
static void finish_audio(AudioCodec *a) {
  // I2S writes queue DMA data. Keep the amplifier on until the last buffers
  // have played (6 * 240 frames at 16 kHz = 90 ms).
  vTaskDelay(pdMS_TO_TICKS(120));
  a->EnableOutput(false);
}
static void chime(bool end = false) {
  if (quiet_mode)
    return;
  auto a = audio();
  if (!a)
    return;
  a->EnableOutput(true);
  std::vector<int16_t> wave(3200);
  for (int note = 0; note < (end ? 3 : 1); note++) {
    float hz = end ? (note == 0   ? 523.25f
                      : note == 1 ? 659.25f
                                  : 783.99f)
                   : 660;
    for (int i = 0; i < 3200; i++) {
      float env = std::min(1.f, i / 160.f) * (1.f - i / 3200.f);
      wave[i] = int16_t(6500 * env * sinf(2 * 3.14159265f * hz * i / 16000));
    }
    a->OutputData(wave);
  }
  finish_audio(a);
  event("chime_done");
}
static void draw() {
  char s[100];
  int p = current_page;
  if(p==0||p==1){Forecast f={};auto net=network_snapshot(&f);if(net.forecast_valid&&!weather_override[p]){forecast_draw(f,p,time(nullptr)-f.observed>1800);return;}}
  if (p == 0 || p == 1 || p == 7) {
    memcpy(fb, frames[p == 7 ? 2 : p], 30000);
    return;
  }
  if (p == 2) {
    chrome(focus_done ? "Well done." : "Make room to focus.",
           "OK start/cancel  |  Hold OK: 5 / 25 min", p);
    rect(16, 78, 368, 125, YELLOW);
    int sec =
        focus_active
            ? std::max<int64_t>(0, (focus_end - esp_timer_get_time()) / 1000000)
            : focus_done ? 0 : focus_minutes * 60;
    snprintf(s, sizeof(s), "%02d:%02d", sec / 60, sec % 60);
    text(78, 74, s, 86);
    text(20, 218,
         focus_done     ? "Time for a little fresh air."
         : focus_active ? "One thing at a time. You've got this."
                        : "Your next small masterpiece starts here.",
         22);
    text(20, 248,
         quiet_mode ? "Quiet mode: no sound."
                    : "Sound at the finish.",
         14);
  }
  if (p == 3) {
    chrome("A thought, kept.", "OK record 8s  |  Hold OK: play last memo", p);
    text(18, 79,
         recorded ? "Your voice. Right here." : "Catch it before it goes.", 38);
    for (int i = 0; i < 88; i++) {
      int h = 2;
      if (recorded && memo_samples) {
        int at = i * memo_samples / 88;
        int peak = 0;
        for (int k = 0; k < 300 && at + k < memo_samples; k++)
          peak = std::max(peak, abs((int)memo[at + k]));
        h = std::max(2, peak * 45 / 32768);
      } else
        h = 3 + int(25 * fabs(sinf(i * .3f)) * fabs(sinf(i * .11f)));
      rect(20 + i * 4, 173 - h, 2, h * 2, recorded ? RED : BLACK);
    }
    text(18, 231,
         recorded ? "8 seconds / 16 kHz / saved on device"
                  : "LED + chime mark the recording window",
         22);
    text(18, 252, "Your saved memo survives power off.", 14);
  }
  if (p == 4) {
    chrome("Invisible connections.",
           "OK: scan Wi-Fi  |  BLE remote: Paperplane", p);
    text(18, 79, "WI-FI", 22);
    snprintf(s, sizeof(s), wifi_count < 0 ? "--" : "%d", wifi_count);
    text(18, 104, s, 86);
    text(135, 133, "nearby networks", 22);
    text(18, 207, wifi_name, 22);
    snprintf(s, sizeof(s), "Strongest: %d dBm  |  BLE %s", strongest,
             ble_ready ? "advertising" : "unavailable");
    text(18, 244, wifi_count < 0 ? "Press OK to measure your surroundings" : s,
         14);
  }
  if (p == 5) {
    chrome("From paper to phone.",
           "OK: write NFC link  |  Hold OK: restore tag", p);
    circle(90, 153, 58, YELLOW);
    circle(90, 153, 38, BLACK);
    circle(90, 153, 32, YELLOW);
    circle(90, 153, 20, BLACK);
    circle(90, 153, 14, YELLOW);
    text(166, 82, nfc_written ? "Tap your phone." : "A tiny handoff.", 38);
#ifdef PAPERPLANE_SIM
    text(166, 141, "Demo map", 22);
#else
    text(166, 141, PAPERPLANE_LOCATION, 22);
#endif
    text(166, 172, "Open the village map", 22);
    text(18, 227,
         board.nfc() ? "NFC tag found / write on demand"
                     : "NFC tag unavailable",
         22);
    text(18, 250, "Original tag saved in flash before writing.", 14);
  }
  if (p == 6) {
    chrome("Small. Remarkable.", "OK: refresh diagnostics  |  Hold DOWN: sleep",
           p);
    auto v = board.ReadPowerSnapshot();
    snprintf(s, sizeof(s), "%u mV", v.battery_mv);
    text(18, 79, v.battery_valid ? s : "Battery unavailable", 38);
    snprintf(s, sizeof(s), "%u%% estimate / %s", v.battery_percent,
             v.charge.charging ? "charging"
             : v.charge.full   ? "full"
                               : "on battery / USB");
    text(19, 125, s, 22);
    line(18, 161, 382, 161, BLACK);
    text(18, 175, "ESP32-S3 / 240 MHz / 16 MB flash", 22);
    snprintf(s, sizeof(s), "PSRAM %u KB / free heap %u KB",
             (unsigned)heap_caps_get_total_size(MALLOC_CAP_SPIRAM) / 1024,
             (unsigned)esp_get_free_heap_size() / 1024);
    text(18, 207, s, 22);
    tm t = {};
    if (board.rtc() && board.rtc()->GetTime(t)) {
      strftime(s, sizeof(s), "RTC %d %b %Y  %H:%M:%S", &t);
      text(18, 244, s, 14);
    } else
      text(18, 244, "RTC unavailable", 14);
  }
}
static void refresh() {
  busy = true;
  status();
  draw();
  board.SetPowerLed(true);
  bool ok;
#ifdef PAPERPLANE_NOTE4
  ok = current_page == 7 && gray_valid ? panel_show_gray(gray_frame) : panel_show(fb);
#else
  ok = panel_show(fb);
#endif
  board.SetPowerLed(false);
  busy = false;
  dirty = false;
  last_refresh = esp_timer_get_time();
  event(ok ? "displayed" : "display_error");
  status();
}
static void scan() {
  set_notice("Scanning nearby Wi-Fi networks");
  wifi_scan_config_t c = {};
  c.show_hidden = true;
  esp_err_t e = esp_wifi_scan_start(&c, true);
  if (e != ESP_OK) {
    set_notice(esp_err_to_name(e));
    return;
  }
  uint16_t count = 0;
  esp_wifi_scan_get_ap_num(&count);
  wifi_count = count;
  wifi_ap_record_t ap[12];
  uint16_t n = 12;
  esp_wifi_scan_get_ap_records(&n, ap);
  if (n) {
    strongest = ap[0].rssi;
    snprintf(wifi_name, sizeof(wifi_name), "%.32s", (char *)ap[0].ssid);
  } else {
    strongest = -127;
    strcpy(wifi_name, "No networks detected");
  }
  set_notice("Wi-Fi scan complete");
  dirty = true;
}
static void record() {
  if (quiet_mode) {
    set_notice("Quiet mode is on. Enable recording in the studio.");
    return;
  }
  auto a = audio();
  if (!a)
    return;
  auto captured=(int16_t*)heap_caps_malloc(256000,MALLOC_CAP_SPIRAM);
  if(!captured){set_notice("Not enough memory; previous memo kept");return;}
  if(!network_audio_pause(true)){
    free(captured);set_notice("Could not pause Wi-Fi; previous memo kept");return;
  }
  event("recording_wifi_paused");
  current_page = 3;
  busy = true;
  // On this four-color panel a refresh takes about 25 seconds. Signal the
  // recording window with sound and LED; render the result only afterward.
  // Do not capture the cue into the live RX queue. PrepareAudio initially
  // enables both directions, and the queue may retain earlier input samples.
  a->EnableInput(false);
  chime();
  a->EnableInput(true);
  std::vector<int16_t> chunk(320);
  int captured_samples = 0;
  bool ok = true;
  // Drain more than the 90 ms DMA ring and allow the ADC to settle before
  // signalling the start of the eight-second recording window.
  for (int i = 0; i < 10; i++) {
    if (!a->InputData(chunk)) { ok = false; break; }
  }
  if (ok) { event("recording"); board.SetPowerLed(true); }
  for (int i = 0; ok && i < 400; i++) {
    if (!a->InputData(chunk)) {
      ok = false;
      break;
    }
    memcpy(captured + captured_samples, chunk.data(), 640);
    captured_samples += 320;
  }
  a->EnableInput(false);
  board.SetPowerLed(false);
  bool saved=ok&&captured_samples==128000&&memo_store_save(memo_storage(),captured,captured_samples);
  if(saved){free(memo);memo=captured;memo_samples=captured_samples;recorded=true;}
  else free(captured);
  chime(true);
  if(!network_audio_pause(false)) event("error","Wi-Fi restart failed after recording");
  busy = false;
  set_notice(saved ? "Memo saved. Hold OK to listen."
                   : "Recording not saved; previous memo kept");
  dirty = true;
}
static void playback() {
  if (quiet_mode) {
    set_notice("Quiet mode is on. Enable sound in the studio.");
    return;
  }
  if (!recorded) {
    set_notice("Record a memo first");
    return;
  }
  auto a = audio();
  if (!a)
    return;
  event("playback");
  a->EnableOutput(true);
  std::vector<int16_t> chunk(320);
  for (int i = 0; i < memo_samples; i += 320) {
    int n = std::min(320, memo_samples - i);
    chunk.assign(memo + i, memo + i + n);
    a->OutputData(chunk);
  }
  finish_audio(a);
  event("playback_done");
}
static void nfc_write() {
  if (!board.nfc()) {
    set_notice("NFC unavailable");
    return;
  }
  if (!original_ndef_valid) {
    original_ndef.resize(ZectrixNfc::kUserDataCapacity);
    if (board.nfc()->ReadUserData(0, original_ndef.data(),
                                  original_ndef.size()) != ESP_OK) {
      set_notice("Could not back up NFC tag; left unchanged");
      return;
    }
    nvs_handle_t store;
    if (nvs_open("paperplane", NVS_READWRITE, &store) != ESP_OK) {
      set_notice("Cannot save NFC backup; tag left unchanged");
      return;
    }
    esp_err_t saved = nvs_set_blob(store, "nfc_original", original_ndef.data(),
                                   original_ndef.size());
    if (saved == ESP_OK)
      saved = nvs_commit(store);
    nvs_close(store);
    if (saved != ESP_OK) {
      set_notice("Cannot save NFC backup; tag left unchanged");
      return;
    }
    original_ndef_valid = true;
  }
  auto e = board.nfc()->WriteUriNdef(nfc_url);
  nfc_written = e == ESP_OK;
  if (nfc_written) {
    std::vector<uint8_t> actual;
    e = board.nfc()->ReadNdef(&actual);
    const bool www = strncmp(nfc_url, "https://www.", 12) == 0;
    const char *suffix = nfc_url + (www ? 12 : 8);
    std::vector<uint8_t> expected = {
        0xD1, 0x01, static_cast<uint8_t>(strlen(suffix) + 1), 0x55, static_cast<uint8_t>(www ? 0x02 : 0x04)};
    expected.insert(expected.end(), suffix, suffix + strlen(suffix));
    if (e != ESP_OK || actual != expected) {
      set_notice("NFC readback mismatch; restore original tag");
      dirty = true;
      return;
    }
  }
  set_notice(nfc_written ? "Map link written. Tap a phone near the back."
                         : "NFC write failed");
  dirty = true;
}
static void nfc_restore() {
  if (board.nfc() && original_ndef_valid) {
    auto e = board.nfc()->WriteUserData(0, original_ndef.data(),
                                        original_ndef.size());
    if (e == ESP_OK) {
      std::vector<uint8_t> check(original_ndef.size());
      e = board.nfc()->ReadUserData(0, check.data(), check.size());
      if (e == ESP_OK && check != original_ndef)
        e = ESP_FAIL;
    }
    if (e == ESP_OK)
      nfc_written = false;
    set_notice(e == ESP_OK ? "Original NFC content restored"
                           : "NFC restore failed");
    dirty = true;
  }
}
static void focus() {
  if (focus_active) {
    focus_active = false;
    focus_done = false;
    set_notice("Focus cancelled");
  } else {
    focus_active = true;
    focus_done = false;
    focus_end = esp_timer_get_time() + int64_t(focus_minutes) * 60000000;
    chime();
    set_notice("Focus session started");
  }
  current_page = 2;
  dirty = true;
}
static void shutdown() {
  if (nfc_written)
    nfc_restore();
  chrome("See you soon.", "Hold the power button to wake", 6);
  text(18, 92, "The ink stays.", 38);
  text(18, 153, "The electronics take a rest.", 22);
  text(18, 219, "Saved memo and settings will be here.", 22);
  panel_show(fb);
  board.SetAudioPower(false);
  board.SetPowerLed(false);
  if (board.nfc())
    board.nfc()->PowerOff();
  esp_wifi_stop();
  if (ble_ready)
    ble_gap_adv_stop();
  while (gpio_get_level(GPIO_NUM_18) == 0) {
    vTaskDelay(pdMS_TO_TICKS(50));
  }
  board.CutBatteryPower();
  esp_sleep_enable_ext1_wakeup(1ULL << 18, ESP_EXT1_WAKEUP_ANY_LOW);
  vTaskDelay(pdMS_TO_TICKS(500));
  esp_deep_sleep_start();
}
static void handle(cJSON *j) {
  auto cmd = cJSON_GetObjectItem(j, "cmd");
  if (!cJSON_IsString(cmd))
    return;
  auto num = [&](const char *k, int def) {
    auto v = cJSON_GetObjectItem(j, k);
    return cJSON_IsNumber(v) ? v->valueint : def;
  };
  std::string s = cmd->valuestring;
  if (s == "status")
    status();
  else if (s == "page") {
    current_page = std::clamp(num("page", 0), 0, 7);
    dirty = true;
  } else if (s == "frame") {
    int p = num("page", 0);
    auto data = cJSON_GetObjectItem(j, "data");
    if ((p == 0 || p == 1 || p == 7) && cJSON_IsString(data)) {
      size_t len = 0;
      uint8_t *tmp = (uint8_t *)malloc(30000);
      if (tmp &&
          mbedtls_base64_decode(tmp, 30000, &len, (uint8_t *)data->valuestring,
                                strlen(data->valuestring)) == 0 &&
          len == 30000) {
        memcpy(frames[p == 7 ? 2 : p], tmp, 30000);
        if(p<2)weather_override[p]=true;
#ifdef PAPERPLANE_NOTE4
        if (p == 7) gray_valid = false;
#endif
        if (current_page == p)
          dirty = true;
        event("frame_stored");
      } else
        event("error", "Invalid frame");
      free(tmp);
    }
  }
#ifdef PAPERPLANE_NOTE4
  else if (s == "gray") {
    int offset = num("offset", -1);
    auto data = cJSON_GetObjectItem(j, "data");
    if (offset == 0) { gray_received = 0; gray_valid = false; }
    size_t len = 0;
    if ((offset == 0 || offset == 30000) && offset == gray_received &&
        cJSON_IsString(data) &&
        mbedtls_base64_decode(gray_frame + offset, 30000, &len,
          (uint8_t *)data->valuestring, strlen(data->valuestring)) == 0 && len == 30000) {
      gray_received += 30000;
      gray_valid = gray_received == 60000;
      if (gray_valid) { current_page = 7; dirty = true; }
      event("gray_stored");
    } else { gray_received = 0; gray_valid = false; event("error", "Invalid grayscale chunk"); }
  }
#endif
  else if(s=="wifi"){
    auto ssid=cJSON_GetObjectItem(j,"ssid"),password=cJSON_GetObjectItem(j,"password");
    if(!cJSON_IsString(ssid)||!cJSON_IsString(password)||!network_configure(ssid->valuestring,password->valuestring))event("error","Wi-Fi settings not saved; check network name and password length");
    else event("wifi_configured");
    status();
  } else if(s=="wifi_forget"){network_forget();event("wifi_forgotten");status();}
  else if(s=="weather_refresh"){network_refresh();status();}
  else if (s == "focus") {
    focus_minutes = std::clamp(num("minutes", 25), 1, 180);
    focus();
  } else if (s == "record")
    record();
  else if (s == "play")
    playback();
  else if (s == "chime")
    chime(true);
  else if (s == "volume") {
    auto value = cJSON_GetObjectItem(j, "level");
    if (!cJSON_IsNumber(value) || value->valuedouble != value->valueint ||
        value->valueint < 0 || value->valueint > 100) {
      event("error", "Volume must be an integer from 0 to 100");
      return;
    }
    nvs_handle_t store;
    esp_err_t saved = nvs_open("paperplane", NVS_READWRITE, &store);
    if (saved == ESP_OK) {
      saved = nvs_set_u8(store, "volume", value->valueint);
      if (saved == ESP_OK) saved = nvs_commit(store);
      nvs_close(store);
    }
    if (saved != ESP_OK) {
      event("error", "Could not save volume; previous level retained");
      return;
    }
    output_volume = value->valueint;
    ble_volume = output_volume;
    // Applied by audio() before the next output enable. No panel refresh needed.
    event("volume_set");
    status();
  } else if (s == "mute") {
    quiet_mode = !cJSON_IsFalse(cJSON_GetObjectItem(j, "enabled"));
    nvs_handle_t store;
    if (nvs_open("paperplane", NVS_READWRITE, &store) == ESP_OK) {
      nvs_set_u8(store, "quiet", quiet_mode);
      nvs_commit(store);
      nvs_close(store);
    }
    set_notice(quiet_mode ? "Quiet mode on: no sound or recording"
                          : "Sound and recording enabled");
    status();
  } else if (s == "audio_check") {
    auto a = audio();
    if (a) {
      a->SetOutputVolume(0);
      a->EnableInput(false);
      a->EnableOutput(true);
      std::vector<int16_t> silence(1600, 0);
      a->OutputData(silence);
      a->EnableOutput(false);
      event("audio_checked", "Codec initialized and silent PCM submitted; "
                             "listening and recording not tested");
      status();
    }
  } else if (s == "scan") {
    current_page = 4;
    scan();
  } else if (s == "nfc") {
    current_page = 5;
    nfc_write();
  } else if (s == "nfc_restore")
    nfc_restore();
  else if (s == "time") {
    auto t = cJSON_GetObjectItem(j, "epoch");
    if (cJSON_IsNumber(t) && t->valuedouble > 1700000000) {
      timeval tv = {};
      tv.tv_sec = (time_t)t->valuedouble;
      settimeofday(&tv, nullptr);
      tm local = {};
      localtime_r(&tv.tv_sec, &local);
      rtc_ok = board.rtc() && board.rtc()->SetTime(local);
      event("clock_set",
            rtc_ok ? "RTC synchronized" : "System time set; RTC unavailable");
    }
  } else if (s == "audio") {
    int offset = std::clamp(num("offset", 0), 0, memo_samples);
    int n = std::min(2048, memo_samples - offset);
    unsigned char b[5500];
    size_t out = 0;
    mbedtls_base64_encode(b, sizeof(b), &out,
                          (uint8_t *)(memo ? memo + offset : nullptr), n * 2);
    auto r = cJSON_CreateObject();
    cJSON_AddStringToObject(r, "event", "audio");
    cJSON_AddNumberToObject(r, "offset", offset);
    cJSON_AddNumberToObject(r, "total", memo_samples);
    cJSON_AddStringToObject(r, "data", (char *)b);
    emit(r);
  } else if (s == "sleep")
    shutdown();
  else
    event("error", "Unknown command");
}
static void paperplane_tick();
#ifndef PAPERPLANE_SIM
static void serial_task(void *) {
  std::string linebuf;
  linebuf.reserve(42000);
  char b[256];
  bool discard = false;
  while (true) {
    int n = usb_serial_jtag_read_bytes(b, sizeof(b), pdMS_TO_TICKS(100));
    for (int i = 0; i < n; i++) {
      if (b[i] == '\n') {
        if (!discard && !linebuf.empty())
          enqueue(linebuf.c_str());
        linebuf.clear();
        discard = false;
      } else if (!discard) {
        if (linebuf.size() < 45000)
          linebuf += b[i];
        else {
          discard = true;
          linebuf.clear();
        }
      }
    }
  }
}
// BLE GATT: service 0xFFF0, characteristic 0xFFF1; read or write one page byte
// (0..7).
static const ble_uuid16_t service_uuid = BLE_UUID16_INIT(0xFFF0),
                          telemetry_uuid = BLE_UUID16_INIT(0xFFF2),
                          page_uuid = BLE_UUID16_INIT(0xFFF1);
static int ble_telemetry(uint16_t, uint16_t, ble_gatt_access_ctxt *ctx, void *) {
  if (ctx->op != BLE_GATT_ACCESS_OP_READ_CHR) return BLE_ATT_ERR_READ_NOT_PERMITTED;
  const uint32_t power = ble_power.load();
  const uint32_t uptime = esp_timer_get_time() / 1000000;
  // Version, page, volume, flags (valid/charging), battery mV LE, uptime LE.
  uint8_t data[10] = {1, uint8_t(current_page.load()), ble_volume.load(),
      uint8_t(power >> 16), uint8_t(power), uint8_t(power >> 8),
      uint8_t(uptime), uint8_t(uptime >> 8), uint8_t(uptime >> 16), uint8_t(uptime >> 24)};
  return os_mbuf_append(ctx->om, data, sizeof(data)) == 0 ? 0 : BLE_ATT_ERR_INSUFFICIENT_RES;
}
static int ble_access(uint16_t, uint16_t, ble_gatt_access_ctxt *ctx, void *) {
  if (ctx->op == BLE_GATT_ACCESS_OP_READ_CHR) {
    uint8_t p = current_page;
    return os_mbuf_append(ctx->om, &p, 1) == 0 ? 0
                                               : BLE_ATT_ERR_INSUFFICIENT_RES;
  }
  uint8_t p = 0;
  uint16_t n = 0;
  if (ble_hs_mbuf_to_flat(ctx->om, &p, 1, &n) != 0 || n != 1 || p > 7)
    return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
  char s[50];
  snprintf(s, sizeof(s), "{\"cmd\":\"page\",\"page\":%u}", p);
  enqueue(s);
  return 0;
}
static ble_gatt_chr_def characteristics[3];
static ble_gatt_svc_def services[2];
static void advertise();
static int gap_event(ble_gap_event *e, void *) {
  if (e->type == BLE_GAP_EVENT_DISCONNECT ||
      (e->type == BLE_GAP_EVENT_CONNECT && e->connect.status != 0))
    advertise();
  return 0;
}
static void advertise() {
  uint8_t addr;
  ble_hs_id_infer_auto(0, &addr);
  ble_hs_adv_fields f = {};
  f.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
  f.name = (uint8_t *)ble_name;
  f.name_len = strlen(ble_name);
  f.name_is_complete = 1;
  ble_gap_adv_set_fields(&f);
  ble_gap_adv_params p = {};
  p.conn_mode = BLE_GAP_CONN_MODE_UND;
  p.disc_mode = BLE_GAP_DISC_MODE_GEN;
  ble_ready = ble_gap_adv_start(addr, nullptr, BLE_HS_FOREVER, &p, gap_event,
                                nullptr) == 0;
}
static void ble_host(void *) {
  nimble_port_run();
  nimble_port_freertos_deinit();
}
extern "C" void app_main() {
  commands = xQueueCreate(12, sizeof(char *));
  usb_serial_jtag_driver_config_t usb = {};
  usb.rx_buffer_size = 8192;
  usb.tx_buffer_size = 8192;
  ESP_ERROR_CHECK(usb_serial_jtag_driver_install(&usb));
  ESP_ERROR_CHECK(board.Init());
  ESP_ERROR_CHECK(panel_init() ? ESP_OK : ESP_FAIL);
  memcpy(frames[0], today_asset, 30000);
  memcpy(frames[1], outlook_asset, 30000);
  memcpy(frames[2], art_asset, 30000);
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
  tzset();
  tm t = {};
  if (board.rtc() && board.rtc()->GetTime(t)) {
    timeval tv = {};
    tv.tv_sec = mktime(&t);
    if (tv.tv_sec > 1700000000)
      settimeofday(&tv, nullptr);
  }
  esp_err_t nv = nvs_flash_init();
  if (nv != ESP_OK) {
    event("error", "NVS unavailable; radio disabled");
  } else {
    nvs_handle_t store;
    if (nvs_open("paperplane", NVS_READONLY, &store) == ESP_OK) {
      uint8_t saved_quiet = 1;
      if (nvs_get_u8(store, "quiet", &saved_quiet) == ESP_OK)
        quiet_mode = saved_quiet;
      uint8_t saved_volume = 80;
      if (nvs_get_u8(store, "volume", &saved_volume) == ESP_OK && saved_volume <= 100)
        output_volume = saved_volume;
      ble_volume = output_volume;
      size_t length = ZectrixNfc::kUserDataCapacity;
      original_ndef.resize(length);
      original_ndef_valid =
          nvs_get_blob(store, "nfc_original", original_ndef.data(), &length) ==
              ESP_OK &&
          length == ZectrixNfc::kUserDataCapacity;
      nvs_close(store);
    }
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();
    wifi_init_config_t wc = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&wc));
    network_start();
    if (nimble_port_init() == ESP_OK) {
      ble_svc_gap_init();
      ble_svc_gatt_init();
      ble_svc_gap_device_name_set(ble_name);
      characteristics[0].uuid = &page_uuid.u;
      characteristics[0].access_cb = ble_access;
      characteristics[0].flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_WRITE;
      characteristics[1].uuid = &telemetry_uuid.u;
      characteristics[1].access_cb = ble_telemetry;
      characteristics[1].flags = BLE_GATT_CHR_F_READ;
      services[0].type = BLE_GATT_SVC_TYPE_PRIMARY;
      services[0].uuid = &service_uuid.u;
      services[0].characteristics = characteristics;
      ble_gatts_count_cfg(services);
      ble_gatts_add_svcs(services);
      ble_hs_cfg.sync_cb = advertise;
      nimble_port_freertos_init(ble_host);
    }
  }
  xTaskCreate(serial_task, "paperplane_usb", 4096, nullptr, 4, nullptr);
  load_memo();
  event("ready", device_model);
  while (true) paperplane_tick();
}
#endif
static int64_t last_status = 0;
static void paperplane_tick() {
    Forecast forecast={};auto net=network_snapshot(&forecast);
    bool stale=net.forecast_valid&&time(nullptr)-forecast.observed>1800;
    if(net.generation!=weather_generation){weather_generation=net.generation;weather_override[0]=weather_override[1]=false;if(current_page<2)dirty=true;}
    if(stale!=weather_stale){weather_stale=stale;if(current_page<2)dirty=true;}
    char *s = nullptr;
    while (xQueueReceive(commands, &s, 0) == pdTRUE) {
      auto j = cJSON_Parse(s);
      free(s);
      if (j) {
        handle(j);
        cJSON_Delete(j);
      }
    }
    ZectrixButtonEvent b;
    if (board.WaitButton(&b, pdMS_TO_TICKS(50))) {
      if (b.action == ZectrixButtonAction::kLongPress) {
        if (b.button == ZectrixButton::kDown)
          shutdown();
        else if (b.button == ZectrixButton::kOk) {
          if (current_page == 3)
            playback();
          else if (current_page == 5)
            nfc_restore();
          else if (current_page == 2) {
            focus_minutes = focus_minutes == 25 ? 5 : 25;
            dirty = true;
          } else {
            current_page = 0;
            dirty = true;
          }
        }
      } else if (b.button == ZectrixButton::kUp ||
                 b.button == ZectrixButton::kDown) {
        current_page =
            (current_page + (b.button == ZectrixButton::kUp ? 7 : 1)) % 8;
        dirty = true;
      } else {
        switch (current_page) {
        case 2:
          focus();
          break;
        case 3:
          record();
          break;
        case 4:
          scan();
          break;
        case 5:
          nfc_write();
          break;
        case 6:
          dirty = true;
          break;
        default:
          event("refresh_requested");
          dirty = true;
        }
      }
    }
    int64_t now = esp_timer_get_time();
    if (focus_active && now >= focus_end) {
      focus_active = false;
      focus_done = true;
      current_page = 2;
      chime(true);
      event("focus_done");
      dirty = true;
    }
    if (focus_active && current_page == 2 && now - last_refresh > timer_refresh_us)
      dirty = true;
    if (dirty && (last_refresh == 0 || now - last_refresh > refresh_idle_us)) {
      refresh();
    }
    if (now - last_status > 5000000) {
      status();
      last_status = now;
    }
}

#ifdef PAPERPLANE_SIM
void paperplane_sim_setup() {
  current_page=0; quiet_mode=true; output_volume=80; busy=false; dirty=true;
  focus_active=false; focus_done=false; focus_minutes=25; focus_end=0;
  last_refresh=0; last_status=0; gray_valid=false; gray_received=0;
  recorded=false; memo_samples=0; wifi_count=-1; ble_ready=false;
  strcpy(notice,"Simulated hardware");
  commands=xQueueCreate(12,sizeof(char*));
  panel_init();
  memcpy(frames[0],today_asset,30000);
  memcpy(frames[1],outlook_asset,30000);
  memcpy(frames[2],art_asset,30000);
  nvs_handle_t store;
  if(nvs_open("paperplane",NVS_READONLY,&store)==ESP_OK) {
    uint8_t value;
    if(nvs_get_u8(store,"volume",&value)==ESP_OK&&value<=100) output_volume=value;
    if(nvs_get_u8(store,"quiet",&value)==ESP_OK) quiet_mode=value;
    nvs_close(store);
  }
  load_memo();
  event("ready",device_model); status();
}
void paperplane_sim_loop() {
  static std::string input;
  while(Serial.available()) {
    char ch=Serial.read();
    if(ch=='\n') {enqueue(input.c_str());input.clear();}
    else if(input.size()<45000) input+=ch;
  }
  if(sim_is_asleep()) {delay(50);return;}
  paperplane_tick();
}
#endif
