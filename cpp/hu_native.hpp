#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace vd {
// Receipt-time statistics, not vehicle timestamps. No history of locations or raw packets.
struct SensorMeter {
 uint64_t samples=0,invalid=0;double at=-1,period=0;
 void put(double t){++samples;if(at>=0&&t>at+.001){double d=t-at;period=d>10?0:period>0?.8*period+.2*d:d;}at=t;}
 void error(){++invalid;at=-1;period=0;}
 bool fresh(double t,double age)const{return at>=0&&t>=at&&t-at<=age;}
 long long age(double t)const{return at>=0&&t>=at?(long long)((t-at)*1000):-1;}
 double hz(double t)const{return period>0&&fresh(t,std::max(2.,period*3))?1/period:0;}
};
struct HuNative {
 std::array<SensorMeter,25> meter{};
 double pitch=0,roll=0,bearing=0,steering=0; bool pitch_ok=false,roll_ok=false,brake=false,steering_ok=false; unsigned wheels=0;
 std::array<double,4> wheel{}; int satellites=-1;
 struct Pair {std::array<double,3> a;double dv,t,pitch;bool pitched;};
 std::array<Pair,64> pairs{};size_t n=0,next=0;int axis=0;double bias=0,score=0,fit_at=-1,fit_pitch=0;bool fit_pitched=false;
 double speed=-1,speed_at=-1,last_pair_at=-1;
 void clear_fit(){n=next=0;axis=0;bias=score=0;fit_at=-1;fit_pitched=false;last_pair_at=-1;}
 void reset(){*this={};}
 void error(unsigned id){if(id>=meter.size())return;meter[id].error();if(id==2){pitch_ok=roll_ok=false;clear_fit();}if(id==3||id==19||id==20){clear_fit();speed=speed_at=-1;}if(id==7)brake=false;if(id==14){steering_ok=false;wheels=0;}if(id==21)satellites=-1;}
 bool pitch_fresh(double t)const{return pitch_ok&&meter[2].fresh(t,2.);}
 bool parking(double t,double kph)const{return meter[7].at>=0&&brake&&kph<.5&&meter[3].fresh(t,2.);}
 // Learn signed longitudinal axis + local constant offset from speed changes only.
 // Never infer gravity frame from an undocumented sensor orientation. Require real
 // acceleration AND deceleration, low residual, clear axis winner, short window.
 void observe(double v,double t,const std::array<double,3>& a,double at,bool turning){
  double dt=t-speed_at,dv=v-speed;double old=speed;speed=v;speed_at=t;
  if(at<=last_pair_at||old<0||dt<.08||dt>1.5||v<2||old<2||turning||at<0||t<at||t-at>.20)return;
  double d=dv/dt;if(std::abs(d)>7)return;
  bool p=pitch_fresh(t);if(n){auto &last=pairs[(next+pairs.size()-1)%pairs.size()];if(t-last.t>8||(p&&last.pitched&&std::abs(pitch-last.pitch)>2))clear_fit();}
  last_pair_at=at;pairs[next]={a,d,t,pitch,p};next=(next+1)%pairs.size();n=std::min(n+1,pairs.size());
  if(n<16)return;
  double y=0,lo=0,hi=0;std::array<double,3> x{};unsigned k=0;
  for(size_t i=0;i<n;++i){auto &q=pairs[i];if(t-q.t>25)continue;if(p&&q.pitched&&std::abs(pitch-q.pitch)>2)continue;++k;y+=q.dv;lo=std::min(lo,q.dv);hi=std::max(hi,q.dv);for(int j=0;j<3;++j)x[j]+=q.a[j];}
  if(k<16||lo>-.6||hi<.6)return;y/=k;for(double &z:x)z/=k;
  std::array<double,3> xx{},xy{};double yy=0;
  for(size_t i=0;i<n;++i){auto &q=pairs[i];if(t-q.t>25||(p&&q.pitched&&std::abs(pitch-q.pitch)>2))continue;double dy=q.dv-y;yy+=dy*dy;for(int j=0;j<3;++j){double dx=q.a[j]-x[j];xx[j]+=dx*dx;xy[j]+=dx*dy;}}
  if(yy/k<.35)return;
  int best=-1;double best_r=0,second=0;
  for(int j=0;j<3;++j){if(xx[j]<.01)continue;double r=std::abs(xy[j])/std::sqrt(xx[j]*yy);if(r>best_r){second=best_r;best_r=r;best=j;}else second=std::max(second,r);}
  if(best<0||best_r<.85||best_r-second<.15)return;
  double sign=xy[best]>0?1.:-1.;double slope=std::abs(xy[best])/yy;double offset=sign*x[best]-y;
  double residual=std::sqrt(std::max(0.,(xx[best]+yy-2*std::abs(xy[best]))/k));
  if(slope<.65||slope>1.35||residual>.75||std::abs(offset)>11)return;
  axis=(best+1)*int(sign);bias=offset;score=best_r;fit_at=t;fit_pitch=pitch;fit_pitched=p;
 }
 double forward(double t,double kph,double derivative,const std::array<double,3>& a,double at,bool turning)const{
  if(!axis||fit_at<0||t<fit_at||t-fit_at>20||at<0||t<at||t-at>.2||kph<7.2||turning||!meter[3].fresh(t,.7))return NAN;
  if(fit_pitched&&(!pitch_fresh(t)||std::abs(pitch-fit_pitch)>2))return NAN;
  double v=a[std::abs(axis)-1]*(axis<0?-1.:1.)-bias;
  return std::abs(v)<=9&&std::abs(v-derivative)<=2.0?v:NAN;
 }
 // Pitch is an optional explicitly configured grade source; orientation is not assumed.
 double grade(double t,int sign,double fallback,bool gps_ready)const{
  if(!sign||!pitch_fresh(t)||!roll_ok||std::abs(roll)>8||std::abs(pitch)>14)return fallback;
  double g=std::tan(pitch*3.141592653589793/180)*sign;
  if(std::abs(g)>.25||(gps_ready&&std::abs(g-fallback)>.035))return fallback;
  return gps_ready?.75*fallback+.25*g:g;
 }
};
}
