#include <cassert>
#include <cstdint>
static void delay(int) {}
#include "../firmware/HeartbeatUp/SparkPair.h"
#include "../firmware/HeartbeatUp/Beat.h"

struct WireSim {
  int addr=0, mask=0, pins=0xc6, writes=0;
  uint8_t da[64]={0xba};
  bool collision=false, missing=false;
  bool start(int a,bool,int hz) {
    assert(hz==100000);
    addr=a;
    if(a==0x38)assert(mask==1 && pins==0x84 && !collision);
    return true;
  }
  bool stop(){return true;}
  bool scanID(int a,int) { assert(a==0x38 && !mask); return collision || (pins&2); }
  bool read(uint8_t* b,size_t n,bool nack){
    assert(nack && n==1);
    if(addr==0x70)*b=mask;
    else {assert(addr==0x38); *b=missing?0:0x70;}
    return true;
  }
  bool write(const uint8_t* b,size_t n){
    if(addr==0x70) { assert(n==1); mask=*b; }
    else if(addr==0x44) {assert(b[0]==5 && n==2); pins=b[1];}
    else if(addr==0x4a) {assert(mask==128 && n==2); da[b[0]]=b[1];}
    else {assert(addr==0x38 && (n==8 || n==12)); ++writes;}
    return true;
  }
  bool readRegister(int a,int r,uint8_t* b,size_t,int){
    if(a==0x44)*b=r==5?pins:0xc7;
    else {assert(a==0x4a && mask==128); *b=da[r];}
    return true;
  }
};
int main(){
  WireSim w;
  SparkPair<WireSim> pair(w);
  assert(pair.detect() && !w.mask);
  w.collision=true;
  assert(!pair.begin() && pair.finish() && !w.writes && !w.mask && w.pins==0xc6);
  w.collision=false; w.missing=true;
  assert(!pair.begin() && pair.finish() && !w.writes && !w.mask && w.pins==0xc6);
  w.missing=false;
  assert(pair.begin());
  Beat beat;
  for(int t=0;t<10000;t+=20) {
    beat.tick(t);
    assert(pair.drive(beat.power(0),beat.power(1)));
    assert(!w.mask && w.da[35]<=30);
  }
  assert(pair.lub==12 && pair.dub==12 && w.writes);
  assert(!pair.drive(22,22));
  assert(pair.drive(40,0) && w.da[35]==25);
  w.da[6]=2;
  assert(!pair.drive(40,0));
  assert(pair.finish() && !w.mask && w.pins==0xc6 && !w.da[35] && !w.da[34] && !w.da[10]);
}
