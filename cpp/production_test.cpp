#include "core.hpp"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <thread>
#include <vector>
#include <algorithm>
#include <cstdlib>
using B=std::vector<unsigned char>;
B var(unsigned x){B b;while(x>=128){b.push_back((x&127)|128);x>>=7;}b.push_back(x);return b;}
void add(B& b,B v){b.insert(b.end(),v.begin(),v.end());}
B u(unsigned n,unsigned v){B b=var(n*8);add(b,var(v));return b;}
B msg(unsigned n,B v){B b=var(n*8+2);add(b,var(v.size()));add(b,v);return b;}
B service(unsigned id,unsigned kind,unsigned codec=1,unsigned channels=2){B f=u(1,48000);add(f,u(2,16));add(f,u(3,channels));B sink=u(1,codec);add(sink,u(2,kind));add(sink,msg(3,f));B s=u(1,id);add(s,msg(3,sink));return msg(1,s);}
B discovery(unsigned codec=1,unsigned channels=2){B b=service(4,3,codec,channels);add(b,service(5,1));add(b,service(6,4));B s=u(1,2);add(s,msg(2,{}));add(b,msg(1,s));return b;}
B packet(unsigned id,B body){B b{(unsigned char)(id>>8),(unsigned char)id};add(b,body);return b;}
int send(unsigned ch,unsigned id,B b,int hu=1,unsigned flags=3){B p=packet(id,b);return vd_packet(hu,ch,flags,id,p.data(),p.size());}
void init(unsigned codec=1){vd_reset();vd_set_bench(1);send(0,6,discovery(codec));send(4,32768,u(1,1));B st=u(1,1);add(st,u(2,0));send(4,32769,st);send(0,19,u(1,1));send(2,32771,msg(3,u(1,20000)));}
B audio(unsigned i){B b=packet(0,B(8+480*4));b[8]=i>>8;b[9]=i;for(size_t j=10;j<b.size();j+=2){b[j]=0xe8;b[j+1]=0x03;}return b;}

