#include "core.hpp"
#include "physics.hpp"
#include "motion.hpp"
#include "cal_gearbox.hpp"
#include "hu_imu.hpp"
#include "hu_native.hpp"
#include <revforge.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <span>
#include <string>
#include <vector>
using Bytes=std::span<const uint8_t>;
using Clock=std::chrono::steady_clock;
#ifdef VD_TEST_CLOCK
static Clock::duration test_offset{};
extern "C" void vd_test_advance_ms(long long ms){test_offset+=std::chrono::milliseconds(ms);}
#endif
static auto now(){
#ifdef VD_TEST_CLOCK
 return Clock::now()+test_offset;
#else
 return Clock::now();
#endif
}
static double secs(){return std::chrono::duration<double>(now().time_since_epoch()).count();}
static bool var(Bytes b,size_t& i,uint64_t& v){v=0;for(unsigned s=0;s<64;s+=7){if(i>=b.size())return false;uint8_t x=b[i++];if(s==63 && (x&0xfe))return false;v|=uint64_t(x&127)<<s;if(!(x&128))return true;}return false;}
struct Field {unsigned n=0,wire=0;uint64_t v=0;Bytes b{};};
static bool fields(Bytes b,std::vector<Field>& out){size_t i=0;while(i<b.size()){if(out.size()>=4096)return false;uint64_t k=0;if(!var(b,i,k)||!(k>>3)||k>>3>0x1fffffff)return false;Field f{unsigned(k>>3),unsigned(k&7)};uint64_t n=0;switch(f.wire){case 0:if(!var(b,i,f.v))return false;break;case 1:n=8;break;case 2:if(!var(b,i,n))return false;break;case 5:n=4;break;default:return false;}if(f.wire!=0){if(n>b.size()-i)return false;f.b=b.subspan(i,size_t(n));i+=size_t(n);}out.push_back(f);}return true;}
static uint64_t scalar(const std::vector<Field>& f,unsigned n,uint64_t def=0){for(auto& x:f)if(x.n==n&&x.wire==0)return x.v;return def;}
static bool signed32(uint64_t v,int32_t& out){if(v==UINT64_MAX){out=-1;return true;}if(v>UINT32_MAX&&v<0xffffffff80000000ULL)return false;out=int32_t(v);return true;}
static bool read_i32(const std::vector<Field>& f,unsigned n,int32_t& out){for(auto& x:f)if(x.n==n&&x.wire==0)return signed32(x.v,out);return false;}
struct RfDel{void operator()(revforge_sound* p)const{if(p)revforge_sound_destroy(p);}};
struct AudioStats {
 uint64_t rendered=0, unchanged=0, changed_samples=0, invalid=0;
 double source_peak=0, source_rms=0, delta_peak=0, delta_rms=0, music_rms=0,motor_rms=0,output_rms=0; uint64_t clipped=0;
};
struct State {
 AudioStats audio; bool tone=false; double tone_phase=0;
 std::string preset="v8_cross_plane", engine_json; int listener=0,volume=80,music=100,coast=12,throttle_test=35,test_kph=36,duration=60; bool combustion=true,test_enabled=false,synthetic=false; double music_smooth=1,redline=6000,boost=0; int configured_rpm=0,configured_gear=0; bool configured_manual=false;
 std::array<int,10> component_gain{100,100,50,100,0,0,15,0,100,0}; unsigned mask=335; // exhaust, bay, intake, body, hiss, turbo
 bool production=false,auto_start=true,paused=false,blocked=false,faulted=false,profile_ok=true,normalize=true; int production_music=100,production_gain=40; double normalizer=1; uint64_t failures=0; std::array<uint8_t,16384> scratch{};
 int overboost=100,stereo_width=65,duck_percent=20,background_mix=100,engine_pos=0,exhaust_pos=2,spatial_listener=2,cabin_reflections=35,bass_focus=80; bool spatial_enabled=false; bool stereo_enabled=false,duck_enabled=true,ducked=false;
 std::array<double,336> stereo_delay{}; size_t stereo_pos=0; std::array<double,912> spatial_delay{}; size_t spatial_pos=0; double low=0,spatial_blend=0,placement_smooth=0,reflection_smooth=0,bass_smooth=0,mix_smooth=1,spread_smooth=1; double boost_smooth=1,width_smooth=0,duck_smooth=1;
 void reset_output(){stereo_delay.fill(0);stereo_pos=0;spatial_delay.fill(0);spatial_pos=0;low=spatial_blend=placement_smooth=reflection_smooth=bass_smooth=0;mix_smooth=1.;spread_smooth=1.;boost_smooth=1;width_smooth=0;duck_smooth=ducked?duck_percent/100.:1.;}
 double effective_load=0; double idle=850,wheel_radius=.33,final_drive=3.55; int up_percent=85,down_rpm=1450; std::array<double,10> ratios{3.5,2.2,1.55,1.19,.94,.78}; int ratio_count=6; vd::MotionEstimate motion; bool interpolate=true,gps_fusion=true;
 double drive_speed()const{return synthetic?double(test_kph):interpolate?motion.estimate(secs(),true,gps_fusion):kph;}
 void apply_mix(){if(!motor)return;std::array<float,10> gates{};for(unsigned i=0;i<10;++i)gates[i]=(mask&(1u<<i))?component_gain[i]/100.f:0.f;revforge_sound_set_virtualdrive_mix(motor.get(),gates.data());revforge_sound_set_listener(motor.get(),listener);revforge_sound_set_volume(motor.get(),volume/100.f);}


