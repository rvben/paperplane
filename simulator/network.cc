#include "network.h"
void network_start() {}
bool network_configure(const char *, const char *) { return false; }
void network_forget() {}
void network_refresh() {}
bool network_audio_pause(bool) { return true; }
NetworkState network_snapshot(Forecast *) {
  return {false, false, false, 0, "Radio unavailable in simulation"};
}
