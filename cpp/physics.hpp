#pragma once
#include <algorithm>
#include <cmath>
#include <array>
#include <cstddef>
namespace vd {
struct Profile {
 double mass=1900,power=220,zero=6.5,cda=.60,crr=.011,eff=.90,a=0,b=0,c=0; bool abc=false;
 bool valid() const {auto in=[](double x,double lo,double hi){return std::isfinite(x)&&x>=lo&&x<=hi;};if(!in(mass,500,6000)||!in(power,20,1500)||!in(zero,1.5,40)||!in(cda,.15,3)||!in(crr,.002,.04)||!in(eff,.5,1))return false;if(abc){if(!in(a,0,2000)||!in(b,-100,100)||!in(c,0,10))return false;for(int v=0;v<=80;++v)if(a+b*v+c*v*v<0)return false;if(c>0&&b<0){double v=std::clamp(-b/(2*c),0.,100.);if(a+b*v+c*v*v<0)return false;}if(a+b*100+c*10000<0)return false;}return true;}
 double road(double v) const{return abc?a+b*v+c*v*v:mass*9.80665*crr+.5*1.225*cda*v*v;}
 double reference() const{return std::clamp(100./3.6/zero*1.25,1.,12.);}
};
struct Result {double pedal=0,acc=0,grade=0,force=0,kw=0,braking=0,reference=0;};
// Speed-only subset of Android VirtualThrottle; no unverified IMU or pedal source.
struct Physics {
 double speed=0,at=0,slow=0,fused=0,pedal=0,peak=0,period=.1;bool seen=false;Result result{};
 void reset(){*this=Physics{};}
 void observe(double v,double t){if(!std::isfinite(v)||v<0||v>100||!std::isfinite(t))return;if(!seen){seen=true;speed=v;at=t;return;}double d=t-at;if(d>=.03&&d<=4){double q=std::clamp(d,.03,1.1);period+=(q-period)*(q>.35&&q>period?.85:.35);slow+=.65*(std::clamp((v-speed)/d,-10.,9.)-slow);speed=v;at=t;}else if(d>4){slow=0;period=.1;speed=v;at=t;}}
 Result step(const Profile& p,double v,double now,double dt,double grade=0,double fast=NAN){dt=std::clamp(dt,.001,.15);double age=std::max(0.,now-at);double stale=std::max(.7,period*1.12);double a=age>stale?slow*std::exp(-(age-stale)/.7):slow;double before=fused;bool imu=std::isfinite(fast);double target_a=imu?a+.60*std::clamp(fast-a,-3.5,3.5):a;fused+=(target_a-fused)*(1-std::exp(-dt/.12));double predicted=imu?fused+std::clamp((fused-before)/dt*.08,-.55,.55):fused;if(!std::isfinite(grade)||std::abs(grade)>.25)grade=0;double force=p.mass*predicted+p.road(v)+p.mass*9.80665*std::sin(std::atan(grade));double ref=p.reference();if(v>=3&&v<=28&&age<=.3&&a>ref*.85&&std::abs(grade)<.04)peak=std::max(peak,std::min(a,ref*1.45));ref=std::max(ref,peak);double maxforce=std::max(500.,std::min(p.mass*ref,p.power*1000*p.eff/std::max(v,1.)));double target=(v<.35&&std::abs(predicted)<.25)||force< -p.mass*.10?0:std::clamp(force/maxforce,0.,1.);pedal+=(target-pedal)*(1-std::exp(-dt/(target>pedal?.08:.15)));if(pedal<.001)pedal=0;return result={pedal,fused,grade,force,force*v/1000,std::clamp(-force/maxforce,0.,1.),ref};}
};
// Android GradeWindow port with fixed bounded storage. Distance is from validated HU GNSS.
struct GradeWindow {
 struct Point {double d,z,t;};std::array<Point,64> pts{};size_t n=0;double distance=0,filtered=0,at=0;bool ready=false;
 void reset(){*this=GradeWindow{};}
 void pop(){for(size_t i=1;i<n;i++)pts[i-1]=pts[i];--n;}
 void add(double d,double z,double t){if(!std::isfinite(d)||!std::isfinite(z)||!std::isfinite(t)||d<0||d>100||(n&&(t<=pts[n-1].t||t-pts[n-1].t>12))){reset();return;}if(n&&d<4)return;distance+=d;if(n==pts.size())pop();pts[n++]={distance,z,t};while(n>1&&(distance-pts[0].d>180||t-pts[0].t>45))pop();if(n<4||distance-pts[0].d<45)return;double x=0,y=0;for(size_t i=0;i<n;i++){x+=pts[i].d;y+=pts[i].z;}x/=n;y/=n;double den=0,num=0;for(size_t i=0;i<n;i++){double dx=pts[i].d-x;den+=dx*dx;num+=dx*(pts[i].z-y);}if(den<1)return;double r=num/den,err=0;for(size_t i=0;i<n;i++){double e=pts[i].z-y-r*(pts[i].d-x);err+=e*e;}if(std::abs(r)>.25||std::sqrt(err/n)>3.5)return;filtered=ready?.7*filtered+.3*r:r;ready=true;at=t;}
 double grade(double t)const{return ready&&t>=at&&t-at<=20?filtered:0;}
};
}
