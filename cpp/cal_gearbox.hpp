#pragma once
#include <algorithm>
#include <cmath>
namespace vd {
// CAL VirtualGearbox decision/shift model. Speed, load and acceleration come from the local estimator.
// Legacy WASM remains default; profile ratios and shift duration are explicitly configured.
struct CalGearbox {
 bool seen=false; double left=0,cooldown=0,from=0;int direction=0;
 void reset(){*this={};}
 template<class Wheel> void step(double speed,double raw,double load,double accel,double idle,double redline,int count,int mode,int actual,int& gear,double& rpm,double duration,double dt,Wheel wheel){
  dt=std::clamp(dt,.001,.15);gear=std::clamp(gear,1,count);bool park=actual==101&&raw<3.,neutral=actual==0,reverse=actual==102;
  if(!seen){seen=true;gear=1;double cruise=idle+(redline-idle)*.40;while(gear<count&&wheel(gear)>cruise)++gear;rpm=std::clamp(wheel(gear),idle,redline);cooldown=.25;}
  cooldown=std::max(0.,cooldown-dt);left=std::max(0.,left-dt);
  if(park||neutral||reverse){gear=1;left=0;direction=0;load=0;}
  double up=idle+(redline-idle)*(mode==0?.34+.27*load:mode==1?.44+.32*load:mode==4?.82+.17*load:.61+.36*load);
  double down=idle+(redline-idle)*(mode==4?.39+.15*load:mode==2?.22+.15*load:.12+.12*load);
  int next=gear;bool real=actual>=1&&actual<=count&&mode!=3;
  if(!park&&!neutral&&!reverse){if(real)next=actual;else if(left<=0&&cooldown<=0&&mode!=3){double w=wheel(gear);
    if(speed<2)next=1;else if(gear<count&&w>up)next=gear+1;
    else if(gear>1&&(w<down||(load>.72&&w<redline*.55)||(accel< -2.&&mode==2&&w<redline*.42))){int candidate=load>.82&&gear>2&&wheel(gear-2)<redline*.83?gear-2:gear-1;if(wheel(candidate)<std::min(redline*.87,up*.93))next=candidate;}}}
  if(next!=gear)shift(next,gear,rpm,duration);
  double slip=std::clamp(1-speed/15.,0.,1.)*load*(redline-idle)*.17;
  double target=park||neutral?idle:std::clamp(wheel(gear)+slip,idle,redline),f=fraction(duration);
  double rev=left>0?target+(from-target)*f+(direction<0?std::sin(3.141592653589793*f)*redline*.045:0):target;
  rpm+=(std::clamp(rev,idle,redline)-rpm)*std::min(1.,dt*(left>0?16:22));if(left<=0)direction=0;
 }
 void shift(int next,int& gear,double rpm,double duration){from=rpm;direction=next>gear?1:-1;gear=next;left=duration;cooldown=duration+.60;}
 double fraction(double duration)const{return std::clamp(left/duration,0.,1.);}
 double load_gain(double duration)const{return direction>0?1-.8*std::sin(3.141592653589793*fraction(duration)):1.;}
};
}
