#include "panel.h"
#include "zectrix_epd.h"
#include <cassert>
#include <cstring>
static int full=0, partial=0, gray=0;
static bool fail=false;
static zectrix_epd_rect_t last;
void zectrix_epd_get_default_config(zectrix_epd_config_t*) {}
int zectrix_epd_new(const zectrix_epd_config_t*,void**p) {*p=(void*)1;return 0;}
int zectrix_epd_power_on(void*) {return 0;}
int zectrix_epd_power_off(void*) {return 0;}
int zectrix_epd_refresh_full_1bpp(void*,const uint8_t*,size_t n) {assert(n==15000);++full;return 0;}
int zectrix_epd_refresh_full_4bpp(void*,const uint8_t*,size_t n) {assert(n==60000);++gray;return 0;}
int zectrix_epd_refresh_partial_1bpp(void*,const zectrix_epd_rect_t*r,const uint8_t*,size_t n) {
 last=*r;assert(n==size_t(r->width/8*r->height));++partial;return fail?-1:0;
}
int main() {
 uint8_t frame[30000], shades[60000]={};memset(frame,0x55,sizeof(frame));
 assert(panel_init());assert(panel_show(frame));assert(full==1&&partial==0);
 frame[102]=0;assert(panel_show(frame));assert(partial==1);
 assert(last.x==8&&last.y==1&&last.width==8&&last.height==1);
 assert(panel_show(frame));assert(partial==1); // unchanged avoids needless refresh
 fail=true;frame[102]=0x55;assert(!panel_show(frame));fail=false;
 assert(panel_show(frame));assert(full==2); // failed transition invalidates baseline
 assert(panel_show_gray(shades));assert(gray==1);
 assert(panel_show(frame));assert(full==4); // white gray preclear + new BW baseline
 for(int i=0;i<13;++i) {frame[102]=(i%2)?0x55:0;assert(panel_show(frame));}
 assert(full==5); // periodic full refresh bounds ghosting
}
