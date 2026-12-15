#pragma once
#include <stdint.h>
#include <stddef.h>
#include <initializer_list>

// One directly connected encoder and one vibration motor on Nesso Qwiic.
template<class Bus>
class Accessories {
  static constexpr unsigned hz=100000;
  Bus &bus;
  int16_t position=0;
  bool down=false;
  bool read(uint8_t addr, uint8_t *data, size_t n) {
    if(!bus.start(addr,true,hz)) return false;
    bool ok=bus.read(data,n,true);
    return bus.stop() && ok;
  }
  bool send(uint8_t addr, const uint8_t *data, size_t n) {
    if(!bus.start(addr,false,hz)) return false;
    bool ok=bus.write(data,n);
    return bus.stop() && ok;
  }
  static int16_t pos(const uint8_t *b) {
    return int16_t(b[1] | (uint16_t(b[2])<<8));
  }
  bool sample(uint8_t a, uint8_t *b) {
    return read(a,b,4) && (b[0]==0x74 || b[0]==0x76) && b[3]<=1;
  }
public:
  explicit Accessories(Bus &wire): bus(wire) {}
  uint8_t knob=0, motor=0;
  unsigned errors=0, first=0, second=0, reads=0;
  bool pressed=false;
  void discover() {
    uint8_t b[4]{};
    if(!knob) for(uint8_t a : {0x3a,0x3b}) {
      if(sample(a,b)) {
        knob=a; position=pos(b); down=b[3]; break;
      }
    }
    // The FT6336U is always at 0x38. Do not treat its ACK as a Vibro.
    if(!motor) for(uint8_t a : {0x30,0x31,0x1d}) {
      if(read(a,b,1) && b[0]==0x70) { motor=a; break; }
    }
  }
  int turn() {
    pressed=false;
    if(!knob) return 0;
    uint8_t b[4]{};
    if(!sample(knob,b)) { ++errors; knob=0; return 0; }
    ++reads;
    int16_t d=int16_t(pos(b)-position);
    position=pos(b);
    pressed=b[3] && !down;
    down=b[3];
    return d>=-100 && d<=100 ? d : 0;
  }
  bool drive(int a,int b) {
    int power=a>b?a:b;
    if(!motor || power<0 || power>50) return false;
    const uint32_t payload[]={power?1000u:0u,power?65u:0u,uint32_t(power)};
    if(!send(motor,reinterpret_cast<const uint8_t*>(payload),power?12:8)) {
      ++errors; motor=0; return false;
    }
    if(b>a) ++second; else if(a) ++first;
    return true;
  }
  template<class Stream> void report(Stream &s) {
    s.printf("knob=%02x pos=%d motor=%02x reads=%u lub=%u dub=%u errors=%u\n",
             knob,position,motor,reads,first,second,errors);
  }
};
