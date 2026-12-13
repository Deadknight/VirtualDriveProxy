#pragma once
#include <cstddef>
#include <cmath>
#include <limits>
inline int vd_mock_fault=0;
struct revforge_sound{double phase=0;};struct revforge_error{};
struct revforge_sound_input{size_t size;double time_s;float rpm,load,throttle,boost;int gear;float clutch,speed_ms;};
constexpr int REVFORGE_OK=0,REVFORGE_LISTENER_OUTSIDE=0;
inline revforge_sound* revforge_sound_create(const char*,unsigned,revforge_error*){return vd_mock_fault==1?nullptr:new revforge_sound;}
inline void revforge_sound_destroy(revforge_sound* s){delete s;}
inline void revforge_sound_set_virtualdrive_mix(revforge_sound*,const float*){}
inline void revforge_sound_set_listener(revforge_sound*,int){}
inline void revforge_sound_set_volume(revforge_sound*,float){}
inline int revforge_sound_set_input(revforge_sound*,revforge_sound_input*){return vd_mock_fault==2?1:0;}
inline void revforge_sound_render(revforge_sound* s,float* p,float*,unsigned n){for(unsigned i=0;i<n;i++){p[i]=vd_mock_fault==3?std::numeric_limits<float>::quiet_NaN():.3f*std::sin(s->phase);s->phase+=.05;}}
inline revforge_sound* revforge_sound_create_json(const char*,size_t,unsigned,revforge_error*){return vd_mock_fault==1?nullptr:new revforge_sound;}
