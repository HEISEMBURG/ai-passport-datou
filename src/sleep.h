#pragma once
#include <esp_sleep.h>
#include <esp_system.h>
#include <type_traits>
// FoloToy AI Passport low-power sequence, adapted from FoloToy/ai-passport
// 155ab185 (MIT). Keep the ADC ladder as the single normal wake source.
static_assert(std::is_trivially_copyable<Model>::value,"RTC snapshot requires a plain model");
struct ResumeInfo{
 uint32_t magic,idleMs,checks;
 int current,row,record,level;
 uint8_t delayChoice;
 uint8_t model[sizeof(Model)];
};
RTC_DATA_ATTR ResumeInfo retained={};
uint32_t idleSince=0,priorIdle=0,priorChecks=0;
bool benchWake=false,resumed=false,ignoreWakeKey=false;
bool i2cOK=false;
int readPowerReg(uint8_t addr,uint8_t r){
 if(!i2cOK)return -1;
 Wire.beginTransmission(addr);Wire.write(r);
 if(Wire.endTransmission(false)||Wire.requestFrom(addr,(size_t)1,true)!=1)return -1;
 return Wire.read();
}
bool writePowerReg(uint8_t addr,uint8_t r,uint8_t v){
 if(!i2cOK)return false;
 Wire.beginTransmission(addr);Wire.write(r);Wire.write(v);
 return Wire.endTransmission(true)==0;
}
void resumeGauge(){
 if(readPowerReg(0x63,8)==0xf0){
  writePowerReg(0x63,8,0x30);delay(20);
  writePowerReg(0x63,8,0);delay(10);
 }
}
bool sleepGauge(){
 for(int n=0;n<2;n++){
  if(!writePowerReg(0x63,8,0xf0))continue;
  delay(5);if(readPowerReg(0x63,8)==0xf0)return true;
 }
 return false;
}
bool sleepCodec(){
 static const uint8_t seq[][2]={{0x32,0},{0x17,0},{0xe,0xff},{0x12,2},{0x14,0},{0xd,0xfa},
 {0x15,0},{2,0x10},{0,0},{0,0x1f},{1,0x30},{1,0},{0x45,1},{0xd,0xfc},{2,0}};
 for(int n=0;n<2;n++){
  bool ok=true;
  for(auto &item:seq)ok&=writePowerReg(0x18,item[0],item[1]);
  int reg=readPowerReg(0x18,14);
  if(ok&&reg>=0&&(reg&127)==127&&readPowerReg(0x18,0)==31&&readPowerReg(0x18,1)==0&&
     readPowerReg(0x18,13)==252&&readPowerReg(0x18,18)==2&&readPowerReg(0x18,69)==1)return true;
  delay(8);
 }
 return false;
}
void restoreSession(){
 if(esp_reset_reason()==ESP_RST_DEEPSLEEP&&retained.magic==0x44415437){
  memcpy(&sim,retained.model,sizeof sim);
  page=retained.current;setupRow=retained.row;dataRow=retained.record;volume=retained.level;
  delayIndex=retained.delayChoice<=lastDelay?retained.delayChoice:defaultDelay;priorIdle=retained.idleMs;priorChecks=retained.checks;
  resumed=true;ignoreWakeKey=true;
 }
 retained.magic=0;
}
void sleepPanel(){
 ledcWrite(0,0);waitForFrame();cmd(0x28);delay(15);cmd(0x10);delay(120);
 ledcDetachPin(21);
 spi_bus_remove_device(lcd);spi_bus_free(SPI2_HOST);
 bool ok=true;
 for(int n:{1,8,9,20,21}){
  auto p=(gpio_num_t)n;
  gpio_reset_pin(p);gpio_set_pull_mode(p,GPIO_FLOATING);
  gpio_set_level(p,n==1);gpio_set_direction(p,GPIO_MODE_OUTPUT);
  ok&=gpio_hold_en(p)==ESP_OK;
 }
 gpio_deep_sleep_hold_en();if(ok)retained.checks|=8;
}
void deepStandby(){
 retained.idleMs=millis()-idleSince;
 retained.current=page;retained.row=setupRow;retained.record=dataRow;
 retained.level=volume;retained.delayChoice=delayIndex;
 memcpy(retained.model,&sim,sizeof sim);
 waitForFrame();
 gpio_reset_pin(GPIO_NUM_0);
 gpio_set_direction(GPIO_NUM_0,GPIO_MODE_INPUT);gpio_set_pull_mode(GPIO_NUM_0,GPIO_PULLUP_ONLY);
 delay(20);
 if(!gpio_get_level(GPIO_NUM_0)||esp_deep_sleep_enable_gpio_wakeup(1ULL,ESP_GPIO_WAKEUP_GPIO_LOW)!=ESP_OK){
  pinMode(0,INPUT);analogSetPinAttenuation(0,ADC_11db);
  idleSince=millis();return;
 }
 // One-shot USB test only. Normal standby never arms a timer.
 if(benchWake)esp_sleep_enable_timer_wakeup(4000000ULL);
 retained.checks=1;
 if(sleepGauge())retained.checks|=2;
 audio.end();if(sleepCodec())retained.checks|=4;
 if(i2cOK)Wire.end();
 for(int pin:{2,3,4,5,6,7,10}){
  gpio_reset_pin((gpio_num_t)pin);gpio_set_direction((gpio_num_t)pin,GPIO_MODE_INPUT);
  gpio_set_pull_mode((gpio_num_t)pin,GPIO_FLOATING);
 }
 sleepPanel();
 retained.magic=0x44415437;
 esp_deep_sleep_start();
}
