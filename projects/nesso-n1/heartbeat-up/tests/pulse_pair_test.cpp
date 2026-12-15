#include "../firmware/HeartbeatUp/Beat.h"
#include <cassert>

// A single motor must return to zero between the lub and dub even when
// tuning to maximum fade. Sweep timing offsets at the 25 fps screen rate.
int main() {
  for (int bpm=40;bpm<=160;bpm+=2) {
    for (int fade=40;fade<=500;fade+=20) {
      for (int offset=0;offset<40;offset+=5) {
        Beat b;
        b.bpm=bpm;
        b.fade=fade;
        b.tick(0);
        int hits=0;
        bool active=false;
        for(int t=offset;t<b.periodMs()-1;t+=40) {
          b.tick(t);
          const int a=b.power(0), d=b.power(1);
          assert(!(a && d));
          if((a || d) && !active) ++hits;
          active=a || d;
        }
        assert(hits==2 && !active);
      }
    }
  }
}
