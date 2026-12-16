#include "../firmware/HeartbeatUp/Power.h"
#include <cassert>
int main(){
 Battery p;
 p.update(3600,96,true); assert(p.mw()==346 && p.minutes==-1);
 for(int i=0;i<9;i++)p.update(3700,-100,false);
 assert(p.minutes==-1);
 p.update(3700,-100,false);assert(p.minutes==75 && p.percent==50);
 for(int i=0;i<20;i++)p.update(3700,-150,false);
 assert(p.minutes==50 && p.mw()==555);
 p.update(3700,-40,true);assert(p.samples==0 && p.minutes==-1);
 p.update(0,-40,false);assert(p.percent==-1 && p.minutes==-1);
}
