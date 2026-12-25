#pragma once
#include "display.h"
#include "model.h"
#include "motion.h"
int page=0,setupRow=0,dataRow=3;
bool sleeping=false;
struct SleepDelay { uint16_t seconds; const char *label; };
constexpr SleepDelay delays[]={{0,"Off"},{5,"5 s"},{10,"10 s"},{15,"15 s"},{30,"30 s"},{60,"1 min"},{120,"2 min"},{300,"5 min"}};
constexpr int lastDelay=sizeof(delays)/sizeof(delays[0])-1;
constexpr int defaultDelay=2;
uint8_t delayIndex=defaultDelay;
uint32_t delaySeconds(){return delays[delayIndex].seconds;}
bool sleepDue(uint32_t now,uint32_t idleStart){
 return sleeping && delaySeconds()!=0 && (uint32_t)(now-idleStart)>=delaySeconds()*1000UL;
}
int volume=25;
const char* levels[]={"OFF","25%","50%","75%","100%"};
enum Row{COMPOSITION,NUMBER,VOLUME,RECORDS,AUTO_SLEEP,SLEEP_NOW,ROW_COUNT};
bool editing=false,confirming=false,approve=false;
int draft=0;
int currentValue(int row){
 if(row==COMPOSITION)return sim.mode;
 if(row==NUMBER)return sim.ni;

 if(row==VOLUME)return volume/25;
 if(row==AUTO_SLEEP)return delayIndex;
 return 0;
}
uint32_t toastStart=0;
const char* toastText=nullptr;
Color toastColor;
void toast(const char*s,Color c){toastText=s;toastColor=c;toastStart=millis();}
const Color palette[7][4]={
 {blue},{blue,orange},{green,hexcolor(0xd49a3a)},
 {hexcolor(0x3d4e6b),hexcolor(0xd9534f)},{hexcolor(0x2b2d30),orange},
 {hexcolor(0x6b7e8c),hexcolor(0xff6c0c)},{blue,orange,green,hexcolor(0xc58b2b)}
};
void header(){
 char s[32];snprintf(s,32,"%s  N=%d",modes[sim.mode],sim.n);
 label(14,9,page==0?"Dr. Datou":page==1?"SETUP":"FLASH DATA",page==2?f14:f17,ink);
 for(int i=0;i<3;i++)disc((page==2?113:104)+9*i,19,i==page?3:2,i==page?orange:border);
 if(page==1)label(226,11,editing?"EDIT":setupRow<4?"1 / 2":"2 / 2",f12,editing?blue:gray,2);
 if(page==0&&toastText&&millis()-toastStart<950)label(226,11,toastText,f12,toastColor,2);
 else if(page==0&&sim.thermal!=Model::HOLD){
  const char *mode=sim.thermal==Model::HEAT?"HEATING":"COOLING";
  label(226,11,mode,f12,sim.thermal==Model::HEAT?orange:blue,2);
 }else if(page!=1)label(226,11,page==0?s:modes[sim.mode],f12,gray,2);
 rect(12,34,216,1,border);
}
void metrics(int y,bool data){
 char s[32];float v=sim.best[sim.mode][sim.ni];
 if(fabsf(sim.U)<1000)snprintf(s,32,"U %.1f",sim.U);else snprintf(s,32,"U %.0e",sim.U);
 label(15,y,s,f12,ink);
 if(isnan(v))strcpy(s,"Umin --");
 else if(fabsf(v)<1000)snprintf(s,32,"Umin %.1f",v);else snprintf(s,32,"Umin %.0e",v);
 label(225,y,s,f12,orange,2);
 if(data){
  float pct=v<0?clip(sim.U/v*100,4,100):20;
  snprintf(s,32,"%.0f%%",pct);
  rect(15,y+26,210,7,hexcolor(0xdcdad5));
  rect(15,y+26,roundf(2.1f*pct),7,sim.U<=v+.15f?orange:blue);
 }else snprintf(s,32,"T %.2f",sim.T);
 label(108,y,s,f12,blue,1);
}
void plotEnergy(){
 rect(7,250,226,62,plot);rect(9,250,222,1,border);metrics(256,false);
 float v=sim.best[sim.mode][sim.ni],ref=fminf(v,baseMin[sim.ni]*escale[sim.mode]);
 float span=fmaxf(10,-ref*.65f),lo=ref-span*.06f;
 auto y=[&](float val){return 304-int(27*clip((val-lo)/(1.06f*span),0,1));};
 if(!isnan(v))for(int x=16;x<224;x+=6)rect(x,y(v),3,1,orange);
 int px=0,py=0;
 for(int i=0;i<sim.len;i++){
  int x=224-(sim.len-i-1)*208/239,Y=y(sim.hist[(sim.pos+240-sim.len+i)%240]);
  if(i)line(px,py,x,Y,blue);
  px=x;py=Y;
 }
}
void arena(){
 static int16_t ring[200][2];static bool ready=false;
 if(!ready){for(int i=0;i<200;i++){
  float a=(i/2)*.06283185f+(i%2)*.03141593f;
  ring[i][0]=120+roundf(96*cosf(a));ring[i][1]=142+roundf(96*sinf(a));
 }ready=true;}
 for(int i=0;i<200;i+=2)line(ring[i][0],ring[i][1],ring[i+1][0],ring[i+1][1],hexcolor(0xdedbd4));
 for(int i=0;i<sim.n;i++)for(int j=0;j<i;j++){
  Atom &a=sim.p[i],&b=sim.p[j];float dx=a.x-b.x,dy=a.y-b.y,r=sim.table[a.sp][b.sp].s*1.38f;
  if(dx*dx+dy*dy<r*r)line(a.x+4,a.y+26,b.x+4,b.y+26,hexcolor(0xcbc8c0));
 }
 for(int i=0;i<sim.n;i++){
  Atom &a=sim.p[i];Color c=sim.mode?palette[sim.mode][a.sp]:blend(blue,orange,255*clip(sim.T/.9f,0,1));
  disc(a.x+4,a.y+26,a.r,c);
 }
 char goal[20];snprintf(goal,20,"T* %.2f",sim.goal);
 label(12,39,goal,f12,sim.thermal==Model::HEAT?orange:sim.thermal==Model::HOLD?green:blue);
 if(sim.vertical>0){
  line(222,42,222,52,blue);line(218,48,222,52,blue);line(226,48,222,52,blue);
 }else label(228,39,"0 g",f12,gray,2);
 plotEnergy();
}
void screen(){
 rect(0,0,240,320,paper);
 if(sleeping){
  rect(0,0,240,320,ink);label(120,130,"Dr. Datou",f22,paper,1);
  label(120,168,"STANDBY",f12,orange,1);

  return;
 }
 header();
 if(page==0){arena();return;}
 char s[32];
 if(confirming){
  label(120,68,"Clear record?",f22,ink,1);
  snprintf(s,32,"%s  N=%d",modes[sim.mode],counts[dataRow]);
  label(120,104,s,f14,gray,1);
  for(int i=0;i<2;i++){
   int y=148+i*54;bool sel=i==approve;
   rect(15,y,210,44,sel?active:shade);
   if(sel)rect(15,y,4,44,orange);
   label(120,y+11,i?"Clear":"Cancel",f17,sel?orange:ink,1);
  }
  label(120,284,"UP / DOWN     OK: Confirm",f12,gray,1);
  return;
 }
 if(page==1){
  const char* names[]={"COMPOSITION","PARTICLES N","SOUND","FLASH DATA","AUTO SLEEP","STANDBY"};
  const char* nums[]={"7","13","19","24"};
  int first=setupRow/4*4;
  for(int j=0;j<4&&first+j<ROW_COUNT;j++){
   int i=first+j,y=44+61*j;
   bool sel=i==setupRow,edit=sel&&editing;
   int v=edit?draft:currentValue(i);
   const char* val=i==COMPOSITION?modes[v]:i==NUMBER?nums[v]:
     i==VOLUME?levels[v]:i==AUTO_SLEEP?delays[v].label:i==RECORDS?"VIEW":"ENTER";
   rect(10,y,220,55,edit?hexcolor(0xe1ecf3):sel?active:shade);
   if(sel)rect(10,y,3,55,edit?blue:orange);
   label(23,y+5,names[i],f12,edit?blue:sel?orange:gray);
   label(23,y+23,val,f17,edit?blue:ink);
   if(i==COMPOSITION){
    int n=0;while(n<4&&palette[v][n])n++;
    for(int k=0;k<n;k++)disc(210-15*(n-1-k),y+28,5,palette[v][k]);
   }
  }
  const char* hint=editing?"OK: Save":setupRow==RECORDS?"OK: View":setupRow==SLEEP_NOW?"OK: Sleep":"OK: Change";
  label(18,291,editing?"UP/DN: Adjust":"UP/DN: Row",f12,gray);
  label(222,291,hint,f12,gray,2);
 }else{
  metrics(48,true);
  for(int i=0;i<4;i++){
   int y=97+47*i;bool sel=i==dataRow;
   rect(10,y,220,41,sel?active:shade);if(sel)rect(10,y,3,41,orange);
   snprintf(s,32,"N = %d",counts[i]);label(23,y+10,s,f17,sel?orange:ink);
   float v=sim.best[sim.mode][i];
   if(isnan(v))strcpy(s,"--");else if(fabsf(v)<1000)snprintf(s,32,"%.1f",v);else snprintf(s,32,"%.1e",v);
   label(216,y+10,s,f17,isnan(v)?gray:ink,2);
  }
 }
 if(page==2){label(18,291,"UP/DN: Row",f12,gray);label(222,291,"OK: Clear Row",f12,gray,2);}
}