 vd::HuImu hu_imu; vd::HuNative native; int imu_axis=0,pitch_sign=0; bool parking_assist=false; bool imu_used=false; vd::CalGearbox cal_gear; bool cal_parity=false; int drive_mode=2; double shift_duration=.28;
 vd::Profile profile; vd::Physics physics; vd::GradeWindow grades; bool advanced=false,got_location=false; double lat=0,lon=0,loc_at=0;
 void location(const std::vector<Field>& ss){auto gs=scalar(ss,6,UINT64_MAX),ga=scalar(ss,4,UINT64_MAX);if(gs<=100000&&ga>0&&ga<=20000)motion.observe_gps(gs*.0036,secs());else motion.gps_seen=false;auto a=scalar(ss,2,UINT64_MAX),b=scalar(ss,3,UINT64_MAX),z=scalar(ss,5,UINT64_MAX),accuracy=scalar(ss,4,UINT64_MAX);if(a==UINT64_MAX||b==UINT64_MAX||z==UINT64_MAX||accuracy==0||accuracy>20000){grades.reset();got_location=false;return;}double la=int32_t(a)/1e7,lo=int32_t(b)/1e7,alt=int32_t(z)/100.,t=secs();if(std::abs(la)>90||std::abs(lo)>180||alt< -500||alt>9000){grades.reset();got_location=false;return;}double dist=0;if(got_location){constexpr double r=3.141592653589793/180;double x=(la-lat)*r,y=(lo-lon)*r;double h=std::pow(std::sin(x/2),2)+std::cos(lat*r)*std::cos(la*r)*std::pow(std::sin(y/2),2);dist=6371000*2*std::asin(std::sqrt(std::clamp(h,0.,1.)));if(t-loc_at>12||dist>100){grades.reset();got_location=false;dist=0;}else if(dist<4)return;}grades.add(dist,alt,t);lat=la;lon=lo;loc_at=t;got_location=true;}
 bool bench=false,armed=false,setup=false,started=false,focus=false,discovery_valid=false; int gain=18,media=-1,sensor=-1; unsigned rate=0,ch=0; std::array<bool,256> protected_ch{},phone_ch{}; bool voice_active=false,call_active=false; Clock::time_point block_until{},arm_until{},speed_at{},hold_until{}; double kph=0,prev_kph=0,load=.12,acc=0,rpm=850,ts=0,gain_smooth=0; int gear=1; bool manual=false; int gear_source=0,rpm_source=0,real_gear=-1; double real_rpm=-1; Clock::time_point gear_at{},rpm_at{},shift_at{}; bool got_speed=false; uint64_t pts=0,observed=0,mixed=0,skipped=0; bool got_pts=false; const char* reason="not armed"; std::unique_ptr<revforge_sound,RfDel> motor; std::array<float,480> mono{},lowbuf{}; unsigned render_div=1,up_pos=0; float up_prev=0,up_cur=0;
 void stop(const char* why){cal_gear.reset();reset_output();armed=false;tone=false;synthetic=false;hold_until={};reason=why;motor.reset();gain_smooth=0;music_smooth=1;normalizer=1;ts=0;physics.reset();}
 void suspend(const char* why){cal_gear.reset();reset_output();if(!production){stop(why);return;}armed=false;tone=false;synthetic=false;hold_until={};reason=why;gain_smooth=0;music_smooth=1;normalizer=1;physics.reset();}
 void reset_session(){ducked=false;stop("new session");blocked=false;faulted=false;media=sensor=-1;rate=ch=0;setup=started=focus=got_speed=got_pts=discovery_valid=false;protected_ch.fill(false);phone_ch.fill(false);voice_active=call_active=false;block_until={};grades.reset();got_location=false;motion.reset();hu_imu.reset();native.reset();imu_used=false;kph=prev_kph=acc=0;load=.12;gear=1;rpm=850;manual=configured_manual;gear_source=configured_gear;rpm_source=configured_rpm;real_gear=-1;real_rpm=-1;gear_at=rpm_at=shift_at={};}
 bool fresh(){return got_speed && now()-speed_at<std::chrono::seconds(2);}
 bool gear_known()const{return !synthetic&&real_gear>=0&&!(real_gear==101&&kph>=3.);}
 const char* motion_state()const{if(!got_speed||now()-speed_at>=std::chrono::seconds(2))return "unknown";if(gear_known()&&real_gear==101)return "park";if(gear_known()&&real_gear==0)return "neutral";if(gear_known()&&real_gear==102)return "reverse";return kph<.5?"stationary":"moving";}
 bool valid_speed(){return production?fresh():((bench&&synthetic) || fresh() || (bench && got_speed && now()<hold_until));}
 void expire(){if(blocked&&!faulted&&!voice_active&&!call_active&&now()>=block_until){blocked=false;if(production&&!armed)reason="protection released";}if(armed && !production && now()>=arm_until)stop("bench lease expired");if(armed && !valid_speed())suspend("speed stale");}
 bool ready()const{return production&&profile_ok&&!paused&&!blocked&&!faulted&&discovery_valid&&media>=0&&setup&&started&&focus&&!ducked;}
 bool prepare(){if(motor)return true;revforge_error err{};const int rrate=int(rate/std::max(1u,render_div));up_pos=0;up_prev=up_cur=0;motor.reset(engine_json.empty()?revforge_sound_create(preset.c_str(),rrate,&err):revforge_sound_create_json(engine_json.data(),engine_json.size(),rrate,&err));if(!motor){++failures;blocked=faulted=production;stop("Revforge init failed; check preset settings");return false;}apply_mix();return true;}
 void protect(const char* why,int hold_ms=2500){if(production){blocked=true;ducked=false;auto until=now()+std::chrono::milliseconds(hold_ms);if(until>block_until)block_until=until;}suspend(why);}
 void renderer_fault(const char* why){++failures;if(production){blocked=faulted=true;focus=false;ducked=false;}stop(why);}
 void auto_arm(){if(!armed&&ready()&&fresh()){if(!physics.seen)physics.observe(kph/3.6,secs());if(!prepare())return;audio={};synthetic=tone=false;armed=true;reason="production playing";}}
 const char* runtime()const{if(!production)return "bench";if(paused)return "paused";if(blocked||faulted||!profile_ok)return "safe-bypass";if(armed)return "playing";if(!discovery_valid)return "waiting-session";if(!setup||!started||!focus)return "waiting-media";return "waiting-speed";}
 void discovery(Bytes b){reset_session();std::vector<Field> root;if(!fields(b,root))return;unsigned count=0,sensor_count=0;for(auto& f:root){if(f.n!=1||f.wire!=2)continue;std::vector<Field> service;if(!fields(f.b,service))return;auto id=scalar(service,1,256);if(id==0||id>255)continue;for(auto& g:service){if(g.wire!=2)continue;if(g.n==2){sensor=int(id);++sensor_count;}if(g.n==10){protected_ch[id]=true;phone_ch[id]=true;}if(g.n!=3)continue;std::vector<Field> sink;if(!fields(g.b,sink))return;auto kind=scalar(sink,2);if(kind==1||kind==2||kind==4)protected_ch[id]=true;if(kind!=3)continue;++count;if(scalar(sink,1,1)!=1)continue;unsigned formats=0;unsigned sr=0,channels=0;for(auto& h:sink){if(h.n!=3||h.wire!=2)continue;++formats;std::vector<Field> fmt;if(!fields(h.b,fmt))return;auto r=scalar(fmt,1),bits=scalar(fmt,2),c=scalar(fmt,3);if((r==44100||r==48000)&&bits==16&&(c==1||c==2)){sr=unsigned(r);channels=unsigned(c);}}
 if(formats==1&&sr&&channels){media=int(id);rate=sr;ch=channels;}
 }}if(count!=1||media<0||protected_ch[media]){media=-1;rate=ch=0;}if(sensor_count!=1)sensor=-1;discovery_valid=true;reason=media>=0?"media discovered; waiting setup/start":"unsupported/ambiguous media";}
 bool turning(double t)const{return hu_imu.gyro_at>=0&&t>=hu_imu.gyro_at&&t-hu_imu.gyro_at<=.2&&std::hypot(hu_imu.gyro[0],hu_imu.gyro[1],hu_imu.gyro[2])>.8;}
 void speed(Bytes b){std::vector<Field> fs;if(!fields(b,fs))return;double t=secs();for(int phase=0;phase<2;++phase)for(auto& f:fs){if((f.n==3)!=(phase==1)||f.wire!=2||f.n>=25)continue;switch(f.n){case 1:case 2:case 3:case 4:case 7:case 8:case 11:case 13:case 14:case 19:case 20:case 21:break;default:continue;}
  std::vector<Field> ss;if(!fields(f.b,ss)){native.error(f.n);if(f.n==19)hu_imu.accel_at=-1;if(f.n==20)hu_imu.gyro_at=-1;continue;}int32_t v=0;
  if(f.n==1){int32_t a,b;if(read_i32(ss,2,a)&&read_i32(ss,3,b)&&std::abs(double(a))<=900000000&&std::abs(double(b))<=1800000000){native.meter[1].put(t);location(ss);}else{native.error(1);motion.gps_seen=false;grades.reset();got_location=false;}continue;}
  if(f.n==2){int32_t h,p,r;if(!read_i32(ss,1,h)||h<0||h>360000000){native.error(2);continue;}native.bearing=h/1e6;native.pitch_ok=read_i32(ss,2,p)&&std::abs(double(p))<=90000000;native.roll_ok=read_i32(ss,3,r)&&std::abs(double(r))<=180000000;if(native.pitch_ok)native.pitch=p/1e6;if(native.roll_ok)native.roll=r/1e6;native.meter[2].put(t);continue;}
  if(f.n==7){auto q=scalar(ss,1,2);if(q<=1){native.brake=q==1;native.meter[7].put(t);}else native.error(7);continue;}
  if(f.n==14){native.steering_ok=read_i32(ss,1,v)&&std::abs(double(v))<=10800;if(native.steering_ok)native.steering=v/10.;native.wheels=0;bool valid=true;for(auto &q:ss)if(q.n==2){if(q.wire!=0||!signed32(q.v,v)||std::abs(double(v))>100000||native.wheels>=4){valid=false;break;}native.wheel[native.wheels++]=v*.0036;}if(valid&&(native.steering_ok||native.wheels))native.meter[14].put(t);else native.error(14);continue;}
  if(f.n==21){if(read_i32(ss,1,v)&&v>=0&&v<=128){native.satellites=v;native.meter[21].put(t);}else native.error(21);continue;}
  if(f.n==11||f.n==13){if(read_i32(ss,1,v)||(f.n==11&&read_i32(ss,2,v)))native.meter[f.n].put(t);else native.error(f.n);continue;}
  if(f.n==19||f.n==20){std::array<double,3> a{};bool valid=true;for(unsigned i=0;i<3;++i){if(!read_i32(ss,i+1,v)){valid=false;break;}a[i]=v/1000.;}if(!valid||!hu_imu.put(f.n==20,a,t)){native.error(f.n);if(f.n==19)hu_imu.accel_at=-1;else hu_imu.gyro_at=-1;}else native.meter[f.n].put(t);continue;}
  if(!read_i32(ss,1,v)){native.error(f.n);continue;}
  if(f.n==4){if(v>=0&&v<=20000000){real_rpm=double(v)/1000.;rpm_at=now();native.meter[4].put(t);}else{real_rpm=-1;native.error(4);}continue;}
  if(f.n==8){if((v>=0&&v<=10)||(v>=100&&v<=102)){real_gear=(v==101&&got_speed&&kph>=3.)?-1:v;gear_at=now();native.meter[8].put(t);}else{real_gear=-1;native.error(8);}continue;}
  if(v< -100000||v>100000){native.error(3);continue;}double next=std::abs(double(v))*.0036;auto clock=now();double dt=std::chrono::duration<double>(clock-speed_at).count();if(got_speed&&dt>=.04&&dt<=2.0)acc=std::clamp((next-kph)/3.6/dt,-6.,6.);else acc=0;prev_kph=kph;kph=next;speed_at=clock;got_speed=true;if(real_gear==101&&next>=3.)real_gear=-1;native.meter[3].put(t);if(next>=3.&&native.brake){native.brake=false;native.meter[7].at=-1;}motion.observe(next,t);physics.observe(next/3.6,t);if(imu_axis==4)native.observe(next/3.6,t,hu_imu.accel,hu_imu.accel_at,turning(t));
 }}
 double imu_forward(double t)const{return imu_axis==4?native.forward(t,kph,physics.slow,hu_imu.accel,hu_imu.accel_at,turning(t)):hu_imu.forward(imu_axis,t,kph,physics.slow);}
 double road_grade(double t)const{return native.grade(t,pitch_sign,grades.grade(t),grades.ready&&t>=grades.at&&t-grades.at<=20);}

