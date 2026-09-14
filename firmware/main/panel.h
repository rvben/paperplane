#pragma once
#include <cstdint>
bool panel_init();
bool panel_show(const uint8_t *pixels);
#ifdef PAPERPLANE_NOTE4
bool panel_show_gray(const uint8_t *pixels);
int panel_refresh_ms();
const char *panel_refresh_mode();
#endif
