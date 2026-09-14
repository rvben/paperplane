#include "sim_platform.h"
#include "zectrix_epd.h"
#include "framebuffer.h"
#include "target.h"
#include "runtime.h"
#include <stdexcept>
static bool asleep=false,wake_armed=false;
bool sim_is_asleep(){return asleep;}
struct SleepSignal {};
void sim_sleep(){asleep=true;wake_armed=false;throw SleepSignal{};}
void paperplane_sim_setup();void paperplane_sim_loop();
bool ZectrixBoard::WaitButton(ZectrixButtonEvent*e,unsigned ms){
 delay(ms);
 static bool old[3]={};static unsigned pressed[3]={};static bool held[3]={};
 const int pins[3]={17,18,0};
 for(int i=0;i<3;i++){
  bool down=digitalRead(pins[i])==0;
  if(down&&!old[i]){pressed[i]=millis();held[i]=false;}
  bool longpress=down&&!held[i]&&millis()-pressed[i]>=3000;
  bool shortpress=!down&&old[i]&&!held[i];old[i]=down;
  if(longpress||shortpress){held[i]=longpress;*e={i==0?ZectrixButton::kUp:i==1?ZectrixButton::kDown:ZectrixButton::kOk,longpress?ZectrixButtonAction::kLongPress:ZectrixButtonAction::kShortPress};return true;}
 }
 return false;
}
static const char alphabet[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
int mbedtls_base64_decode(unsigned char*out,size_t cap,size_t*n,const unsigned char*in,size_t len){
 unsigned acc=0;int bits=0;*n=0;
 for(size_t i=0;i<len;i++){if(in[i]=='=')break;const char*p=strchr(alphabet,in[i]);if(!p||!in[i])return -1;acc=(acc<<6)|unsigned(p-alphabet);bits+=6;if(bits>=8){bits-=8;if(*n>=cap)return -1;out[(*n)++]=(acc>>bits)&255;}}return 0;
}
int mbedtls_base64_encode(unsigned char*out,size_t cap,size_t*n,const unsigned char*in,size_t len){
 *n=0;if(cap<((len+2)/3)*4+1)return -1;
 for(size_t i=0;i<len;i+=3){unsigned v=unsigned(in[i])<<16;if(i+1<len)v|=unsigned(in[i+1])<<8;if(i+2<len)v|=in[i+2];out[(*n)++]=alphabet[v>>18];out[(*n)++]=alphabet[(v>>12)&63];out[(*n)++]=i+1<len?alphabet[(v>>6)&63]:'=';out[(*n)++]=i+2<len?alphabet[v&63]:'=';}out[*n]=0;return 0;
}
void zectrix_epd_get_default_config(zectrix_epd_config_t*){}
int zectrix_epd_new(zectrix_epd_config_t const*,void**p){*p=(void*)1;sim_framebuffer().init(400,300);return 0;}
int zectrix_epd_power_on(void*){return 0;}int zectrix_epd_power_off(void*){return 0;}
static void blit(const uint8_t*p,int x,int y,int w,int h,int bits){
 auto&f=sim_framebuffer();for(int yy=0;yy<h;yy++)for(int xx=0;xx<w;xx++){
 int i=yy*w+xx;int v=bits==1?((p[i/8]>>(7-i%8))&1)*255:((p[i/2]>>(i%2?0:4))&15)*17;
 f.data()[(y+yy)*400+x+xx]=uint16_t(((v>>3)<<11)|((v>>2)<<5)|(v>>3));}
}
int zectrix_epd_refresh_full_1bpp(void*,const uint8_t*p,size_t){delay(1299);blit(p,0,0,400,300,1);return 0;}
int zectrix_epd_refresh_partial_1bpp(void*,const zectrix_epd_rect_t*r,const uint8_t*p,size_t){delay(810);blit(p,r->x,r->y,r->width,r->height,1);return 0;}
int zectrix_epd_refresh_full_4bpp(void*,const uint8_t*p,size_t){delay(7316);blit(p,0,0,400,300,4);return 0;}
static void setup(){asleep=false;sim_serial_clear();paperplane_sim_setup();}
static void loop(){
 if(asleep){
  if(digitalRead(18)!=0)wake_armed=true;
  else if(wake_armed){asleep=false;paperplane_sim_setup();}
 }
 try {paperplane_sim_loop();} catch(const SleepSignal&) {}
}
static const SimButton buttons[]={{"UP",ACT_GPIO,17,'u',EDGE_RIGHT,.61f,true},{"DOWN",ACT_GPIO,18,'d',EDGE_RIGHT,.77f,true},{"OK",ACT_GPIO,0,' ',EDGE_BOTTOM,.8f,true}};
static const BoardDesc board={"Zectrix NOTE4",400,300,false,true,false,buttons,3};
static const SimTarget target={"note4","Paperplane monochrome e-paper firmware",setup,loop,&board};
static struct Register {Register(){sim_register_target(&target);}} reg;
