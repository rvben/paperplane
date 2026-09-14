#pragma once
#include "weather.h"
struct NetworkState {
  bool configured, connected, forecast_valid;
  unsigned generation;
  const char *message;
};
void network_start();
bool network_configure(const char *, const char *);
void network_forget();
void network_refresh();
bool network_audio_pause(bool paused);
NetworkState network_snapshot(Forecast * = nullptr);
