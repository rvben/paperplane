#include "site_config.h"
#include "weather.h"
#include "cJSON.h"
#include "canvas.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
static bool number(cJSON *o, const char *k, double &v) {
  auto p = cJSON_GetObjectItemCaseSensitive(o, k);
  if (!cJSON_IsNumber(p) || !std::isfinite(p->valuedouble))
    return false;
  v = p->valuedouble;
  return true;
}
bool forecast_parse(const char *data, size_t len, Forecast &out) {
  cJSON *j = cJSON_ParseWithLength(data, len);
  if (!j)
    return false;
  auto c = cJSON_GetObjectItem(j, "current"),
       h = cJSON_GetObjectItem(j, "hourly");
  double temp, feels, wind, code, observed;
  Forecast f = {};
  bool ok = number(c, "temperature_2m", temp) &&
            number(c, "apparent_temperature", feels) &&
            number(c, "wind_speed_10m", wind) &&
            number(c, "weather_code", code) && number(c, "time", observed);
  ok = ok && temp >= -90 && temp <= 65 && feels >= -120 && feels <= 100 &&
       wind >= 0 && wind <= 500 && observed > 1700000000;
  if (ok) {
    f.temperature = temp;
    f.feels = feels;
    f.wind = wind;
    f.code = code;
    f.observed = observed;
  }
  auto times = cJSON_GetObjectItem(h, "time"),
       rain = cJSON_GetObjectItem(h, "precipitation_probability");
  int used = 0;
  for (int i = 0; ok && i < cJSON_GetArraySize(times) && used < 8; i++) {
    auto t = cJSON_GetArrayItem(times, i), r = cJSON_GetArrayItem(rain, i);
    if (!cJSON_IsNumber(t) || !cJSON_IsNumber(r) ||
        !std::isfinite(t->valuedouble) || !std::isfinite(r->valuedouble)) {
      ok = false;
      break;
    }
    if (t->valuedouble < f.observed)
      continue;
    if (r->valuedouble < 0 || r->valuedouble > 100 ||
        (used && t->valuedouble <= f.hour[used - 1])) {
      ok = false;
      break;
    }
    f.hour[used] = t->valuedouble;
    f.rain[used++] = r->valueint;
  }
  cJSON_Delete(j);
  if (!ok || used != 8)
    return false;
  out = f;
  return true;
}
static const char *condition(int code) {
  if (code == 0)
    return "Clear skies";
  if (code <= 3)
    return "Cloudy";
  if (code <= 48)
    return "Foggy";
  if (code <= 67)
    return "Rain";
  if (code <= 77)
    return "Snow";
  if (code <= 82)
    return "Rain showers";
  if (code <= 86)
    return "Snow showers";
  return "Thunderstorms";
}
void forecast_draw(const Forecast &f, int page, bool stale) {
  char s[100];
#ifdef PAPERPLANE_SIM
  chrome(page == 0 ? "Demo forecast" : "A little fresh air.",
#else
  chrome(page == 0 ? PAPERPLANE_LOCATION : "A little fresh air.",
#endif
         stale ? "Saved forecast / reconnecting"
               : "Forecast via Wi-Fi / Open-Meteo",
         page);
  if (page == 0) {
    snprintf(s, sizeof(s), "%.0f", f.temperature);
    text(18, 73, s, 86);
    text(150, 87, "C", 38);
    text(18, 163, condition(f.code), 38);
    snprintf(s, sizeof(s), "FEELS %.0f C   /   WIND %.0f km/h", f.feels,
             f.wind);
    text(18, 220, s, 22);
    if (f.code == 0) {
      circle(298, 137, 35, YELLOW);
      circle(298, 137, 28, BLACK);
      circle(298, 137, 24, YELLOW);
    } else {
      circle(275, 134, 22, BLACK);
      circle(306, 121, 31, BLACK);
      circle(339, 138, 20, BLACK);
      rect(264, 137, 81, 22, BLACK);
    }
  } else {
    int peak = 0;
    for (int r : f.rain)
      peak = std::max(peak, r);
    text(18, 74, peak >= 50 ? "Take an umbrella." : "Room for a walk.", 38);
    for (int i = 0; i < 8; i++) {
      int x = 20 + i * 46, h = f.rain[i] * 90 / 100;
      rect(x, 222 - h, 28, std::max(h, 2), BLACK);
      snprintf(s, sizeof(s), "%d", f.rain[i]);
      text(x, 199 - h, s, 14);
      time_t epoch = f.hour[i];
      tm t = {};
      localtime_r(&epoch, &t);
      strftime(s, sizeof(s), "%H:%M", &t);
      text(x - 2, 232, s, 14);
    }
  }
  time_t epoch = f.observed;
  tm t = {};
  localtime_r(&epoch, &t);
  strftime(s, sizeof(s),
           stale ? "Saved %d %b %H:%M / forecast may be old"
                 : "Updated %d %b %H:%M / Open-Meteo",
           &t);
  text(18, 256, s, 14);
}
