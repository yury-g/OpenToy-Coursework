#pragma once
#include <stdint.h>
#include <stddef.h>

// Nesso Qwiic -> SparkFun mux. Channel 7 is the stock DA7280/LRA,
// channel 0 the Modulino Vibro. Never select 0 while touch is awake.
// Motor parameters from SparkFun's DA7280 Haptic_Driver::defaultMotor.
template <class Bus> class SparkPair {
  Bus &bus;
  static constexpr int hz=100000, mux=0x70, da=0x4a, vib=0x38, display=0x44;
  static constexpr uint8_t regList[8]={11,10,12,13,14,16,15,19};
  static constexpr uint8_t settings[8]={59,34,90,96,19,197,0,0x16};
  uint8_t original[8]{}, pins=0;
  bool configured=false, isolated=false;
  int lastA=0,lastB=0;
  bool write(int addr,const uint8_t *bytes,size_t n) {
    if(!bus.start(addr,false,hz))return false;
    bool ok=bus.write(bytes,n);
    return bus.stop() && ok;
  }
  int byteAt(int addr) {
    uint8_t b=0;
    if(!bus.start(addr,true,hz))return -1;
    bool ok=bus.read(&b,1,true);
    return bus.stop() && ok ? b : -1;
  }
  bool select(uint8_t bits) {
    return write(mux,&bits,1) && byteAt(mux)==bits;
  }
  int reg(int addr,int r) {
    uint8_t v;
    return bus.readRegister(addr,r,&v,1,hz)?v:-1;
  }
  bool set(int addr,int r,int v) {
    uint8_t data[]={uint8_t(r),uint8_t(v)};
    return write(addr,data,2);
  }
  bool spark(){ return select(0x80) && reg(da,0)==0xba; }
  bool quietTouch() {
    return isolated && reg(display,5)==(pins&~0x42) && select(0) &&
           !bus.scanID(vib,hz) && byteAt(mux)==0;
  }
  bool vibro() {
    return quietTouch() && select(1) && byteAt(vib)==0x70;
  }
  bool program(const uint8_t* values) {
    // Apply the period twice, then check both bytes after the latch.
    if(!set(da,11,values[0]) || !set(da,10,values[1]))return false;
    delay(4);
    for(int i=0;i<8;i++){
      if(!set(da,regList[i],values[i]))return false;
      delay(2);
    }
    delay(5);
    for(int i=0;i<8;i++)if(reg(da,regList[i])!=values[i])return false;
    return true;
  }
  bool stopSpark() {
    for(int attempt=0;attempt<3;attempt++){
      if(!spark())continue;
      bool stopped=set(da,35,0);
      bool idle=set(da,34,0);
      delay(25);
      if(stopped && idle && reg(da,34)==0 && reg(da,35)==0)return true;
    }
    return false;
  }
  bool motorA(int power) {
    if(!spark())return false;
    if(!set(da,35,power)||reg(da,35)!=power||reg(da,34)!=1)return false;
    int event=reg(da,3),state=reg(da,6);
    if(event<0||state<0||(event&0xda)||(state&0xda))return false;
    if(power && !lastA)++lub;
    lastA=power;
    return select(0);
  }
  bool motorB(int power) {
    if(!vibro())return false;
    const uint32_t data[]={power?1000u:0u,power?65u:0u,uint32_t(power)};
    bool sent=write(vib,reinterpret_cast<const uint8_t*>(data),power?12:8);
    if(sent && power && !lastB)++dub;
    lastB=power;
    return select(0) && sent;
  }
public:
  explicit SparkPair(Bus &wire):bus(wire){}
  bool present=false,playing=false;
  uint32_t lub=0,dub=0;
  bool detect() {
    if(byteAt(mux)!=0)return false;
    bool ok=spark();
    if(ok && (reg(da,34)==1 || reg(da,35)>0))ok=stopSpark();
    present=select(0) && ok;
    return present;
  }
  bool begin() {
    if(!present || byteAt(mux)!=0)return false;
    int out=reg(display,5), dir=reg(display,3);
    if(out<0 || (out&3)!=2 || dir<0 || (dir&7)!=7 || reg(display,5)!=out)return false;
    pins=out;
    isolated=true;
    if(!set(display,5,pins&~0x42))return false;
    delay(40);
    if(!vibro() || !vibro() || !spark())return false;
    if(reg(da,34)!=0 || reg(da,35)!=0 || (reg(da,6)&0xfa) || (reg(da,3)&0xda))return false;
    for(int i=0;i<8;i++){
      int v=reg(da,regList[i]);
      if(v<0)return false;
      original[i]=v;
    }
    configured=true;
    if(!program(settings)||!set(da,34,1)||reg(da,34)!=1||!select(0))return false;
    delay(10);
    lastA=lastB=0;
    playing=true;
    return true;
  }
  bool drive(int a,int b) {
    if(!playing || a<0 || a>50 || b<0 || b>50 || (a && b))return false;
    // 65% reaches the tested 25/127 SparkFun level and 37/50 Vibro level.
    int levelA=a ? (a*5+4)/8 : 0;
    if(levelA>30)levelA=30;
    int levelB=b ? b+3 : 0;
    if(levelB>50)levelB=50;
    if(!b && lastB && !motorB(0))return false;
    if((levelA || lastA) && !motorA(levelA))return false;
    if(levelB && !motorB(levelB))return false;
    return true;
  }
  // Read exposed buttons directly. M5.update would also poll the touchscreen.
  int buttons() { return reg(0x43,0x0f); }
  bool finish() {
    playing=false;
    bool ok=true;
    if(configured){
      ok=stopSpark() && program(original);
      configured=false;
    }
    if(isolated){
      bool closed=select(0);
      bool released=closed && set(display,5,pins);
      ok=ok && closed && released;
      delay(160);
      isolated=false;
    }
    return ok;
  }
};
#if __cplusplus < 201703L
template<class Bus> constexpr uint8_t SparkPair<Bus>::regList[8];
template<class Bus> constexpr uint8_t SparkPair<Bus>::settings[8];
#endif
