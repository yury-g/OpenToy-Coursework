#include "../firmware/HeartbeatUp/Accessories.h"
#include <cassert>
#include <cstring>
struct Sim {
  int addr=0, speed=0, level=-1;
  bool removed=false, click=false;
  bool start(int a,bool reading,int hz) {
    assert(hz==100000 && a!=0x38);
    addr=a;
    return !removed && (a==0x30 || (a==0x3a && reading));
  }
  bool read(uint8_t* b, size_t n, bool nack) {
    assert(nack);
    if(addr==0x30) { *b=0x70; return true; }
    assert(n==4);
    b[0]=0x74; b[1]=speed; b[2]=speed>>8; b[3]=click;
    return true;
  }
  bool write(const uint8_t* b,size_t n) {
    assert(addr==0x30);
    uint32_t fields[3]={}; assert(n==8 || n==12);
    memcpy(fields,b,n);
    if(n==12) assert(fields[0]==1000 && fields[1]==65 && fields[2]<=50);
    else assert(!fields[0]&&!fields[1]);
    level=fields[2]; return true;
  }
  bool stop() { return true; }
};
int main(){
  Sim s;
  Accessories<Sim> bus(s);bus.discover();
  assert(bus.knob==0x3a && bus.motor==0x30);
  s.speed=2; assert(bus.turn()==2);
  s.speed=-1; assert(bus.turn()==-3);
  s.click=true;bus.turn();assert(bus.pressed);bus.turn();assert(!bus.pressed);
  assert(bus.drive(38,0) && s.level==38 && bus.drive(20,32) && s.level==32);
  assert(!bus.drive(51,0) && bus.drive(0,0) && !s.level);
  s.removed=true; assert(!bus.turn() && !bus.knob && !bus.drive(38,0) && !bus.motor);
}
