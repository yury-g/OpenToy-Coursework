#pragma once
#include <stdint.h>

// The gauge on the test unit reports a 3000 mAh design capacity for a
// nominal 250 mAh cell. Never present its raw time-to-empty as runtime.
struct Battery {
  int mv=0, ma=0, percent=-1, minutes=-1, samples=0;
  bool external=false;
  int window[20]={}, cursor=0, sum=0;
  int mw() const { return (mv * (ma<0 ? -ma : ma) + 500) / 1000; }
  void reset() { cursor=sum=samples=0; minutes=-1; }
  void update(int voltage, int current, bool plugged) {
    mv=voltage; ma=current; external=plugged;
    if (mv<2700 || mv>4500 || ma < -1500 || ma>1500) {
      percent=-1; reset(); return;
    }
    // Same coarse voltage scale as the M5Unified Nesso battery indicator.
    percent = mv<3300 ? 0 : mv>=4100 ? 100 : (mv-3300)/8;
    if (external || ma>=-3) { reset(); return; }
    if (samples==20) sum-=window[cursor]; else ++samples;
    sum+=window[cursor]=-ma;
    cursor=(cursor+1)%20;
    if (samples>=10) minutes=(250 * percent * 60 * samples)/(100 * sum);
  }
};
