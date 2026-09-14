#pragma once
#include <cstddef>
#include <cstdint>
struct Forecast {
  float temperature, feels, wind;
  int code;
  int64_t observed;
  int64_t hour[8];
  int rain[8];
};
bool forecast_parse(const char *, size_t, Forecast &);
void forecast_draw(const Forecast &, int page, bool stale);
