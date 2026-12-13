#pragma once
#include <cstdint>
#include <cstddef>
extern "C" {
// All state is local to this component. Return 1 only for a length-preserving replacement.
void vd_reset();
int vd_set_profile(double m,double p,double z,double cd,double rr,double e,int abc,double a,double b,double c);
void vd_set_advanced(int on);
void vd_set_bench(int enabled);
void vd_set_production(int enabled,int automatic);
void vd_set_profile_valid(int ok);
int vd_resume();
const char* vd_runtime_status();
int vd_arm();
int vd_arm_tone();
const char* vd_audio_status();
int vd_hold();
void vd_stop();
void vd_set_gain(int percent);
void vd_set_setting(int id,int value);
void vd_set_ratios(const double* ratios);
void vd_set_ratios_n(const double* ratios,size_t n);
const char* vd_motion_status();
const char* vd_sensor_status();
void vd_set_engine(const char* id,const char* json,size_t len,double redline,double boost);
void vd_set_manual(int enabled);
void vd_set_sources(int rpm,int gear);
int vd_manual_active();
int vd_shift(int delta);
int vd_packet(int hu, unsigned channel,unsigned flags,unsigned id, unsigned char* data, size_t size);
const char* vd_status();
}
