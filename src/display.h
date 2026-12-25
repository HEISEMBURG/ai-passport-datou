#pragma once
#include <driver/spi_master.h>
#include "fonts.h"
#include "PassportPins.h"
#include <driver/gpio.h>
using Pins=folotoy::PassportPins;
using Color=uint16_t;
constexpr Color rgb(int r,int g,int b){return ((r&248)<<8)|((g&252)<<3)|(b>>3);}
constexpr Color hexcolor(int c){return rgb(c>>16,c>>8,c&255);}
constexpr Color paper=hexcolor(0xfaf9f6),ink=hexcolor(0x1d1f21),gray=hexcolor(0x686b70),
 orange=hexcolor(0xea6a20),blue=hexcolor(0x346995),green=hexcolor(0x257d68),border=hexcolor(0xe4e1da),
 shade=hexcolor(0xf1efea),active=hexcolor(0xfce9dc),plot=hexcolor(0xf6f5f0);
Color *rows[320]={};
inline Color sw(Color c){return __builtin_bswap16(c);}
spi_device_handle_t lcd;
spi_transaction_t framesTx[20]={};
int queued=0;
void waitForFrame(){
 while(queued>0){
  spi_transaction_t *done=nullptr;
  ESP_ERROR_CHECK(spi_device_get_trans_result(lcd,&done,portMAX_DELAY));
  queued--;
 }
 digitalWrite(Pins::lcdCs,HIGH);
}
void tx(const void* data,int n){
 spi_transaction_t t={};t.length=n*8;t.tx_buffer=data;
 ESP_ERROR_CHECK(spi_device_polling_transmit(lcd,&t));
}
void cmd(uint8_t op,const uint8_t *payload=nullptr,int n=0){
 digitalWrite(Pins::lcdCs,LOW);digitalWrite(Pins::lcdDc,LOW);
 tx(&op,1);digitalWrite(Pins::lcdDc,HIGH);
 if(n)tx(payload,n);
 digitalWrite(Pins::lcdCs,HIGH);
}
void panelInit(){
 gpio_deep_sleep_hold_dis();
 for(int pin:{1,8,9,20,21}){
  gpio_hold_dis((gpio_num_t)pin);pinMode(pin,OUTPUT);digitalWrite(pin,pin==1?HIGH:LOW);
 }
 spi_bus_config_t bus={};
 bus.mosi_io_num=9;bus.miso_io_num=-1;bus.sclk_io_num=8;
 bus.quadwp_io_num=-1;bus.quadhd_io_num=-1;bus.max_transfer_sz=7680;
 ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST,&bus,SPI_DMA_CH_AUTO));
 spi_device_interface_config_t cfg={};
 cfg.clock_speed_hz=40000000;cfg.mode=0;cfg.spics_io_num=-1;
 cfg.queue_size=20;cfg.flags=SPI_DEVICE_HALFDUPLEX;
 ESP_ERROR_CHECK(spi_bus_add_device(SPI2_HOST,&cfg,&lcd));
 cmd(0x11);delay(120);cmd(1);delay(150);cmd(0x11);delay(120);
 uint8_t fmt=0x55,rot=0;
 cmd(0x3A,&fmt,1);cmd(0x36,&rot,1);
 #include "panel.inc"
 for(auto &c:commands)cmd(c.code,c.data,c.count);
 cmd(0x21);cmd(0x13);delay(10);cmd(0x29);delay(40);
 ledcSetup(0,5000,10);ledcAttachPin(21,0);ledcWrite(0,0);
}
bool allocateScreen(){
 for(int i=0;i<320;i+=16){
  auto block=(Color*)heap_caps_malloc(240*16*2,MALLOC_CAP_DMA|MALLOC_CAP_INTERNAL);
  if(!block)return false;
  for(int j=0;j<16;j++)rows[i+j]=block+j*240;
 }
 return true;
}
void flushScreen(){
 
 const uint8_t cols[]={0,0,0,239},lines[]={0,0,1,63};
 cmd(0x2a,cols,4);cmd(0x2b,lines,4);cmd(0x2c);
 digitalWrite(1,LOW);
 for(int i=0;i<20;i++){
  auto &t=framesTx[i];t.length=7680*8;t.tx_buffer=rows[i*16];
  ESP_ERROR_CHECK(spi_device_queue_trans(lcd,&t,portMAX_DELAY));queued++;
 }
}
void pix(int x,int y,Color c){if(unsigned(x)<240&&unsigned(y)<320)rows[y][x]=sw(c);}
void rect(int x,int y,int w,int h,Color c){
 int end=min(240,x+w);x=max(x,0);
 if(end<=x)return;
 for(int j=max(0,y);j<min(y+h,320);j++)std::fill(rows[j]+x,rows[j]+end,sw(c));
}
void line(int x,int y,int X,int Y,Color c){
 int dx=abs(X-x),dy=-abs(Y-y),sx=X>x?1:-1,sy=Y>y?1:-1,e=dx+dy;
 for(;;){pix(x,y,c);if(x==X&&y==Y)break;int t=2*e;if(t>=dy){e+=dy;x+=sx;}if(t<=dx){e+=dx;y+=sy;}}
}
Color blend(Color a,Color b,unsigned f){
 int r=((a>>11)*(255-f)+(b>>11)*f+127)/255;
 int g=(((a>>5)&63)*(255-f)+((b>>5)&63)*f+127)/255;
 int bl=((a&31)*(255-f)+(b&31)*f+127)/255;
 return (r<<11)|(g<<5)|bl;
}

// Subpixel centers, exact 4 x 4 coverage in the perimeter band.
// Blend with the existing pixel, preserving other particles and lines.
void disc(float cx,float cy,float radius,Color c){
 int X=lroundf(cx*16),Y=lroundf(cy*16),R=lroundf(radius*16);
 int inner=(R-10)*(R-10),outer=(R+10)*(R+10);
 int x0=max(0,(X-R-10)/16),x1=min(239,(X+R+10)/16);
 int y0=max(0,(Y-R-10)/16),y1=min(319,(Y+R+10)/16);
 for(int y=y0;y<=y1;y++){
  int v=y*16-Y;
  for(int x=x0;x<=x1;x++){
   int u=x*16-X,d=u*u+v*v;
   if(d>=outer)continue;
   Color &dst=rows[y][x];
   if(d<=inner){dst=sw(c);continue;}
   int n=0;
   for(int j=v-6;j<=v+6;j+=4)for(int i=u-6;i<=u+6;i+=4)n+=i*i+j*j<=R*R;
   if(n)dst=sw(blend(sw(dst),c,(n*255+8)/16));
  }
 }
}
int textWidth(const char*s,const Face &f){
 int w=0;while(*s){int k=*s++-32;if(k>=0&&k<95)w+=(f.off[k+1]-f.off[k])/f.h;}return w;
}
void label(int x,int y,const char*s,const Face &f,Color c,int align=0){
 x-=textWidth(s,f)*align/2;
 while(*s){
  int k=*s++-32;if(k<0||k>=95)continue;
  int w=(f.off[k+1]-f.off[k])/f.h;
  auto p=f.data+f.off[k];
  for(int j=0;j<f.h;j++)for(int i=0;i<w;i++){
   int a=*p++;if(a&&unsigned(x+i)<240&&unsigned(y+j)<320){
    auto &v=rows[y+j][x+i];v=sw(blend(sw(v),c,a));
   }
  }
  x+=w;
 }
}
