#include "core.hpp"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <thread>
#include <vector>
#include <algorithm>
using B=std::vector<unsigned char>;
B var(unsigned x){B b;while(x>=128){b.push_back((x&127)|128);x>>=7;}b.push_back(x);return b;}
void add(B& b,B v){b.insert(b.end(),v.begin(),v.end());}
B u(unsigned n,unsigned v){B b=var(n*8);add(b,var(v));return b;}
B msg(unsigned n,B v){B b=var(n*8+2);add(b,var(v.size()));add(b,v);return b;}
B service(unsigned id,unsigned kind,unsigned codec=1){B f=u(1,48000);add(f,u(2,16));add(f,u(3,2));B sink=u(1,codec);add(sink,u(2,kind));add(sink,msg(3,f));B s=u(1,id);add(s,msg(3,sink));return msg(1,s);}
B discovery(unsigned codec=1){B b=service(4,3,codec);add(b,service(5,1));add(b,service(6,4));B s=u(1,2);add(s,msg(2,{}));add(b,msg(1,s));return b;}
B packet(unsigned id,B body){B b{(unsigned char)(id>>8),(unsigned char)id};add(b,body);return b;}
int send(unsigned ch,unsigned id,B b,int hu=1,unsigned flags=3){B p=packet(id,b);return vd_packet(hu,ch,flags,id,p.data(),p.size());}
void init(unsigned codec=1){vd_reset();vd_set_bench(1);send(0,6,discovery(codec));send(4,32768,u(1,1));B st=u(1,1);add(st,u(2,0));send(4,32769,st);send(0,19,u(1,1));send(2,32771,msg(3,u(1,20000)));}
B audio(unsigned i){B b=packet(0,B(8+480*4));b[8]=i>>8;b[9]=i;for(size_t j=10;j<b.size();j+=2){b[j]=0xe8;b[j+1]=0x03;}return b;}
int main(){init();auto p=audio(1),base=p;assert(!vd_packet(1,4,3,0,p.data(),p.size())&&p==base);assert(vd_arm());unsigned changed=0;for(unsigned i=1;i<=100;++i){if(i%20==0)send(2,32771,msg(3,u(1,20000)));p=audio(i);base=p;assert(vd_packet(1,4,3,0,p.data(),p.size()));assert(p.size()==base.size()&&std::equal(p.begin(),p.begin()+10,base.begin()));changed+=p!=base;}assert(changed>90);std::puts(vd_status());p=audio(101);base=p;assert(!vd_packet(0,4,3,0,p.data(),p.size())&&p==base);assert(!vd_packet(1,5,3,0,p.data(),p.size())&&p==base);assert(!vd_packet(1,4,3,0,p.data(),p.size())&&p==base);init(2);assert(!vd_arm());init();assert(vd_arm());p=audio(1);base=p;assert(!vd_packet(1,4,1,0,p.data(),p.size())&&p==base);assert(!vd_packet(1,4,3,0,p.data(),p.size())&&p==base);init();assert(vd_arm());std::this_thread::sleep_for(std::chrono::milliseconds(2100));assert(!vd_packet(1,4,3,0,p.data(),p.size())&&p==base);init();assert(vd_hold());assert(vd_arm());std::this_thread::sleep_for(std::chrono::milliseconds(2100));p=audio(1);assert(vd_packet(1,4,3,0,p.data(),p.size()));init();assert(vd_arm());send(0,19,u(1,3));base=p;assert(!vd_packet(1,4,3,0,p.data(),p.size())&&p==base);init();assert(vd_arm());send(0,15,{});assert(!vd_packet(1,4,3,0,p.data(),p.size())&&p==base);init();assert(vd_arm());p=audio(1);assert(vd_packet(1,4,3,0,p.data(),p.size()));
assert(!vd_shift(1));vd_set_manual(1);assert(vd_manual_active());assert(vd_shift(1));assert(!vd_shift(1));assert(std::strstr(vd_status(),"\"manual\":true"));vd_set_sources(0,1);assert(!vd_manual_active());
B batch=msg(3,u(1,20000));add(batch,msg(4,u(1,2500000)));add(batch,msg(8,u(1,4)));send(2,32771,batch);vd_set_sources(1,1);p=audio(2);assert(vd_packet(1,4,3,0,p.data(),p.size()));assert(std::strstr(vd_status(),"\"gear\":4"));
vd_set_sources(0,2);send(2,32771,msg(3,u(1,0)));send(2,32771,msg(8,u(1,101)));assert(!vd_manual_active());vd_stop();assert(!vd_manual_active());
init();assert(vd_hold());assert(vd_arm_tone());p=audio(1);base=p;assert(vd_packet(1,4,3,0,p.data(),p.size())&&p!=base);assert(std::strstr(vd_audio_status(),"\"tone\":true"));assert(std::strstr(vd_audio_status(),"\"rendered\":1"));assert(std::strstr(vd_audio_status(),"\"unchanged\":0"));vd_stop();assert(std::strstr(vd_audio_status(),"\"tone\":false"));assert(std::strstr(vd_audio_status(),"\"rendered\":1"));
init();vd_set_gain(150);assert(std::strstr(vd_status(),"\"gain\":100"));vd_set_setting(5,1);vd_set_setting(6,50);vd_set_setting(7,50);vd_set_setting(2,0);vd_set_setting(9,0);vd_set_engine("v10_open",nullptr,0,8500,0);assert(!vd_manual_active());assert(vd_arm());p=audio(1);assert(vd_packet(1,4,3,0,p.data(),p.size()));assert(std::strstr(vd_audio_status(),"\"synthetic_active\":true"));assert(std::strstr(vd_audio_status(),"\"effective_speed_kph\":50.0"));assert(std::strstr(vd_audio_status(),"\"music_percent\":0"));assert(std::strstr(vd_audio_status(),"\"preset\":\"v10_open\""));vd_set_bench(0);assert(!vd_arm());assert(std::strstr(vd_audio_status(),"\"synthetic_active\":false"));
init();vd_set_setting(5,1);send(0,6,discovery());assert(!vd_arm());send(4,32768,u(1,1));B setup2=u(1,1);add(setup2,u(2,0));send(4,32769,setup2);send(0,19,u(1,1));assert(vd_arm());assert(!vd_manual_active());send(0,19,u(1,3));assert(std::strstr(vd_status(),"\"armed\":false"));
std::puts("PASS: config bounds, synthetic speed without real sensor, explicit arm and focus gates");
std::puts("PASS: diagnostic tone, PCM changed, metrics retained after stop");
std::puts("PASS: manual/auto, bounded shift, real gear, hybrid park, arm gate");std::puts("PASS: actual Revforge, 100 PCM frames, original header/length, wrong leg, guidance, AAC, fragments, stale speed, focus loss, disconnect");}
