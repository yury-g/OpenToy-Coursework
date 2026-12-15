#pragma once
#include <stdint.h>
#include <stddef.h>
#include <initializer_list>
template<class Bus>

// Single-owner bus. Leave the switch closed between transactions, especially
// before M5.update() polls the internal touch controller.
class Accessories {
  static constexpr unsigned hz=100000;
  struct Node { uint8_t port, addr; int16_t pos; };
  Node k[3]{}, v[2]{};
  Bus &bus;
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
  bool mask(uint8_t m) {
    uint8_t check=0xff;
    return send(hub,&m,1) && read(hub,&check,1) && check==m;
  }
  static int16_t pos(const uint8_t *data) {
    return int16_t(data[1] | uint16_t(data[2])<<8);
  }
  bool lose() {
    if(hub) mask(0);
    hub=knobs=motors=0;
    ++errors;
    return false;
  }
public:
  explicit Accessories(Bus &wire): bus(wire) {}
  uint8_t hub=0, knobs=0, motors=0;
  unsigned errors=0, commands[2]={}, reads=0;
  bool discover() {
    hub=knobs=motors=0;
    uint8_t status=0;
    for(int a=0x70;a<=0x77;a++) {
      if(read(a,&status,1)) {
        if(hub) { hub=0; return false; }
        hub=a;
      }
    }
    if(!hub) return false;
    if(!mask(0)) return lose();
    for(int p=0;p<8;p++) {
      if(!mask(1<<p)) return lose();
      uint8_t buf[4]{};
      for(uint8_t a : {0x3a,0x3b}) {
        if(knobs<3 && read(a,buf,4) && (buf[0]==0x74 || buf[0]==0x76) && buf[3]<=1)
          k[knobs++]={uint8_t(p),a,pos(buf)};
      }
      // Never send actuator commands to 0x38. It belongs to the Nesso
      // touchscreen even when the TCA9548A selects just one channel.
      for(uint8_t a : {0x30,0x31,0x1d}) {
        if(motors<2 && read(a,buf,1) && buf[0]==0x70)
          v[motors++]={uint8_t(p),a,0};
      }
      if(!mask(0)) return lose();
    }
    return true;
  }
  int turn(int i) {
    if(i>=knobs) return 0;
    auto &node=k[i];
    uint8_t b[4]{};
    bool ok=mask(1<<node.port) && read(node.addr,b,4);
    if(!mask(0) || !ok || (b[0]!=0x74 && b[0]!=0x76) || b[3]>1) {
      lose(); return 0;
    }
    ++reads;
    int16_t d=int16_t(pos(b)-node.pos);
    node.pos=pos(b);
    return d>=-100 && d<=100 ? d : 0;
  }
  bool drive(int i,int power) {
    if(i>=motors || power<0 || power>50) return false;
    auto &node=v[i];
    // Little-endian 32-bit frequency, duration and power. Each burst
    // expires even if the board resets or the cable comes loose.
    const uint32_t payload[]={power?1000u:0u,power?65u:0u,uint32_t(power)};
    bool ok=mask(1<<node.port) &&
            send(node.addr,reinterpret_cast<const uint8_t*>(payload),power?12:8);
    if(!mask(0) || !ok) return lose();
    if(power) ++commands[i];
    return true;
  }
  template<class Stream> void report(Stream &Serial) {
    Serial.printf("hub=%02x knobs=%u motors=%u reads=%u A=%u B=%u errors=%u",hub,knobs,motors,reads,commands[0],commands[1],errors);
    for(int i=0;i<knobs;i++) Serial.printf(" k%d=p%d/%02x/%d",i+1,k[i].port,k[i].addr,k[i].pos);
    for(int i=0;i<motors;i++) Serial.printf(" m%d=p%d/%02x",i+1,v[i].port,v[i].addr);
    Serial.println();
  }
};
