#include "../firmware/HeartbeatUp/Accessories.h"
#include <cassert>
#include <cstring>

struct Sim {
  int addr=0, mask=0, writes=0, speed=0;
  bool removed=false;
  bool start(int a,bool reading,int hz) {
    assert(hz==100000);
    addr=a;
    assert(a!=0x38);
    if(a==0x70) return true;
    if(a==0x3a && reading && !removed) return (mask & 0x45)!=0;
    return a==0x30 && (mask==8 || mask==128);
  }
  bool read(uint8_t* b, size_t n, bool nack) {
    assert(nack);
    if(addr==0x70) { *b=mask; return true; }
    if(addr==0x30) { *b=0x70; return true; }
    assert(n==4);
    b[0]=0x74; b[1]=speed; b[2]=speed>>8; b[3]=0;
    return true;
  }
  bool write(const uint8_t* b,size_t n) {
    if(addr==0x70) { mask=*b; assert(!(mask&(mask-1))); return true; }
    assert(addr==0x30 && (mask==8 || mask==128));
    uint32_t fields[3]={}; assert(n==8 || n==12);
    memcpy(fields,b,n);
    if(n==12) assert(fields[0]==1000 && fields[1]==65 && fields[2]<=50);
    else assert(!fields[0]&&!fields[1]);
    ++writes; return true;
  }
  bool stop() { return true; }
};
int main(){
  Sim s;
  Accessories<Sim> bus(s);
  assert(bus.discover() && bus.knobs==3 && bus.motors==2 && s.mask==0);
  s.speed=2; assert(bus.turn(0)==2 && !s.mask);
  s.speed=-1; assert(bus.turn(0)==-3 && bus.turn(1)==-1);
  assert(bus.drive(0,38) && bus.drive(1,32) && !s.mask && bus.drive(1,0));
  assert(!bus.drive(0,51) && s.writes==3);
  s.removed=true; assert(!bus.turn(2) && !s.mask && !bus.hub && !bus.drive(0,38));
}
