#include "memo_store.h"
#include "canvas.h"
#include <cstdio>
#include "weather.h"
#include <cassert>
#include <cstring>
#include <string>
#include <vector>
static std::vector<uint8_t> flash(2 * MEMO_SLOT_SIZE, 255);
static bool fail_header = false;
static bool rd(size_t at, void *p, size_t n) {
  if (at + n > flash.size())
    return false;
  memcpy(p, flash.data() + at, n);
  return true;
}
static bool wr(size_t at, const void *p, size_t n) {
  if (at + n > flash.size())
    return false;
  if (fail_header && at % MEMO_SLOT_SIZE == 0) {
    memcpy(flash.data() + at, p, 8);
    return false;
  }
  auto b = (const uint8_t *)p;
  for (size_t i = 0; i < n; i++)
    flash[at + i] &= b[i];
  return true;
}
static bool er(size_t at, size_t n) {
  if (at + n > flash.size())
    return false;
  memset(flash.data() + at, 255, n);
  return true;
}
int main(int argc, char **argv) {
  MemoStorage store = {rd, wr, er};
  std::vector<int16_t> a(128000, 1234), b(128000, -2345), out(128000);
  assert(memo_store_load(store, out.data(), out.size()) == 0);
  assert(memo_store_save(store, a.data(), a.size()));
  assert(memo_store_load(store, out.data(), out.size()) == 128000 && out == a);
  fail_header = true;
  assert(!memo_store_save(store, b.data(), b.size()));
  assert(memo_store_load(store, out.data(), out.size()) == 128000 && out == a);
  fail_header = false;
  assert(memo_store_save(store, b.data(), b.size()));
  assert(memo_store_load(store, out.data(), out.size()) == 128000 && out == b);
  flash[MEMO_SLOT_SIZE + 40] ^= 1;
  assert(memo_store_load(store, out.data(), out.size()) == 128000 && out == a);
  assert(!memo_store_save(store, b.data(), 128001));
  std::string json =
      R"({"current":{"temperature_2m":19.5,"apparent_temperature":18,"wind_speed_10m":12,"weather_code":3,"time":1800000000},"hourly":{"time":[1800000000,1800003600,1800007200,1800010800,1800014400,1800018000,1800021600,1800025200],"precipitation_probability":[0,10,20,30,40,50,60,70]}})";
  Forecast f = {};
  assert(forecast_parse(json.data(), json.size(), f));
  assert(f.rain[7] == 70 && f.temperature == 19.5);
  auto original = f;
  auto invalid = json;
  invalid.replace(invalid.find("0,10,20"), 7, "0,null,20");
  assert(!forecast_parse(invalid.data(), invalid.size(), f));
  assert(memcmp(&f, &original, sizeof(f)) == 0);
  assert(!forecast_parse("{}", 2, f));
  forecast_draw(original, 0, false);
  if(argc>1){FILE*f=fopen((std::string(argv[1])+"-today.bin").c_str(),"wb");assert(f);fwrite(fb,1,30000,f);fclose(f);}
  forecast_draw(original, 1, true);
  if(argc>1){FILE*f=fopen((std::string(argv[1])+"-rain.bin").c_str(),"wb");assert(f);fwrite(fb,1,30000,f);fclose(f);}
}
