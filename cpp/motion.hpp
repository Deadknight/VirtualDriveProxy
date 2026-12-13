#pragma once
#include <algorithm>
#include <cmath>
namespace vd {
// A bounded, timestamp-driven speed trajectory. Correct measurement errors
// gradually from the previous *predicted* speed, not the previous raw ramp.
struct MotionEstimate {
 bool seen=false,gps_seen=false; double raw=0,at=0,slope=0,from=0,start=0,gps=0,gps_at=0;
 double period=.1, correction=.09, sample_v=0,sample_at=0;
 double gps_from=0,gps_target=0,gps_start=0;
 void reset(){*this={};}
 static double smooth(double x){x=std::clamp(x,0.,1.);return x*x*(3.-2.*x);}
 double horizon()const{return std::clamp(period*1.15,.25,1.15);}
 double stale_start()const{return std::max(.7,period*1.12);}
 double stale_fade(double age)const{return 1.-smooth((age-stale_start())/.5);}
 double predicted_delta(double age)const{
  const double h=horizon();
  if(period<=.35)return std::clamp(slope*3.6*std::min(age,h),-5.,5.);
  // Smoothly taper extrapolation velocity after the expected next sample.
  const double tail=.18, x=std::clamp((age-h)/tail,0.,1.);
  const double dt=std::min(age,h)+tail*(x-.5*x*x);
  const double cap=7.5, d=slope*3.6*dt, a=std::abs(d), knee=cap*.65;
  return std::copysign(a<=knee?a:knee+(cap-knee)*(1.-std::exp(-(a-knee)/(cap-knee))),d);
 }
 double bound(double v)const{return std::clamp(v,std::max(0.,raw-8.),std::min(360.,raw+8.));}
 double base(double t,bool predict=true)const{
  if(!seen)return raw;
  const double age=std::max(0.,t-at);
  double v=raw+(from-raw)*(1.-smooth((t-start)/correction));
  if(predict&&raw>=.5)v+=predicted_delta(age);
  if(age>stale_start())v=raw+(v-raw)*(period<=.35?std::clamp(1.-(age-.7)/.5,0.,1.):stale_fade(age));
  return bound(v);
 }
 void observe(double v,double t){
  if(!std::isfinite(v)||!std::isfinite(t)||v<0||v>360)return;
  if(!seen||t<at||t-at>=2.){
   seen=true;raw=from=sample_v=v;at=start=sample_at=t;slope=0;period=.1;correction=.09;
   gps_seen=false;gps_from=gps_target=0;return;
  }
  const double previous=base(t);const double d=t-sample_at;
  if(d>=.03){
   const double measured_period=std::clamp(d,.03,1.1);
   // Learn a slower source immediately, but reject a single short burst.
   period+=(measured_period-period)*(measured_period>.35&&measured_period>period?.85:.35);
   const double measured=std::clamp((v-sample_v)/3.6/d,-8.,6.);
   slope+=(measured-slope)*(1.-std::exp(-d/.10));sample_v=v;sample_at=t;
  }
  // Coalesced duplicate packets need not restart
  // an in-flight correction or cause division by a near-zero timestamp interval.
  if(d<.03&&v==raw)return;
  from=previous;raw=v;at=start=t;
  correction=raw<.5?.040:std::clamp(period*.9,.055,period>.35?.65:.32);
  if(raw<.5){slope=0;gps_seen=false;gps_from=gps_target=0;}
 }
 double gps_offset(double t)const{
  if(!gps_seen||t<gps_start)return 0.;
  const double age=std::max(0.,t-gps_at);
  const double v=gps_from+(gps_target-gps_from)*smooth((t-gps_start)/.15);
  return v*(1.-smooth((age-.55)/.95));
 }
 void observe_gps(double v,double t){
  if(!std::isfinite(v)||!std::isfinite(t)||v<0||v>360)return;
  const double old=gps_offset(t);
  gps_seen=true;gps=v;gps_at=gps_start=t;gps_from=old;
  gps_target=seen&&raw>=.5&&t>=at&&t-at<=stale_start()&&std::abs(v-raw)<=8.
    ? .65*std::clamp(v-base(t),-4.,4.):0.;
 }
 bool gps_assist(double t)const{return seen&&raw>=.5&&gps_seen&&t>=gps_at&&t-gps_at<=1.5&&std::abs(gps-raw)<=8.&&t-at<=stale_start();}
 double estimate(double t,bool predict=true,bool fusion=true)const{
  double v=base(t,predict);
  if(fusion&&raw>=.5){double age=std::max(0.,t-at);v+=gps_offset(t)*stale_fade(age);}
  return bound(v);
 }
};
}