#ifdef VD_TEST_CLOCK
extern "C" void vd_test_advance_ms(long long ms);
static void advance(long long ms){vd_test_advance_ms(ms);}
#else
static void advance(long long ms){std::this_thread::sleep_for(std::chrono::milliseconds(ms));}
#endif
void session(unsigned channels=2){send(0,6,discovery(1,channels));send(4,32768,u(1,1));B st=u(1,1);add(st,u(2,0));send(4,32769,st);send(0,19,u(1,1));}
void speed(){send(2,32771,msg(3,u(1,20000)));}
int pcm(unsigned i){B p=audio(i),b=p;int changed=vd_packet(1,4,3,0,p.data(),p.size());assert(p.size()==b.size()&&std::equal(p.begin(),p.begin()+10,b.begin()));if(!changed)assert(p==b);return changed;}
bool state(const char* x){return std::strstr(vd_runtime_status(),x)!=nullptr;}
int main(){
 vd_reset();vd_set_bench(1);vd_set_setting(5,1);vd_set_setting(2,0);vd_set_production(1,1);session();
 assert(!vd_arm()&&!vd_hold()&&!vd_arm_tone());assert(!pcm(1));speed();assert(pcm(2));assert(state("playing"));assert(std::strstr(vd_audio_status(),"\"synthetic_active\":false"));
 // Strict real-speed freshness even when bench hold and test speed are configured.
 advance(2100);assert(!pcm(3));assert(state("waiting-speed"));speed();assert(pcm(4));
 send(0,19,u(1,3));assert(!pcm(5));send(0,19,u(1,1));speed();assert(pcm(6));
 send(5,0,{});assert(!pcm(7));speed();assert(!pcm(8));send(0,19,u(1,1));assert(pcm(9));
 vd_stop();assert(!pcm(10));assert(state("paused"));assert(vd_resume());assert(pcm(11));
 // Invalid profile remains blocked even after focus recovers.
 vd_set_profile_valid(0);send(0,19,u(1,1));assert(!pcm(12));vd_set_profile_valid(1);assert(pcm(13));
 send(0,15,{});assert(!pcm(14));session();assert(!pcm(15));speed();assert(pcm(16));
 B fragment=audio(17),orig=fragment;assert(!vd_packet(1,4,1,0,fragment.data(),fragment.size())&&fragment==orig);assert(pcm(18));assert(pcm(19));
 // Duplicate PTS must not be forwarded as a modified frame, but must not latch a block.
 assert(!pcm(19));assert(pcm(20));
 // Production never uses bench music mute or the old bench gain.
 assert(state("\"production_music\":100"));vd_set_setting(31,0);assert(state("\"production_music\":60"));vd_set_setting(30,100);assert(state("\"production_gain\":65"));
 // Reduced synthesis rate (render-rate 16000 => divisor 3) still mixes continuously at the media rate.
 {vd_reset();vd_set_setting(60,3);vd_set_production(1,1);session();speed();int mixed=0;for(unsigned i=200;i<260;++i){if(i%20==0)speed();mixed+=pcm(i);}assert(mixed>=58);assert(state("playing"));
  assert(std::strstr(vd_audio_status(),"\"nonfinite_samples\":0"));vd_set_setting(60,1);std::puts("PASS: reduced render rate with upsampling");}
 #ifdef VD_TEST_CLOCK
 // Transient protection releases by itself; no new focus notification is needed.
 {vd_reset();vd_set_production(1,1);B d=discovery();B ps=u(1,7);add(ps,msg(10,{}));add(d,msg(1,ps));send(0,6,d);send(4,32768,u(1,1));B st=u(1,1);add(st,u(2,0));send(4,32769,st);send(0,19,u(1,1));speed();
  unsigned i=100;assert(pcm(i++));
  send(0,24,u(1,1));assert(pcm(i++));                       // call availability is not a call
  send(7,32769,u(2,4));assert(pcm(i++));                    // phone status without calls
  B bad=audio(i);assert(!vd_packet(1,4,1,0,bad.data(),bad.size()));++i;assert(pcm(i++)); // fragment does not latch
  assert(!pcm(i-1));assert(pcm(i++));                       // duplicate PTS skipped only
  send(5,0,{});assert(!pcm(i++));advance(1500);speed();assert(!pcm(i++));advance(1100);speed();assert(pcm(i++));assert(state("playing"));
  send(0,17,u(1,1));advance(5000);speed();assert(!pcm(i++));assert(state("safe-bypass"));
  send(0,19,u(1,1));speed();assert(!pcm(i++));               // focus does not override voice session
  send(0,17,u(1,2));speed();assert(!pcm(i++));advance(1100);speed();assert(pcm(i++));
  B call=msg(1,u(1,1));send(7,32769,call);advance(5000);speed();assert(!pcm(i++));
  send(7,32769,u(2,4));speed();assert(!pcm(i++));advance(1100);speed();assert(pcm(i++));
  std::puts("PASS: transient protection auto-release, call availability, phone status, voice session, fragment/PTS no latch");}
 #endif
 vd_reset();vd_set_production(1,0);session();speed();assert(!pcm(1));assert(vd_resume());assert(pcm(2));
 #ifdef VD_TEST_CLOCK
 for(unsigned i=3;i<70;++i){advance(1000);speed();assert(pcm(i));}assert(state("playing"));
 #endif
 std::puts("PASS: production auto start, synthetic isolation, stale recovery, focus and protected channel, pause/resume, invalid profile, session reset, fragment and PTS fail-open, limits");
 #ifdef VD_MOCK_RENDERER
 extern int vd_mock_fault;
 for(int fault=1;fault<=3;++fault){vd_reset();vd_mock_fault=fault;vd_set_production(1,1);session();speed();assert(!pcm(1));assert(state("safe-bypass"));assert(state("\"renderer_failures\":1"));vd_mock_fault=0;}
 std::puts("PASS: injected renderer creation, input and nonfinite faults preserve original packet");
 #endif
 // Change-driven gear remains known across fresh speed samples; no invented P at zero.
 vd_reset();vd_set_production(1,1);session();speed();vd_set_sources(0,2);
 double ratios[]={4.7,3.13,2.1,1.67,1.28,1.0,.84,.67};vd_set_ratios_n(ratios,8);
 send(2,32771,msg(8,u(1,8)));assert(pcm(1));assert(std::strstr(vd_status(),"\"gear\":8"));
 advance(2200);speed();assert(pcm(2));assert(std::strstr(vd_status(),"\"gear\":8"));
 assert(std::strstr(vd_motion_status(),"\"real_gear\":8"));
 send(2,32772,u(1,8));assert(std::strstr(vd_motion_status(),"\"real_gear\":-1"));
 send(2,32771,msg(3,u(1,0)));assert(std::strstr(vd_motion_status(),"stationary"));
 send(2,32771,msg(8,u(1,101)));assert(std::strstr(vd_motion_status(),"park"));
 speed();assert(std::strstr(vd_motion_status(),"moving"));assert(std::strstr(vd_motion_status(),"\"real_gear\":-1"));
 advance(2100);assert(std::strstr(vd_motion_status(),"unknown"));
 std::puts("PASS: 8-speed real gear, change-driven latch, sensor error, stationary vs park, contradictory park, stale unknown");
 // Output controls: keep channel format, explicit can-duck only, protected events still fail open.
 vd_reset();vd_set_production(1,1);vd_set_setting(35,250);vd_set_setting(36,1);vd_set_setting(37,65);session();speed();
 assert(state("\"overboost_percent\":200"));assert(state("\"stereo_active\":true"));
 B stereo=audio(1);assert(vd_packet(1,4,3,0,stereo.data(),stereo.size()));bool split=false;for(size_t j=10;j+3<stereo.size();j+=4)split|=stereo[j]!=stereo[j+2]||stereo[j+1]!=stereo[j+3];assert(split);
 send(0,19,u(1,4));assert(state("\"ducked\":true"));assert(pcm(2));send(0,19,u(1,1));assert(state("\"ducked\":false"));assert(pcm(3));
 send(5,0,{});assert(!pcm(4));send(0,19,u(1,4));assert(!pcm(5));send(0,19,u(1,1));assert(pcm(6));
 send(0,19,u(1,4));vd_set_setting(38,0);assert(!pcm(7));send(0,19,u(1,1));assert(pcm(8));
 std::puts("PASS: overboost clamp, stereo samples, explicit can-duck and recovery, protected channel, disabled duck");
 // Verify low-amplitude boost quantitatively and mono fallback using deterministic mock audio.
 #ifdef VD_MOCK_RENDERER
 auto level=[](int boost,bool stereo,unsigned channels,int spatial=0,int mix=100){
   vd_reset();vd_set_production(1,1);vd_set_setting(32,0);vd_set_setting(35,boost);vd_set_setting(36,stereo);vd_set_setting(47,spatial);vd_set_setting(46,mix);session(channels);speed();
   for(unsigned i=1;i<=50;++i)assert(pcm(i));
   auto text=vd_audio_status();auto value=std::strstr(text,"\"motor_rms\":");assert(value);return std::strtod(value+12,nullptr);
 };
 double base_level=level(100,false,2),boost_level=level(200,false,2);
 assert(base_level>0&&boost_level/base_level>1.95&&boost_level/base_level<2.05);
 double mono_level=level(100,false,1),mono_width=level(100,true,1);
 assert(std::abs(mono_level-mono_width)<1e-7);assert(state("\"stereo_active\":false"));
 double mix_level=level(100,false,2,0,55);assert(mix_level/base_level>.53&&mix_level/base_level<.57);
 double spatial_mono=level(100,true,1,1);assert(std::abs(spatial_mono-mono_level)<1e-7);assert(state("\"spatial_active\":false"));
 double spatial_level=level(100,true,2,1);assert(spatial_level>0&&state("\"spatial_active\":true"));
 std::puts("PASS: spatial activation, mono fallback, background mix 55%, boost");
 std::puts("PASS: mock low-amplitude 2x boost and mono fallback");
 #endif
 vd_reset();vd_set_production(1,1);vd_set_setting(40,1);vd_set_setting(41,4);session();speed();assert(pcm(1));assert(std::strstr(vd_motion_status(),"\"cal_gearbox\":true"));assert(std::strstr(vd_motion_status(),"\"drive_mode\":4"));advance(2100);assert(!pcm(2));speed();assert(pcm(3));
 std::puts("PASS opt-in CAL gearbox render and stale speed bypass");
 // Native sensor batch parser: optional fields, signed int32, passive only, reset/error.
 vd_reset();vd_set_production(1,1);vd_set_advanced(1);vd_set_setting(43,4);vd_set_setting(44,1);vd_set_setting(45,1);session();
 B compass=u(1,90000000);add(compass,u(2,5000000));add(compass,u(3,0));
 B batch=msg(2,compass);add(batch,msg(7,u(1,1)));B dr=u(1,123);add(dr,u(2,1000));add(dr,u(2,2000));add(batch,msg(14,dr));add(batch,msg(21,u(1,8)));add(batch,msg(3,u(1,0)));
 assert(!send(2,32771,batch));assert(std::strstr(vd_sensor_status(),"\"pitch_deg\":5.000"));assert(std::strstr(vd_sensor_status(),"\"parking_assist_active\":true"));assert(std::strstr(vd_sensor_status(),"\"wheel_kph\":[3.60,7.20]"));assert(std::strstr(vd_sensor_status(),"\"satellites_used\":8"));assert(pcm(1));
 speed();assert(std::strstr(vd_sensor_status(),"\"parking_brake\":null"));send(2,32772,u(1,2));assert(std::strstr(vd_sensor_status(),"\"pitch_deg\":null"));
 B a=u(1,0);add(a,u(2,static_cast<unsigned>(-1000)));add(a,u(3,9800));send(2,32771,msg(19,a));assert(std::strstr(vd_sensor_status(),"\"19\":[1,0,"));send(2,32771,msg(19,u(1,0)));assert(std::strstr(vd_sensor_status(),"\"19\":[1,1,-1,"));
 send(2,32771,msg(21,u(1,5)),0);assert(std::strstr(vd_sensor_status(),"\"satellites_used\":8"));advance(2100);assert(!pcm(2));session();assert(std::strstr(vd_sensor_status(),"\"19\":[0,0,-1,"));
 std::puts("PASS native sensor packet parsing, error/reset, wrong leg, stale speed bypass");
 const char* ids[]={"city_14","four_cyl_sport","three_cyl_turbo","hot_hatch_turbo","hot_hatch_na","five_cyl_turbo","inline_six","v6_gt","flat_six","boxer_four_turbo","v8_cross_plane","v10_open","v12","diesel_four","retro_coupe","v8_supercharged","carb_twin_cam","twin_rotor_13","vr6_golf","w12_continental","w16_hypercar","v16_cadillac","two_stroke_triple"};
 for(auto id:ids){vd_reset();vd_set_engine(id,nullptr,0,6000,0);vd_set_production(1,1);session();speed();unsigned changed=0;for(unsigned i=1;i<=50;++i)changed+=pcm(i);assert(changed>0);assert(std::strstr(vd_audio_status(),"\"nonfinite_samples\":0"));std::printf("PASS render %s: %u/50 changed\n",id,changed);}
}