 void render_mix(uint8_t* pcm,size_t n){
  double sum=0,peak=0,motor_sum=0;size_t count=0;
  const double output_smooth=1.-std::exp(-1./(rate*.020));
  const size_t delay_len=std::max<size_t>(1,std::min(stereo_delay.size(),size_t(rate*7/1000)));
  const size_t refl_len=std::max<size_t>(1,std::min(spatial_delay.size(),size_t(rate*19/1000)));
  const double lp=1.-std::exp(-2.*3.141592653589793*180./rate);
  const double placement=std::clamp((exhaust_pos==0?.65:exhaust_pos==1?-.65:0.)+(spatial_listener==0?.20:spatial_listener==1?-.20:0.),-1.,1.);
  const double cabin=std::clamp(cabin_reflections/100.*(engine_pos==0?.75:engine_pos==2?1.25:1.),0.,1.);
  const double spread=exhaust_pos==3?.70:exhaust_pos==2?1.:.90;
  if(!tone&&!prepare())return;
  const double speed=gear_source!=0&&gear_known()&&real_gear==101?0.:drive_speed();const double wrpm=speed/3.6/(2*3.141592653589793*wheel_radius)*60.;
  auto wheel_rpm=[&](int g){return wrpm*ratios[g-1]*final_drive;};
  bool actual_gear_fresh=gear_known();
  bool forced_gear=(gear_source==1||(gear_source==2&&!manual))&&actual_gear_fresh&&real_gear>=1&&real_gear<=ratio_count;
  if(!cal_parity&&forced_gear)gear=real_gear;else if(!cal_parity&&!manual){while(gear<ratio_count&&wheel_rpm(gear)>redline*up_percent/100.)++gear;while(gear>1&&wheel_rpm(gear)<std::min(double(down_rpm),redline*.4)&&wheel_rpm(gear-1)<redline*(up_percent-8)/100.)--gear;}
  bool parked=gear_source!=0&&actual_gear_fresh&&(real_gear==0||real_gear==101);
  bool brake_hold=!synthetic&&parking_assist&&native.parking(secs(),kph);
  if(!cal_parity&&(parked||(gear_source!=0&&actual_gear_fresh&&real_gear==102)))gear=1;
  // Legacy load is retained when the experimental advanced physics option is disabled.
  const double minrpm=std::min(idle,redline);double target=parked?minrpm:std::clamp(wheel_rpm(gear),minrpm,redline);if(!synthetic&&rpm_source==1&&real_rpm>=0&&now()-rpm_at<std::chrono::seconds(2))target=std::clamp(real_rpm,minrpm,redline);double floor=combustion?coast/100.:0.;double target_load=std::clamp(floor+std::max(0.,acc)*.13+.13*(speed/130.)*(speed/130.),floor,.95);
  for(size_t off=0;off<n;){unsigned frames=unsigned(std::min<size_t>(mono.size(),n-off));double dt=double(frames)/rate;if(!cal_parity)rpm+=(target-rpm)*std::min(1.,dt*(interpolate&&!synthetic?22:8));if(synthetic){load+=(throttle_test/100.-load)*std::min(1.,dt*5);}else if(advanced){double fast=imu_forward(secs());imu_used=std::isfinite(fast);auto r=physics.step(profile,(cal_parity?kph:speed)/3.6,secs(),dt,road_grade(secs()),fast);load=(parked||brake_hold)?0:r.pedal;}else load+=(((parked||brake_hold)?0.:target_load)-load)*std::min(1.,dt*5);if(cal_parity){int actual=gear_source!=0&&actual_gear_fresh&&(real_gear==0||real_gear==101||real_gear==102||forced_gear)?real_gear:-1;double shift_load=parked||brake_hold||actual==102?0.:load;cal_gear.step(speed,kph,shift_load,advanced?physics.result.acc:acc,minrpm,redline,ratio_count,manual?3:drive_mode,actual,gear,rpm,shift_duration,dt,wheel_rpm);if(parked||brake_hold||actual==102)load=0;if(!synthetic&&rpm_source==1&&real_rpm>=0&&now()-rpm_at<std::chrono::seconds(2))rpm+=(target-rpm)*std::min(1.,dt*22);}ts+=dt;
   revforge_sound_input in{};in.size=sizeof(in);in.time_s=ts;in.rpm=float(rpm);double shifted_load=load*(cal_parity?cal_gear.load_gain(shift_duration):1.);effective_load=combustion?std::max(floor,shifted_load):shifted_load;in.load=float(effective_load);in.throttle=float(combustion?std::max(.04,shifted_load):shifted_load);in.boost=float(boost*std::clamp(load,0.,1.));in.gear=gear;in.clutch=1;in.speed_ms=float(speed/3.6);
   std::fill(mono.begin(),mono.begin()+frames,0.f);
   if(tone){for(unsigned j=0;j<frames;++j){mono[j]=float(.65*std::sin(tone_phase));tone_phase+=2*3.141592653589793*440/rate;if(tone_phase>=2*3.141592653589793)tone_phase-=2*3.141592653589793;}}
   else{if(revforge_sound_set_input(motor.get(),&in)!=REVFORGE_OK){renderer_fault("Revforge input failed");return;}if(render_div<=1)revforge_sound_render(motor.get(),mono.data(),nullptr,frames);else{unsigned need=0,p=up_pos;for(unsigned j=0;j<frames;++j){if(p==0)++need;p=(p+1)%render_div;}if(need)revforge_sound_render(motor.get(),lowbuf.data(),nullptr,need);unsigned k=0;for(unsigned j=0;j<frames;++j){if(up_pos==0){up_prev=up_cur;up_cur=lowbuf[k++];}mono[j]=up_prev+(up_cur-up_prev)*float(up_pos+1)/float(render_div);up_pos=(up_pos+1)%render_div;}}}
   if(production){double energy=0;for(unsigned j=0;j<frames;++j){if(!std::isfinite(mono[j])){++audio.invalid;renderer_fault("nonfinite renderer output");return;}double x=std::clamp(double(mono[j]),-1.,1.);energy+=x*x;}double rms=std::sqrt(energy/frames);double goal=normalize&&rms>.015?std::clamp(.18/rms,.4,3.):1.;normalizer+=(goal-normalizer)*std::min(1.,dt*2.);}
   for(unsigned j=0;j<frames;++j){gain_smooth+=((tone?std::min(gain,25):production?production_gain:gain)/100.0-gain_smooth)*.0015;music_smooth+=((tone?100:production?production_music:music)/100.0-music_smooth)*.0015;if(!std::isfinite(mono[j]))++audio.invalid;double x=std::isfinite(mono[j])?std::clamp(double(mono[j]),-1.,1.):0.;sum+=x*x;peak=std::max(peak,std::abs(x));++count;double mid=production?x*gain_smooth*normalizer:x*gain_smooth;
 boost_smooth+=((tone?1.:overboost/100.)-boost_smooth)*output_smooth;
 width_smooth+=((!tone&&stereo_enabled&&ch==2?stereo_width/100.:0.)-width_smooth)*output_smooth;
 duck_smooth+=((!tone&&ducked?duck_percent/100.:1.)-duck_smooth)*output_smooth;
 if(tone){boost_smooth=duck_smooth=1.;width_smooth=0.;}
 const double delayed=stereo_delay[stereo_pos];stereo_delay[stereo_pos]=mid;stereo_pos=(stereo_pos+1)%delay_len;
 const double reflected=spatial_delay[spatial_pos];spatial_delay[spatial_pos]=mid;spatial_pos=(spatial_pos+1)%refl_len;
 low+=(mid-low)*lp;spatial_blend+=((!tone&&stereo_enabled&&spatial_enabled&&ch==2?1.:0.)-spatial_blend)*output_smooth;
 placement_smooth+=(placement-placement_smooth)*output_smooth;reflection_smooth+=(cabin-reflection_smooth)*output_smooth;bass_smooth+=(bass_focus/100.-bass_smooth)*output_smooth;spread_smooth+=(spread-spread_smooth)*output_smooth;
 const double high=mid-bass_smooth*low,legacy=.22*width_smooth*(mid-delayed);
 const double spatial_side=width_smooth*(spread_smooth*(.22*(mid-delayed)+.20*reflection_smooth*(mid-reflected))+.13*placement_smooth*high)*(1.-.65*bass_smooth*std::abs(low)/(std::abs(mid)+std::abs(low)+.001));
 const double side=legacy+(spatial_side-legacy)*spatial_blend;
 mix_smooth+=((tone||!production?1.:background_mix/100.)-mix_smooth)*output_smooth;
 double left=(mid+side)*boost_smooth*duck_smooth*mix_smooth,right=(mid-side)*boost_smooth*duck_smooth*mix_smooth;
 const double maximum=std::max(std::abs(left),std::abs(right));
 // Preserve original production cap, except opt-in boost/stereo uses a smooth shared knee.
 const bool enhanced=!tone&&(overboost>100||boost_smooth>1.000001||width_smooth>0.000001);
 if(enhanced&&maximum>.65){const double scale=(.65+.30*std::tanh((maximum-.65)/.30))/maximum;left*=scale;right*=scale;}
 else if(production){left=std::clamp(left,-.75,.75);right=std::clamp(right,-.75,.75);}
 int motor_sample=int(left*32767),right_sample=int(right*32767);
 motor_sum+=(std::pow(double(motor_sample)/32768.,2)+std::pow(double(right_sample)/32768.,2))*.5;for(unsigned c=0;c<ch;++c){auto* p=pcm+((off+j)*ch+c)*2;int v=int(p[0])+(int(p[1])<<8);if(v>=32768)v-=65536;int music_sample=int(v*music_smooth);int overlay=c==0?motor_sample:right_sample;
 if(production||enhanced){ // Soft-knee limits only the overlay; never clips or compresses original music.
  double room=overlay>=0?32767.-music_sample:32768.+music_sample;double mag=std::abs(double(overlay));double knee=room*.75;
  if(mag>knee){double tail=room-knee;mag=tail>0?knee+tail*std::tanh((mag-knee)/tail):0;overlay=int(std::copysign(mag,double(overlay)));}
 }int before_clip=music_sample+overlay;audio.clipped+=before_clip< -32768||before_clip>32767;int y=std::clamp(before_clip,-32768,32767);auto u=uint16_t(y);p[0]=uint8_t(u);p[1]=uint8_t(u>>8);}}
   off+=frames;
  }
  audio.source_peak=peak;audio.source_rms=count?std::sqrt(sum/count):0;audio.motor_rms=count?std::sqrt(motor_sum/count):0;
 }
};
static State s;
extern "C" int vd_set_profile(double m,double p,double z,double cd,double rr,double e,int abc,double a,double b,double c){vd::Profile v{m,p,z,cd,rr,e,a,b,c,abc!=0};if(!v.valid())return 0;s.stop("vehicle profile changed");s.profile=v;return 1;}
extern "C" void vd_set_advanced(int on){if(s.advanced!=(on!=0)){s.stop("physics mode changed");s.advanced=on!=0;}}
extern "C" void vd_reset(){s=State{};}
extern "C" void vd_set_bench(int enabled){s.bench=enabled!=0;if(!s.bench&&!s.production)s.stop("bench disabled");}
extern "C" void vd_set_production(int enabled,int automatic){bool on=enabled!=0;if(s.production!=on||s.auto_start!=(automatic!=0)){s.stop("runtime mode changed");s.production=on;s.auto_start=automatic!=0;s.paused=!s.auto_start;s.blocked=false;s.faulted=false;s.focus=false;s.ducked=false;s.setup=false;s.started=false;s.discovery_valid=false;}}
extern "C" void vd_set_profile_valid(int ok){s.profile_ok=ok!=0;if(!s.profile_ok)s.protect("invalid vehicle profile");}
extern "C" int vd_resume(){if(!s.production)return 0;s.paused=false;return 1;}
extern "C" int vd_arm(){s.expire();if(s.production||!s.bench||!s.discovery_valid||s.media<0||!s.started||!s.focus||(!s.test_enabled&&!s.valid_speed())){s.reason="arm denied: require bench, PCM start, media focus, fresh speed";return 0;}s.synthetic=s.test_enabled;if(!s.physics.seen&&!s.synthetic)s.physics.observe(s.kph/3.6,secs());s.audio={};s.tone=false;s.tone_phase=0;s.armed=true;s.arm_until=now()+std::chrono::seconds(s.duration);s.reason=s.synthetic?"armed (synthetic DHU bench only)":"armed (bench, 60 s max)";return 1;}
extern "C" int vd_arm_tone(){if(!vd_arm())return 0;s.tone=true;s.motor.reset();s.gain_smooth=0;s.arm_until=now()+std::chrono::seconds(std::min(5,s.duration));s.reason="armed (440 Hz tone, 5 s max)";return 1;}
extern "C" int vd_hold(){if(s.production||!s.bench||!s.got_speed||now()-s.speed_at>std::chrono::seconds(10))return 0;s.hold_until=now()+std::chrono::seconds(60);return 1;}
extern "C" void vd_stop(){if(s.production)s.paused=true;s.stop("manual stop");}
extern "C" void vd_set_gain(int p){s.gain=std::clamp(p,0,100);}
extern "C" void vd_set_setting(int id,int v){
 switch(id){
 case 0:s.listener=std::clamp(v,0,6);s.apply_mix();break;
 case 1:s.volume=std::clamp(v,0,100);s.apply_mix();break;
 case 2:s.music=std::clamp(v,0,100);break;
 case 3:s.coast=std::clamp(v,0,30);break;
 case 4:s.combustion=v!=0;break;
 case 5:if(s.test_enabled!=(v!=0)){s.stop("test speed mode changed");s.test_enabled=v!=0;}break;
 case 6:if(s.test_kph!=std::clamp(v,0,160)){s.stop("test speed changed");s.test_kph=std::clamp(v,0,160);}break;
 case 7:s.throttle_test=std::clamp(v,0,100);break;
 case 8:if(s.duration!=std::clamp(v,1,60)){s.stop("bench duration changed");s.duration=std::clamp(v,1,60);}break;
 case 9:s.mask=unsigned(v)&1023;s.apply_mix();break;
 case 10:s.configured_manual=v!=0;s.manual=s.configured_manual;break;
 case 11:s.configured_rpm=std::clamp(v,0,1);s.rpm_source=s.configured_rpm;break;
 case 12:s.configured_gear=std::clamp(v,0,2);s.gear_source=s.configured_gear;break;
 case 13:s.idle=std::clamp(v,500,2500);break;
 case 14:s.wheel_radius=std::clamp(v,200,500)/1000.;break;
 case 15:s.final_drive=std::clamp(v,100,800)/100.;break;
 case 16:s.up_percent=std::clamp(v,55,95);break;
 case 17:s.down_rpm=std::clamp(v,600,2500);break;
 case 30:s.production_gain=std::clamp(v,0,65);break;
 case 31:s.production_music=std::clamp(v,60,100);break;
 case 32:s.normalize=v!=0;break;
 case 33:s.interpolate=v!=0;break;
 case 34:s.gps_fusion=v!=0;break;
 case 35:s.overboost=std::clamp(v,100,200);break;
 case 36:s.stereo_enabled=v!=0;break;
 case 37:s.stereo_width=std::clamp(v,0,100);break;
 case 38:s.duck_enabled=v!=0;if(!s.duck_enabled&&s.ducked){s.ducked=false;s.focus=false;s.suspend("duck disabled; waiting focus");}break;
 case 39:s.duck_percent=std::clamp(v,0,40);break;
 case 40:if(s.cal_parity!=(v!=0)){s.cal_parity=v!=0;s.cal_gear.reset();}break;
 case 41:s.drive_mode=std::clamp(v,0,4);if(s.drive_mode==3)s.drive_mode=2;break;
 case 42:s.shift_duration=std::clamp(v,100,1200)/1000.;break;
 case 43:if(s.imu_axis!=std::clamp(v,-3,4)){s.native.clear_fit();s.native.speed=s.native.speed_at=-1;}s.imu_axis=std::clamp(v,-3,4);s.imu_used=false;break;
 case 44:s.pitch_sign=std::clamp(v,-1,1);break;
 case 45:s.parking_assist=v!=0;break;
 case 46:s.background_mix=std::clamp(v,0,100);break;
 case 47:s.spatial_enabled=v!=0;break;
 case 48:s.engine_pos=std::clamp(v,0,2);break;
 case 49:s.exhaust_pos=std::clamp(v,0,3);break;
 case 50:s.spatial_listener=std::clamp(v,0,2);break;
 case 51:s.cabin_reflections=std::clamp(v,0,100);break;
 case 52:s.bass_focus=std::clamp(v,0,100);break;
 case 60:{unsigned d=unsigned(std::clamp(v,1,3));if(d!=s.render_div){s.render_div=d;s.stop("render rate changed");}}break;
 default:if(id>=20&&id<30){s.component_gain[id-20]=std::clamp(v,0,100);s.apply_mix();}break;
 }}
