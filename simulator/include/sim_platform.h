#pragma once
#include "Arduino.h"
#include "Preferences.h"
#include "cJSON.h"
#include "canvas.h"
#include "panel.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "sim_input.h"
#include <algorithm>
#include <deque>
#include <vector>
#include <cstring>
#include <ctime>
#include <sys/time.h>
#define settimeofday sim_settimeofday
inline int sim_settimeofday(const timeval*,const void*){return 0;}
#define EXT_RAM_BSS_ATTR
#include "zectrix_epd.h"
constexpr int ESP_FAIL=-1;
#define ESP_ERROR_CHECK(e) do {if((e)!=ESP_OK) std::abort();} while(0)
#define pdMS_TO_TICKS(ms) (ms)
#define pdTRUE true
inline void vTaskDelay(unsigned ms){delay(ms);}
using QueueHandle_t=std::deque<char*>*;
inline QueueHandle_t xQueueCreate(int,int){return new std::deque<char*>;}
inline bool xQueueSend(QueueHandle_t q,char**p,int){q->push_back(*p);return true;}
inline bool xQueueReceive(QueueHandle_t q,char**p,int){if(q->empty())return false;*p=q->front();q->pop_front();return true;}
inline void usb_serial_jtag_write_bytes(const void*p,size_t n,int){Serial.write((const uint8_t*)p,n);}
inline size_t heap_caps_get_total_size(unsigned){return 8*1024*1024;}
inline size_t heap_caps_get_largest_free_block(unsigned){return 1024*1024;}
inline size_t esp_get_free_heap_size(){return 4*1024*1024;}
inline const char* esp_err_to_name(int){return "Unavailable in simulator";}
using nvs_handle_t=Preferences*;
constexpr int NVS_READONLY=0,NVS_READWRITE=1;
inline int nvs_open(const char*name,int mode,nvs_handle_t*out){auto p=new Preferences;if(!p->begin(name,mode==NVS_READONLY)){delete p;return ESP_FAIL;}*out=p;return ESP_OK;}
inline int nvs_set_u8(nvs_handle_t p,const char*k,uint8_t v){return p->putUChar(k,v)==1?0:-1;}
inline int nvs_get_u8(nvs_handle_t p,const char*k,uint8_t*v){if(!p->isKey(k))return -1;*v=p->getUChar(k,0);return 0;}
inline int nvs_commit(nvs_handle_t){return 0;}
inline void nvs_close(nvs_handle_t p){p->end();delete p;}
inline int nvs_set_blob(nvs_handle_t,const char*,const void*,size_t){return -1;}
struct AudioCodec {bool valid(){return false;} void SetOutputVolume(int){} void EnableOutput(bool){} void EnableInput(bool){} void OutputData(std::vector<int16_t>&){} bool InputData(std::vector<int16_t>&){return false;}};
struct ZectrixNfc {static constexpr size_t kUserDataCapacity=512;int ReadUserData(int,void*,size_t){return -1;}int WriteUserData(int,const void*,size_t){return -1;}int WriteUriNdef(const char*){return -1;}int ReadNdef(std::vector<uint8_t>*){return -1;}void PowerOff(){}};
struct SimRtc {bool GetTime(tm&t){time_t v=1700000000+millis()/1000;gmtime_r(&v,&t);return true;}bool SetTime(const tm&){return false;}};
enum class ZectrixButton {kUp,kDown,kOk};
enum class ZectrixButtonAction {kShortPress,kLongPress};
struct ZectrixButtonEvent {ZectrixButton button;ZectrixButtonAction action;};
struct SimPower {uint16_t battery_mv;unsigned battery_percent;bool battery_valid;struct {bool charging,full;} charge;};
bool sim_is_asleep();void sim_sleep();
struct ZectrixBoard {
 AudioCodec* PrepareAudio(){return nullptr;} ZectrixNfc* nfc(){return nullptr;}
 SimRtc* rtc(){return nullptr;}
 SimPower ReadPowerSnapshot(){auto&s=sim_input();return {uint16_t(3300+s.battery_pct*9),unsigned(s.battery_pct),true,{s.charging,s.battery_pct==100}};}
 void SetPowerLed(bool){}void SetAudioPower(bool){}void CutBatteryPower(){}
 bool WaitButton(ZectrixButtonEvent*,unsigned);
};
constexpr int GPIO_NUM_18=18,ESP_EXT1_WAKEUP_ANY_LOW=0;
inline int gpio_get_level(int){return 1;}
inline void esp_sleep_enable_ext1_wakeup(uint64_t,int){}
inline void esp_deep_sleep_start(){sim_sleep();}
inline void esp_wifi_stop(){}inline void ble_gap_adv_stop(){}
struct wifi_scan_config_t {bool show_hidden;};
struct wifi_ap_record_t {int rssi;char ssid[33];};
inline int esp_wifi_scan_start(wifi_scan_config_t*,bool){return ESP_FAIL;}
inline void esp_wifi_scan_get_ap_num(uint16_t*p){*p=0;}
inline void esp_wifi_scan_get_ap_records(uint16_t*,wifi_ap_record_t*){}
int mbedtls_base64_decode(unsigned char*,size_t,size_t*,const unsigned char*,size_t);
int mbedtls_base64_encode(unsigned char*,size_t,size_t*,const unsigned char*,size_t);
