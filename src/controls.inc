void standby(bool sleepNow){
 sleeping=sleepNow;idleSince=millis();toastText=nullptr;dirty=true;
 if(!sleeping)benchWake=false;
 motion.pause(sleeping);
 ledcWrite(0,sleeping?38:685);lastStep=micros();
}
void leaveMenu(){
 page=0;editing=confirming=false;toastText=nullptr;
}
void applyValue(){
 if(setupRow==COMPOSITION&&draft!=sim.mode){sim.mode=draft;sim.init();}
 if(setupRow==NUMBER&&draft!=sim.ni){sim.ni=draft;sim.init();}
 if(setupRow==VOLUME&&audio.setVolume(25*draft))volume=25*draft;
 if(setupRow==AUTO_SLEEP)delayIndex=draft;
 editing=false;
}
void action(Button b,bool hold,bool physical=true){
 if(b==Button::None)return;
 dirty=true;idleSince=millis();
 if(sleeping){standby(false);return;}
 const bool ok=b==Button::Ok;
 const int delta=b==Button::Up?-1:1;
 if(page==0){
  if(ok&&hold){page=1;setupRow=COMPOSITION;toastText=nullptr;}
  else if(ok){
   sim.vertical=sim.vertical>0?0:.5f;
   toast(sim.vertical>0?"GRAVITY DOWN":"ZERO GRAVITY",blue);
  }else if(hold){
   if(b==Button::Up){sim.burst();toast("RESET",orange);}
   else{sim.quench();toast("QUENCH",blue);}
  }else{
   auto next=b==Button::Up?Model::HEAT:Model::COOL;
   if(next==sim.thermal){sim.maintain();toast("HOLD TEMP",green);}
   else{sim.thermal=next;toast(next==Model::HEAT?"HEATING":"COOLING",next==Model::HEAT?orange:blue);}
  }
 }else if(ok&&hold){
  if(confirming)confirming=false;
  else if(editing)editing=false;
  else if(page==2)page=1;
  else leaveMenu();
 }else if(confirming){
  if(!ok)approve=b==Button::Down;
  else{
   if(approve){
    if(page==2)sim.best[sim.mode][dataRow]=NAN;
   }
   confirming=false;
  }
 }else if(page==2){
  if(!ok)dataRow=(dataRow+delta+4)%4;
  else if(!isnan(sim.best[sim.mode][dataRow])){confirming=true;approve=false;}
 }else if(editing){
  if(ok)applyValue();
  else{
   int limit=setupRow==COMPOSITION?6:setupRow==NUMBER?3:setupRow==VOLUME?4:setupRow==AUTO_SLEEP?lastDelay:1;
   // Up increases quantities; for lists, Up selects the previous option.
   if(setupRow==COMPOSITION)draft=(draft+delta+7)%7;
   else draft=max(0,min(limit,draft-delta));
  }
 }else if(!ok)setupRow=(setupRow+delta+ROW_COUNT)%ROW_COUNT;
 else switch(setupRow){
  case RECORDS:page=2;dataRow=sim.ni;break;
  case SLEEP_NOW:leaveMenu();standby(true);return;
  default:draft=currentValue(setupRow);editing=true;break;
 }
 if(physical)clickFX();
}
void pollKeys(){
 adc=analogReadMilliVolts(0);
 Button raw=folotoy::detail::decodeButton(adc);
 if(ignoreWakeKey){
  if(raw==Button::None){ignoreWakeKey=false;keys.reset(millis(),24,650);}
  return;
 }
 if(sleeping&&(raw!=Button::None||keys.held()!=Button::None))idleSince=millis();
 keys.update(raw,millis());
 // Consume the complete wake gesture, including its release.
 if(sleeping&&keys.pressed()!=Button::None){standby(false);ignoreWakeKey=true;return;}
 action(keys.longPressed(),true);
 action(keys.clicked(),false);
}
