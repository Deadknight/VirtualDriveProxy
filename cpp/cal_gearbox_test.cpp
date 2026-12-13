#include "cal_gearbox.hpp"
#include <cassert>
#include <cstdio>
#include <array>
int main(){vd::CalGearbox g;int gear=1;double rpm=850,kph=0;std::array<double,6> ratios{3.8,2.2,1.52,1.16,.91,.74};auto wheel=[&](int n){return kph/3.6/(3.141592653589793*.69)*60*ratios[n-1]*3.46;};auto tick=[&](double load,double a,int mode,int actual){g.step(kph,kph,load,a,850,6500,6,mode,actual,gear,rpm,.28,.01,wheel);assert(gear>=1&&gear<=6&&rpm>=850&&rpm<=6500);};
 for(int i=0;i<100;i++)tick(0,0,2,101);assert(gear==1&&rpm==850);bool shifted=false;for(int i=0;i<1800;i++){kph=i*.10;tick(.6,2.78,2,-1);shifted|=g.direction>0;}assert(shifted&&gear>1);int old=gear;for(int i=0;i<100;i++)tick(.3,0,2,2);assert(gear==2);kph=0;for(int i=0;i<100;i++)tick(0,0,2,101);assert(gear==1&&rpm<860);g.reset();kph=60;tick(.3,0,2,-1);g.shift(gear>1?gear-1:2,gear,rpm,.28);assert(g.left==.28&&g.cooldown>.6);puts("PASS CAL gearbox: park, shifts, real gear, reset, rev-match state");}
