#pragma once
#include <algorithm>
#include <cmath>
namespace vd {
struct MotionEstimate {
 bool seen=false,gps_seen=false; double raw=0,at=0,slope=0,from=0,start=0,gps=0,gps_at=0;
 void reset(){*this={};}
 double ramp(double t)const{return from+(raw-from)*std::clamp((t-start)/(raw<.5?.040:.065),0.,1.);}
 void observe(double v,double t){if(!seen||t<at){seen=true;raw=from=v;at=start=t;slope=0;return;}double d=t-at;double old=ramp(t);slope=d>=.03&&d<=2?std::clamp((v-raw)/3.6/d,-8.,6.):0;from=old;raw=v;at=start=t;}
 void observe_gps(double v,double t){if(std::isfinite(v)&&v>=0&&v<=360){gps_seen=true;gps=v;gps_at=t;}}
 bool gps_assist(double t)const{return gps_seen&&gps_at>at&&t>=gps_at&&t-gps_at<=1.5&&std::abs(gps-raw)<=8.;}
 double estimate(double t,bool predict=true,bool fusion=true)const{if(!seen)return raw;double age=std::max(0.,t-at),v=ramp(t);if(predict&&raw>=.5)v+=std::clamp(slope*3.6*std::min(age,.25),-5.,5.);if(fusion&&gps_assist(t))v+=std::clamp(gps-v,-4.,4.)*.65;if(age>.7)v=raw+(v-raw)*std::clamp(1-(age-.7)/.5,0.,1.);return std::clamp(v,std::max(0.,raw-8.),std::min(360.,raw+8.));}
};
}
