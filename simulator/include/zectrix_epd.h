#pragma once
#include <cstdint>
#include <cstddef>
using esp_err_t=int;
constexpr int ESP_OK=0;
using zectrix_epd_handle_t=void*;
struct zectrix_epd_config_t {};
struct zectrix_epd_rect_t { int x,y,width,height; };
void zectrix_epd_get_default_config(zectrix_epd_config_t*);
int zectrix_epd_new(const zectrix_epd_config_t*,void**);
int zectrix_epd_power_on(void*);
int zectrix_epd_power_off(void*);
int zectrix_epd_refresh_full_1bpp(void*,const uint8_t*,size_t);
int zectrix_epd_refresh_partial_1bpp(void*,const zectrix_epd_rect_t*,const uint8_t*,size_t);
int zectrix_epd_refresh_full_4bpp(void*,const uint8_t*,size_t);
