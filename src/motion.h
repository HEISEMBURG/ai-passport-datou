#pragma once
#include <Wire.h>
// FoloToy portrait coordinates: right = Y, up = X, toward viewer = -Z.
// QMI8658A configuration follows the MIT FoloToy AI Passport BSP (155ab185).
struct V3{
 float x,y,z;
 V3 operator+(V3 b)const{return {x+b.x,y+b.y,z+b.z};}
 V3 operator-(V3 b)const{return {x-b.x,y-b.y,z-b.z};}
 V3 operator*(float f)const{return {x*f,y*f,z*f};}
 V3 cross(V3 b)const{return {y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x};}
 float norm2()const{return x*x+y*y+z*z;}
};
struct Fusion{
 V3 g={},neutral={},bias={},sum={},rates={};
 uint32_t last=0,armed=0,hit=0,quiet=0;
 int count=0;
 bool live=false,locked=false;
 float x=0,y=0;
 float axis(float a){
  float u=fabsf(a)-.038f;
  return u<=0?0:copysignf(fminf(.8f,u*1.45f),a);
 }
 bool feed(V3 a,V3 w,uint32_t now){
  uint32_t elapsed=now-last;last=now;
  if(elapsed>160){live=false;count=0;x=y=0;}
  float mag=a.norm2();
  if(!live){
   if(mag<.77f||mag>1.26f||w.norm2()>196||(count&&(a-sum*(1.f/count)).norm2()>.0064f)){
    count=0;return false;
   }
   if(!count){sum={};rates={};}
   sum=sum+a;rates=rates+w;
   if(++count==10){
    neutral=g=sum*.1f;bias=rates*.1f;live=true;armed=now;hit=0;locked=false;
   }
   return false;
  }
  V3 rate=w-bias;
  float dt=fminf(.06f,elapsed*.001f);
  V3 predicted=g+g.cross(rate)*(dt*.017453293f);
  predicted=predicted*(1.f/sqrtf(fmaxf(.001f,predicted.norm2())));
  V3 diff=a-predicted;
  float dev=diff.norm2();
  if(mag>.76f&&mag<1.28f&&dev<.15f){
   float k=dt/(.12f+dt);
   g=predicted*(1-k)+a*(k/sqrtf(mag));
  }else g=predicted;
  if(dev<.002f&&rate.norm2()<6)bias=bias+(w-bias)*.004f;
  float k=dt/(.06f+dt);
  x+=k*(axis(neutral.y-g.y)-x);y+=k*(axis(g.x-neutral.x)-y);
  if(locked){
   if(dev>.045f||rate.norm2()>1600)quiet=now;
   if(now-quiet>370)locked=false;
  }else if(now-armed>320 && (dev>.25f || (dev>.105f&&rate.norm2()>14400))){
   if(hit&&now-hit<115&&now-hit>=8){locked=true;quiet=now;hit=0;return true;}
   hit=now;
  }
  return false;
 }
};
struct Motion{
 uint8_t addr=0,id=0;
 bool running=false;
 uint32_t stamp=0xffffffff,polled=0,samples=0,shakes=0;
 V3 a={},w={};Fusion f;
 bool read(uint8_t r,uint8_t* dst,size_t n){
  Wire.beginTransmission(addr);Wire.write(r);
  if(Wire.endTransmission(false)!=0||Wire.requestFrom(addr,n,true)!=n)return false;
  for(size_t i=0;i<n;i++)dst[i]=Wire.read();
  return true;
 }
 bool put(uint8_t r,uint8_t v){
  Wire.beginTransmission(addr);Wire.write(r);Wire.write(v);return Wire.endTransmission()==0;
 }
 void zero(){f=Fusion{};}
 bool begin(){
  delay(20);
  for(uint8_t dev:{0x6a,0x6b}){
   addr=dev;id=0;
   if(read(0,&id,1)&&id==5)break;
   addr=0;
  }
  if(!addr||!put(0x60,0xb0))return false;
  delay(20);uint8_t val=0;
  for(int n=0;n<50;n++){if(read(0x4d,&val,1)&&val==0x80)break;delay(10);}
  if(val!=0x80||!read(0,&id,1)||id!=5)return false;
  if(!put(8,0)||!put(2,0x40)||!put(3,0x15)||!put(4,0x55)||!put(8,3))return false;
  delay(250);running=true;return true;
 }
 void pause(bool asleep){
  if(addr&&id==5&&running){put(8,asleep?0:3);if(!asleep)delay(250);}
  zero();
 }
 bool timestamp(uint32_t &t){
  uint8_t b[3];if(!read(0x30,b,3))return false;
  t=b[0]|(b[1]<<8)|(b[2]<<16);return true;
 }
 bool sample(){
  uint8_t b[12];uint32_t first,last;
  for(int n=0;n<2;n++){
   if(!timestamp(first)||first==stamp||!read(0x35,b,12)||!timestamp(last))return false;
   if(first!=last)continue;
   stamp=first;
   int16_t v[6];for(int i=0;i<6;i++)v[i]=(int16_t)(b[2*i]|(b[2*i+1]<<8));
   if((v[0]==v[1]&&v[1]==v[2]&&(v[0]==0||v[0]==-1))||
      (abs((int)v[0])>=32767&&abs((int)v[1])>=32767&&abs((int)v[2])>=32767)||
      (v[3]==-32768&&v[4]==-32768&&v[5]==-32768))return false;
   a={v[0]/8192.f,v[1]/8192.f,v[2]/8192.f};
   w={v[3]/64.f,v[4]/64.f,v[5]/64.f};
   samples++;return true;
  }
  return false;
 }
 bool poll(){
  uint32_t now=millis();if(!running||now-polled<14)return false;polled=now;
  if(!sample()){if(now-f.last>160&&f.live)zero();return false;}
  bool shake=f.feed(a,w,now);if(shake)shakes++;return shake;
 }
} motion;