extern "C" void vd_set_ratios_n(const double* v,size_t n){if(!v||n<2||n>10)return;for(size_t i=0;i<n;++i)if(!std::isfinite(v[i])||v[i]<.25||v[i]>6||(i&&v[i]>=v[i-1]))return;std::copy(v,v+n,s.ratios.begin());s.ratio_count=int(n);s.gear=std::clamp(s.gear,1,s.ratio_count);}
extern "C" void vd_set_ratios(const double* v){vd_set_ratios_n(v,6);}
extern "C" void vd_set_engine(const char* id,const char* raw,size_t len,double redline,double boost){
 if(!id||!std::isfinite(redline)||!std::isfinite(boost)||len>65536)return;
 std::string next=id,custom=raw?std::string(raw,len):std::string{};
 if(next!=s.preset||custom!=s.engine_json||redline!=s.redline||boost!=s.boost){s.stop("engine configuration changed");s.preset=std::move(next);s.engine_json=std::move(custom);s.redline=std::clamp(redline,1500.,22000.);s.boost=std::clamp(boost,0.,4.);}
}
extern "C" void vd_set_manual(int enabled){s.manual=enabled!=0;}
extern "C" void vd_set_sources(int rpm,int gear){s.rpm_source=std::clamp(rpm,0,1);s.gear_source=std::clamp(gear,0,2);}
extern "C" int vd_manual_active(){s.expire();return s.armed&&!s.synthetic&&s.manual&&s.valid_speed()&&s.gear_source!=1&&!(s.gear_source==2&&s.gear_known()&&(s.real_gear==0||s.real_gear==101||s.real_gear==102));}
extern "C" int vd_shift(int delta){if(!vd_manual_active()||(delta!=1&&delta!=-1))return 0;auto t=now();if(s.shift_at!=Clock::time_point{}&&t-s.shift_at<std::chrono::milliseconds(280))return 0;int next=s.gear+delta;if(next<1||next>s.ratio_count)return 0;double rpm=s.kph/3.6/(2*3.141592653589793*s.wheel_radius)*60.*s.ratios[next-1]*s.final_drive;if(delta<0&&rpm>s.redline)return 0;if(s.cal_parity){if(!s.cal_gear.seen||s.cal_gear.left>0||s.cal_gear.cooldown>0)return 0;s.cal_gear.shift(next,s.gear,s.rpm,s.shift_duration);}else s.gear=next;s.shift_at=t;return 1;}
extern "C" int vd_packet(int hu,unsigned channel,unsigned flags,unsigned id,unsigned char* data,size_t size){
 s.expire();if(!hu||channel>255||!data||size<2)return 0;
 // Hook sees both endpoint legs. Only the HU leg, complete messages, and unambiguous negotiated sink are considered.
 if((flags&3)!=3){if(channel==0&&(flags&1)&&id==6)s.reset_session();++s.skipped;return 0;}
 if(unsigned((data[0]<<8)|data[1])!=id)return 0;Bytes body(data+2,size-2);
 if(channel==0){if(id==1||id==2||id==5||id==15||id==16){s.reset_session();return 0;}if(id==6){if(size<=65536)s.discovery(body);else s.reset_session();return 0;}if(id==26){s.reset_session();return 0;}if(id==17){std::vector<Field> fs;auto st=fields(body,fs)?scalar(fs,1):0;if(st==1){s.voice_active=true;s.protect("voice session");}else if(st==2){s.voice_active=false;s.protect("voice session ended",1000);}return 0;}if(id==24)return 0;if(id==19){std::vector<Field> fs;auto state=fields(body,fs)?scalar(fs,1):0;if(state==4&&s.production&&s.duck_enabled&&s.focus&&s.armed&&!s.blocked&&!s.faulted){s.ducked=true;s.duck_smooth=s.duck_percent/100.;s.reason="production ducked";}
 else{s.ducked=false;s.focus=(state==1||state==6);if(!s.focus)s.suspend("non-media audio focus");else if(s.production){if(!s.voice_active&&!s.call_active)s.blocked=false;if(s.armed)s.reason="production playing";}}}return 0;}
 if(!s.discovery_valid)return 0;
 if(int(channel)==s.sensor && id==32772){std::vector<Field> fs;if(fields(body,fs)){auto type=scalar(fs,1);if(type<25)s.native.error(unsigned(type));if(type==8)s.real_gear=-1;if(type==3){s.got_speed=false;s.motion.reset();s.suspend("speed sensor error");}if(type==1){s.motion.gps_seen=false;s.grades.reset();s.got_location=false;}if(type==4)s.real_rpm=-1;if(type==19){s.hu_imu.accel_at=-1;s.imu_used=false;}if(type==20)s.hu_imu.gyro_at=-1;}return 0;}
 if(int(channel)==s.sensor && id==32771){if(size<=65536)s.speed(body);return 0;}
 if(s.phone_ch[channel]){if(id==32769){std::vector<Field> fs;bool calls=false;if(fields(body,fs))for(auto& f:fs)if(f.n==1&&f.wire==2)calls=true;if(calls){s.call_active=true;s.protect("phone call");}else if(s.call_active){s.call_active=false;s.protect("phone call ended",1000);}}return 0;}if(s.protected_ch[channel]&&(id==0||id==32769)){s.protect("guidance/system/telephony audio");return 0;}
 if(int(channel)!=s.media)return 0;
 if(id==32768){std::vector<Field> fs;s.setup=fields(body,fs)&&scalar(fs,1)==1;s.started=false;s.got_pts=false;s.stop("new media setup");if(s.production&&s.setup&&s.profile_ok&&!s.paused&&!s.blocked&&!s.faulted)s.prepare();return 0;}
 if(id==32769){std::vector<Field> fs;s.started=s.setup&&fields(body,fs)&&scalar(fs,2,UINT64_MAX)==0;s.got_pts=false;if(s.production){s.armed=false;s.reason="new media start";s.gain_smooth=0;s.music_smooth=1;}else s.stop("new media start");return 0;}
 if(id==32770){s.started=false;s.stop("media stopped");return 0;}
 if(id!=0)return 0;++s.observed;
 if((flags&4)||!s.started||!s.focus||!s.rate||!s.ch||size<=10||size>16384||(size-10)%(2*s.ch)){++s.skipped;return 0;}
 if(s.production)s.auto_arm();if(!s.armed){++s.skipped;return 0;}
 uint64_t pts=0;for(int i=2;i<10;++i)pts=(pts<<8)|data[i];if(s.got_pts&&pts<=s.pts){s.pts=pts;++s.skipped;return 0;}s.got_pts=true;s.pts=pts;
 // A scratch copy means renderer failure cannot partially alter the packet.
 std::span<uint8_t> tmp(s.scratch.data(),size-10);std::memcpy(tmp.data(),data+10,tmp.size());s.render_mix(tmp.data(),tmp.size()/(2*s.ch));if(!s.armed)return 0;++s.audio.rendered;
 double delta_sum=0,music_sum=0,output_sum=0,delta_peak=0;uint64_t changed=0;
 for(size_t i=0;i<tmp.size();i+=2){auto sample=[](const uint8_t* p){int v=int(p[0])+(int(p[1])<<8);return v>=32768?v-65536:v;};int a=sample(data+10+i),b=sample(tmp.data()+i);double d=double(b-a)/32768.,m=double(a)/32768.;delta_sum+=d*d;music_sum+=m*m;output_sum+=std::pow(double(b)/32768.,2);delta_peak=std::max(delta_peak,std::abs(d));changed+=a!=b;}
 const auto count=tmp.size()/2;s.audio.delta_peak=delta_peak;s.audio.delta_rms=std::sqrt(delta_sum/count);s.audio.music_rms=std::sqrt(music_sum/count);s.audio.output_rms=std::sqrt(output_sum/count);s.audio.changed_samples+=changed;
 if(!changed){++s.audio.unchanged;return 0;}std::memcpy(data+10,tmp.data(),tmp.size());++s.mixed;return 1;
}
extern "C" const char* vd_status(){s.expire();static char b[1200];std::snprintf(b,sizeof b,"{\"mode\":\"revforge-bench\",\"bench_enabled\":%s,\"armed\":%s,\"media_channel\":%d,\"sensor_channel\":%d,\"rate\":%u,\"channels\":%u,\"started\":%s,\"focus\":%s,\"speed_fresh\":%s,\"bench_hold\":%s,\"speed_kph\":%.1f,\"rpm\":%.0f,\"gear\":%d,\"gain\":%d,\"observed\":%llu,\"mixed\":%llu,\"skipped\":%llu,\"manual\":%s,\"rpm_source\":%d,\"gear_source\":%d,\"advanced_physics\":%s,\"throttle\":%.4f,\"acceleration\":%.3f,\"grade\":%.4f,\"traction_force_n\":%.2f,\"traction_power_kw\":%.2f,\"braking\":%.4f,\"reason\":\"%s\"}",s.bench?"true":"false",s.armed?"true":"false",s.media,s.sensor,s.rate,s.ch,s.started?"true":"false",s.focus?"true":"false",s.fresh()?"true":"false",(s.bench&&now()<s.hold_until)?"true":"false",s.kph,s.rpm,s.gear,s.gain,(unsigned long long)s.observed,(unsigned long long)s.mixed,(unsigned long long)s.skipped,s.manual?"true":"false",s.rpm_source,s.gear_source,s.advanced?"true":"false",s.physics.result.pedal,s.physics.result.acc,s.physics.result.grade,s.physics.result.force,s.physics.result.kw,s.physics.result.braking,s.reason);return b;}

