#include <Arduino.h>
#include <algorithm>
#include "ui.h"
#include "ButtonState.h"
#include "PassportAudio.h"
#include <esp_ota_ops.h>
// Offline: prevent Arduino 2.x from reformatting a newer device's NVS.
extern "C" esp_err_t __wrap_nvs_flash_init(){return ESP_OK;}
using folotoy::Button;
folotoy::detail::ButtonState keys;
folotoy::PassportAudio audio;
#include "sleep.h"
bool dirty=true,ready=false;
uint32_t lastStep,lastRender,frames=0,adc=0;
void clickFX(){
 if(!volume||!audio.isReady()||sleeping)return;
 int16_t s[320];
 for(int i=0;i<320;i++)s[i]=6100*sinf(.38f*i)*fminf(1,i/10.f)*(320-i)/320;
 audio.write(s,320,25);
}
#include "controls.inc"
void status(){
 Serial.printf("DATOU v4.4 addr=%lx ready=%d audio=%s adc=%lu ms=%lu heap=%u frame=%lu page=%d standby=%d mode=%d N=%d T=%.3f U=%.2f cool=%d vol=%d imu=%d live=%d auto=%d seconds=%u choice=%d grav=%d resume=%d idle=%lu checks=%lu wake=%d thermal=%d row=%d edit=%d confirm=%d data=%d target=%.5f\n",
 (unsigned long)esp_ota_get_running_partition()->address,ready,audio.lastError(),(unsigned long)adc,(unsigned long)millis(),ESP.getFreeHeap(),(unsigned long)frames,page,sleeping,sim.mode,sim.n,sim.T,sim.U,sim.thermal==Model::COOL,volume,motion.running,motion.f.live,delaySeconds()!=0,(unsigned)delaySeconds(),editing&&setupRow==AUTO_SLEEP?draft:delayIndex,sim.vertical>0,resumed,(unsigned long)priorIdle,(unsigned long)priorChecks,(int)esp_sleep_get_wakeup_cause(),(int)sim.thermal,setupRow,editing,confirming,dataRow,sim.goal);
}
void setup(){
 Serial.begin(115200);Serial.setTxTimeoutMs(180);
 pinMode(0,INPUT);analogReadResolution(12);analogSetPinAttenuation(0,ADC_11db);
 panelInit();
 if(!allocateScreen()){while(true){Serial.println("DATOU RAM failure");delay(1500);}}
 restoreSession();
 if((i2cOK=Wire.begin(10,7,100000))){
  resumeGauge();
  if(audio.begin(Wire,16000))audio.setVolume(volume);
  motion.begin();
 }
 if(!resumed){sim.init();for(int i=0;i<30;i++)sim.step();}
 waitForFrame();screen();flushScreen();waitForFrame();ledcWrite(0,685);keys.reset(millis(),24,650);
 ready=true;lastStep=micros();status();
}
void loop(){
 
 pollKeys();
 if(sleepDue(millis(),idleSince))deepStandby();
 if(!sleeping){
  bool shake=motion.poll();
  if(motion.running){
   if(shake&&page==0&&keys.held()==Button::None){sim.shake();toast("HEATING",orange);clickFX();}
  }
  uint32_t t=micros();int budget=8;
  while(uint32_t(t-lastStep)>=8333&&budget>0){lastStep+=8333;sim.step();budget--;if(budget%2==0)pollKeys();if(sleeping)break;}
  if(!budget && !sleeping)lastStep=t;
 }
 if(dirty||(!sleeping&&page!=1&&millis()-lastRender>=(page==0?42U:130U))){
  lastRender=millis();dirty=false;waitForFrame();screen();flushScreen();frames++;
 }

 delay(sleeping?12:1);
}

