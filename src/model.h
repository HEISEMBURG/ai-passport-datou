#pragma once
#include <math.h>
struct Pair {float s,e;};
struct Atom {float x,y,vx,vy,fx,fy,r;int sp;};
const int counts[]={7,13,19,24};
const char* modes[]={"Pure","Binary","Core-Shell","Janus","Ionic","Dopant","HEA-4"};
const float baseMin[]={-13,-28.5f,-48,-61.5f},escale[]={1,1.08f,.95f,1.05f,1.15f,1.06f,.92f};
float clip(float v,float lo,float hi){return v<lo?lo:(v>hi?hi:v);}
float rnd(){return (esp_random()>>8)*(1.f/16777216);}
struct Model{
 int mode=0,ni=3,n=24,pos=0,len=0,steps=0;
 float T=.85f,goal=.85f,U=0,tilt=0,vertical=.5f,hist[240],best[7][4];
 enum Thermal : uint8_t { HOLD, HEAT, COOL };
 Thermal thermal=HOLD;
 void maintain(){thermal=HOLD;}
 void quench(){
  goal=.02f;maintain();
  float ke=0;
  for(int i=0;i<n;i++)ke+=.5f*(p[i].vx*p[i].vx+p[i].vy*p[i].vy);
  float scale=ke>1e-8f?sqrtf(goal*n/ke):0;
  for(int i=0;i<n;i++){p[i].vx*=scale;p[i].vy*=scale;}
  T=scale>0?goal:0;
 }
 void advanceTemperature(){
  // 120 steps/s, 8.2 s for a full sweep.
  if(thermal==HEAT){
   goal=fminf(1.25f,goal+.00125f);
   if(goal>=1.25f)maintain();
  }else if(thermal==COOL){
   goal=fmaxf(.02f,goal-.00125f);
   if(goal<=.02f)maintain();
  }
 }
 Atom p[24]; Pair table[4][4];
 Model(){
  for(auto &row:best)for(float &v:row)v=NAN;
  best[0][0]=-12.4f;best[0][1]=-27.9f;best[0][2]=-47.2f;best[0][3]=-59.5f;
  best[5][1]=-26.4f;best[5][2]=-44.8f;
 }
 Pair pairFor(int a,int b){
  const float sig[]={19,22,25,28},eps[]={1,1.1f,.9f,1.05f};
  switch(mode){
   case 0:return {24,1};
   case 1:return a!=b?Pair{22,1.5f}:a?Pair{19,.5f}:Pair{25,1};
   case 2:return {23,a!=b?1.f:a?.45f:1.8f};
   case 3:return a==b?Pair{23,1.5f}:Pair{25,.35f};
   case 4:return a==b?Pair{30,.12f}:Pair{22,2};
   case 5:return a!=b?Pair{28,.95f}:a?Pair{31,.8f}:Pair{23,1.1f};
   default:return {(.5f*(sig[a]+sig[b])),sqrtf(eps[a]*eps[b])};
  }
 }
 void init(){
  n=counts[ni];T=goal=.85f;U=0;pos=len=steps=0;maintain();
  for(int i=0;i<4;i++)for(int j=0;j<4;j++)table[i][j]=pairFor(i,j);
  for(int i=0;i<n;i++){
   int a=mode==1?i>=roundf(n*.6f):mode==2?i>=roundf(n*.4f):mode==3||mode==4?i%2:mode==5?i==0:mode==6?i%4:0;
   float f=float(i)/n,ang=f*6.2831853f+rnd()*.4f,r=16+sqrtf(f)*58;
   p[i]={116+r*cosf(ang),116+r*sinf(ang),(rnd()-.5f)*1.4f,(rnd()-.5f)*1.4f,0,0,table[a][a].s*.42f,a};
  }
 }
 void burst(){
  // Concentric shells avoid starting with overlapping particles.
  init();
  float phase=rnd()*6.2831853f;
  for(int i=0;i<n;i++){
   int start=i<6?0:i<18?6:18;
   int count=start==0?6:start==6?(n<18?n-6:12):n-18;
   float r=start==0?25:start==6?53:79;
   float a=phase+6.2831853f*(i-start)/count+(start==6?.262f:0);
   float v=3.1f+1.1f*rnd();
   Atom &q=p[i];
   q.x=116+r*cosf(a);q.y=116+r*sinf(a);
   q.vx=v*cosf(a);q.vy=v*sinf(a);
  }
 }
 void shake(){
  thermal=HEAT;
  for(int i=0;i<n;i++){p[i].vx+=(rnd()-.5f)*3;p[i].vy+=(rnd()-.5f)*3;}
 }
 void step(){
  for(int i=0;i<n;i++){
   Atom &a=p[i];a.vx+=a.fx*.14f;a.vy+=a.fy*.14f;
   a.x+=a.vx*.28f;a.y+=a.vy*.28f;a.fx=0;a.fy=vertical*.12f;
  }
  U=0;float ke=0;
  for(int i=0;i<n;i++){
   Atom &a=p[i];
   for(int j=i+1;j<n;j++){
    Atom &b=p[j];float x=b.x-a.x,y=b.y-a.y,d=x*x+y*y;
    Pair q=table[a.sp][b.sp];float rc=2.6f*q.s;
    if(d<rc*rc&&d>16){
     float r=q.s*q.s/d,r6=r*r*r,r12=r6*r6;
     U+=4*q.e*(r12-r6);
     float k=clip(24*q.e/d*(2*r12-r6),-2.5f,2.5f);
     a.fx-=k*x;a.fy-=k*y;b.fx+=k*x;b.fy+=k*y;
    }
   }
   float x=a.x-116,y=a.y-116,d=sqrtf(x*x+y*y);
   float k=.00055f+(d>96-a.r?(d-96+a.r)*.08f/d:0);
   a.fx-=x*k;a.fy-=y*k;
   a.vx+=a.fx*.14f;a.vy+=a.fy*.14f;ke+=.5f*(a.vx*a.vx+a.vy*a.vy);
  }
  advanceTemperature();
  T=ke/n;
  if(T>1e-5f){
   float scale=clip(sqrtf(1+.06f*(goal/T-1)),.92f,1.08f);
   for(int i=0;i<n;i++){p[i].vx*=scale;p[i].vy*=scale;}
  }
  if((++steps&1)==0){hist[pos]=U;pos=(pos+1)%240;if(len<240)len++;}
  float &v=best[mode][ni];if(isnan(v)||U<v)v=U;
 }
} sim;