extern "C" const char* vd_audio_status(){static char b[1400];const auto& a=s.audio;std::snprintf(b,sizeof b,"{\"tone\":%s,\"rendered\":%llu,\"unchanged\":%llu,\"changed_samples\":%llu,\"nonfinite_samples\":%llu,\"source_peak\":%.8f,\"source_rms\":%.8f,\"delta_peak\":%.8f,\"delta_rms\":%.8f,\"music_rms\":%.8f,\"motor_rms\":%.8f,\"output_rms\":%.8f,\"clipped_samples\":%llu,\"effective_load\":%.5f,\"preset\":\"%s\",\"listener\":%d,\"music_percent\":%d,\"motor_volume\":%d,\"component_mask\":%u,\"test_speed_enabled\":%s,\"synthetic_active\":%s,\"effective_speed_kph\":%.1f,\"test_throttle_percent\":%d,\"bench_duration_sec\":%d}",s.tone?"true":"false",(unsigned long long)a.rendered,(unsigned long long)a.unchanged,(unsigned long long)a.changed_samples,(unsigned long long)a.invalid,a.source_peak,a.source_rms,a.delta_peak,a.delta_rms,a.music_rms,a.motor_rms,a.output_rms,(unsigned long long)a.clipped,s.effective_load,s.preset.c_str(),s.listener,s.music,s.volume,s.mask,s.test_enabled?"true":"false",s.synthetic?"true":"false",s.drive_speed(),s.throttle_test,s.duration);return b;}

