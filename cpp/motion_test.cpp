#include "motion.hpp"
#include <cassert>
#include <cstdio>
int main(){vd::MotionEstimate p;p.observe(20,1);p.observe(30,1.5);assert(p.estimate(1.5)>=22&&p.estimate(1.5)<=30);assert(p.estimate(1.57)>30);assert(p.estimate(1.75)<=35);assert(p.estimate(3)==30);p.observe_gps(35,1.6);assert(p.gps_assist(1.65));assert(p.estimate(1.65,true,true)>p.estimate(1.65,true,false));p.observe_gps(80,1.7);assert(!p.gps_assist(1.8));p.observe(0,2);assert(p.estimate(2.1)==0);p.reset();assert(!p.seen&&!p.gps_seen);std::puts("PASS bounded prediction, short ramp, GPS fusion/outlier and decay, stop and reset");}
