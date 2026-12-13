#include "hu_imu.hpp"
#include "physics.hpp"
#include <cassert>
#include <cstdio>
int main(){vd::HuImu i;assert(std::isnan(i.forward(1,1,20,0)));assert(i.put(false,{2,0,9.8},1));assert(i.forward(1,1.1,20,1)==2);assert(std::isnan(i.forward(0,1.1,20,1)));assert(std::isnan(i.forward(1,1.3,20,1)));assert(std::isnan(i.forward(-1,1.1,20,2)));assert(std::isnan(i.forward(1,1.1,0,1)));assert(i.put(true,{0,0,1},1));assert(std::isnan(i.forward(1,1.1,20,1)));i.reset();assert(std::isnan(i.forward(1,1.1,20,1)));vd::Physics a,b;vd::Profile p;a.observe(10,1);b.observe(10,1);auto x=a.step(p,10,1.1,.01,0),y=b.step(p,10,1.1,.01,0,2);assert(y.acc>x.acc&&y.force>x.force);puts("PASS HU IMU: missing/stale/sign/turn/stationary gates and bounded physics fusion");}