extern "C" const char* vd_runtime_status(){static char b[1024];std::snprintf(b,sizeof b,"{\"production\":%s,\"state\":\"%s\",\"paused\":%s,\"blocked\":%s,\"renderer_failures\":%llu,\"normalizer\":%.3f,\"production_gain\":%d,\"production_music\":%d,\"overboost_percent\":%d,\"stereo_enabled\":%s,\"stereo_active\":%s,\"stereo_width_percent\":%d,\"duck_enabled\":%s,\"ducked\":%s,\"duck_percent\":%d,\"background_mix_percent\":%d,\"spatial_enabled\":%s,\"spatial_active\":%s,\"engine_position\":%d,\"exhaust_position\":%d,\"spatial_listener\":%d,\"cabin_reflections_percent\":%d,\"bass_focus_percent\":%d}",s.production?"true":"false",s.runtime(),s.paused?"true":"false",(s.blocked||s.faulted)?"true":"false",(unsigned long long)s.failures,s.normalizer,s.production_gain,s.production_music,s.overboost,s.stereo_enabled?"true":"false",(s.stereo_enabled&&s.ch==2)?"true":"false",s.stereo_width,s.duck_enabled?"true":"false",s.ducked?"true":"false",s.duck_percent,s.background_mix,s.spatial_enabled?"true":"false",(s.spatial_enabled&&s.stereo_enabled&&s.ch==2)?"true":"false",s.engine_pos,s.exhaust_pos,s.spatial_listener,s.cabin_reflections,s.bass_focus);return b;}

