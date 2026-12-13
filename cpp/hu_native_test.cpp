#include "hu_native.hpp"
#include <cassert>
#include <cstdio>
int main(){
 vd::HuNative h;double t=1,v=12;h.observe(v,t,{0,0,0},t,false);
 for(int i=0;i<50;++i){t+=.2;double a=i%10<5?1.8:-1.4;v+=a*.2;h.meter[3].put(t);h.observe(v,t,{.12*(i%3),-a-2.,9.6+.09*(i%4)},t,false);}
 assert(h.axis==-2&&h.score>.99&&std::abs(h.bias-2)<1e-5);assert(std::abs(h.forward(t,v*3.6,-1.4,{0,-.6,9.7},t,false)+1.4)<1e-5);
 assert(std::isnan(h.forward(t+.21,v*3.6,-1.4,{0,-.6,9.7},t,false)));assert(std::isnan(h.forward(t,v*3.6,-1.4,{0,-.6,9.7},t,true)));assert(std::isnan(h.forward(t,v*3.6,5,{0,-.6,9.7},t,false)));
 h.error(19);assert(!h.axis&&h.n==0);
 h.reset();t=1;v=12;h.observe(v,t,{0,0,0},t,false);
 for(int i=0;i<50;++i){t+=.2;double a=i%10<5?1.8:-1.4;v+=a*.2;h.meter[3].put(t);h.observe(v,t,{a,a,0},t,false);}assert(!h.axis); // ambiguous axis
 h.reset();t=1;v=12;h.observe(v,t,{0,0,0},t,false);for(int i=0;i<40;i++){t+=.2;v+=.2;h.observe(v,t,{1,0,0},t,false);}assert(!h.axis); // no excitation
 h.pitch=5;h.roll=0;h.pitch_ok=h.roll_ok=true;h.meter[2].put(t);assert(std::abs(h.grade(t,1,0,false)-.08749)<.001);assert(h.grade(t,0,0,false)==0);assert(h.grade(t,1,-.05,true)==-.05);assert(h.grade(t+3,1,0,false)==0);
 h.brake=true;h.meter[7].put(t);h.meter[3].put(t);assert(h.parking(t,0));assert(!h.parking(t,20));assert(!h.parking(t+3,0));h.error(7);assert(!h.parking(t,0));
 vd::SensorMeter m;m.put(1);m.put(1);m.put(1.2);assert(m.samples==3&&std::abs(m.hz(1.2)-5)<.001);assert(m.hz(4)==0);m.error();assert(m.age(4)==-1&&m.invalid==1);
 puts("PASS HU auto axis/sign, constant-offset removal, ambiguous/no-excitation rejection, stale/turn/conflict fallback, pitch, parking, cadence");
}
