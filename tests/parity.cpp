#include "physics.hpp"
#include <cstdio>
int main(){vd::Physics t;vd::Profile v;for(int i=0;i<=200;i++){double ms=i*10.;double speed=ms<1000?10:12;if(i==0||i==100)t.observe(speed,ms/1000);auto r=t.step(v,speed,ms/1000,.01,.04);if(i%10==0)printf("%d,%.12f,%.12f,%.12f,%.12f,%.12f,%.12f\n",i*10,r.pedal,r.acc,r.force,r.kw,r.braking,r.reference);}}