extern "C" const char* vd_motion_status(){static char b[768];const auto t=secs();std::snprintf(b,sizeof b,"{\"raw_speed_kph\":%.2f,\"render_speed_kph\":%.2f,\"gps_speed_kph\":%.2f,\"gps_assist\":%s,\"real_gear\":%d,\"gear_age_ms\":%lld,\"motion_state\":\"%s\",\"ratio_count\":%d,\"interpolation\":%s,\"cal_gearbox\":%s,\"drive_mode\":%d,\"shift_fraction\":%.3f,\"shift_direction\":%d,\"hu_accel_age_ms\":%lld,\"hu_gyro_age_ms\":%lld,\"hu_imu_axis\":%d,\"hu_imu_used\":%s}",s.kph,s.drive_speed(),s.motion.gps_seen?s.motion.gps:-1.,s.gps_fusion&&s.motion.gps_assist(t)?"true":"false",s.gear_known()?s.real_gear:-1,s.real_gear>=0?(long long)std::chrono::duration_cast<std::chrono::milliseconds>(now()-s.gear_at).count():-1LL,s.motion_state(),s.ratio_count,s.interpolate?"true":"false",s.cal_parity?"true":"false",s.drive_mode,s.cal_parity?s.cal_gear.fraction(s.shift_duration):0.,s.cal_parity?s.cal_gear.direction:0,s.hu_imu.accel_at>=0?(long long)((t-s.hu_imu.accel_at)*1000):-1LL,s.hu_imu.gyro_at>=0?(long long)((t-s.hu_imu.gyro_at)*1000):-1LL,s.imu_axis,(s.advanced&&s.armed&&s.imu_used&&std::isfinite(s.imu_forward(t)))?"true":"false");return b;}

