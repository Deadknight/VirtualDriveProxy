#include "motion.hpp"
#include <cassert>
#include <cstdio>
#include <algorithm>
#include <cmath>
int main(){
 for(double hz:{1.,2.,5.,10.,20.}){
  vd::MotionEstimate p; double max_jump=0,max_error=0,backstep=0,last=20;int stride=int(100/hz);
  for(int i=0;i<=800;++i){double t=1+i*.01,truth=20+7.2*i*.01;
   if(i%stride==0){double before=p.estimate(t,true,false);p.observe(truth,t);if(i)max_jump=std::max(max_jump,std::abs(p.estimate(t,true,false)-before));}
   double out=p.estimate(t,true,false);if(i>(hz==1.?200:100)){max_error=std::max(max_error,std::abs(out-truth));backstep=std::max(backstep,last-out);}last=out;
  }
  assert(max_jump<.00001&&backstep<.02&&max_error<(hz==1.?3.:hz==2.?2.:.2));
  std::printf("PASS %.0f Hz continuous acceleration: jump %.5f kph, reverse step %.5f, steady error %.3f\n",hz,max_jump,backstep,max_error);
 }
 for(double hz:{1.,2.,5.,10.}){
  vd::MotionEstimate p;double last=80,max_up=0;int stride=int(100/hz);
  for(int i=0;i<=800;++i){double t=1+i*.01,v=80-7.2*i*.01;if(i%stride==0)p.observe(v,t);double out=p.estimate(t,true,false);if(i>(hz==1.?200:100))max_up=std::max(max_up,out-last);last=out;}
  assert(max_up<.02);std::printf("PASS %.0f Hz continuous braking\n",hz);
 }
 vd::MotionEstimate p;p.observe(20,1);p.observe(30,1.5);assert(p.estimate(1.5)>=22&&p.estimate(1.5)<=30);assert(p.estimate(1.95)>30);assert(p.estimate(1.95)<=37.5);assert(p.estimate(3)==30);
 p.observe_gps(35,1.6);assert(p.gps_assist(1.65));assert(p.estimate(1.65,true,true)>p.estimate(1.65,true,false));double pre=p.estimate(1.7);p.observe_gps(80,1.7);assert(!p.gps_assist(1.8));assert(std::abs(p.estimate(1.7)-pre)<1e-6);assert(std::abs(p.estimate(1.86,true,true)-p.estimate(1.86,true,false))<1e-6);
 p.observe(0,2);assert(p.estimate(2.1)==0);p.observe(50,5);assert(p.estimate(5)==50);p.reset();assert(!p.seen&&!p.gps_seen);
 p.observe(30,10);p.observe(31,10.2);double before=p.estimate(10.201);p.observe(31,10.201);assert(std::abs(before-p.estimate(10.201))<1e-8);assert(std::isfinite(p.estimate(10.21)));p.observe(NAN,10.3);assert(p.raw==31);
 vd::MotionEstimate slow;slow.observe(20,0);slow.observe(23.6,1);slow.observe(27.2,2);assert(slow.estimate(2.9)>slow.estimate(2.6));assert(slow.estimate(3.8)==27.2);assert(slow.estimate(2.9)<=35.2);
 std::puts("PASS GPS correction continuity, outlier fade, stale decay, stop, gap reset, duplicate and invalid sample");
}