extern "C" const char* vd_sensor_status(){static char b[2400];auto t=secs();size_t n=0;auto append=[&](const char* format,auto... args){if(n>=sizeof b)return;int len=std::snprintf(b+n,sizeof b-n,format,args...);if(len>0)n+=std::min(size_t(len),sizeof b-n);};auto &a=s.native;append("{\"auto_axis\":%d,\"confidence\":%.3f,\"bias_ms2\":%.3f,\"fit_age_ms\":%lld,\"calibration_pairs\":%zu,\"pitch_deg\":",a.axis,a.score,a.bias,a.fit_at>=0?(long long)((t-a.fit_at)*1000):-1LL,a.n);if(a.pitch_fresh(t))append("%.3f",a.pitch);else append("null");append(",\"roll_deg\":");if(a.roll_ok&&a.meter[2].fresh(t,2))append("%.3f",a.roll);else append("null");append(",\"parking_brake\":%s,\"parking_assist_active\":%s,\"steering_deg\":",a.meter[7].at<0?"null":a.brake?"true":"false",s.parking_assist&&a.parking(t,s.kph)?"true":"false");if(a.steering_ok&&a.meter[14].fresh(t,2))append("%.2f",a.steering);else append("null");append(",\"wheel_kph\":[");if(a.meter[14].fresh(t,2))for(unsigned j=0;j<a.wheels;++j)append("%s%.2f",j?",":"",a.wheel[j]);append("],\"satellites_used\":%d,\"meters\":{",a.meter[21].fresh(t,10)?a.satellites:-1);bool first=true;for(unsigned id:{1,2,3,4,7,8,11,13,14,19,20,21}){auto &m=a.meter[id];append("%s\"%u\":[%llu,%llu,%lld,%.2f]",first?"":",",id,(unsigned long long)m.samples,(unsigned long long)m.invalid,m.age(t),m.hz(t));first=false;}append("}}");return b;}
