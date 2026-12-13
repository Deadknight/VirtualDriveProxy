#pragma once
#include <array>
#include <cmath>
#include <algorithm>
namespace vd {
struct HuImu {
 std::array<double,3> accel{},gyro{};double accel_at=-1,gyro_at=-1;
 void reset(){*this={};}
 bool put(bool angular,const std::array<double,3>& v,double t){if(!std::isfinite(t))return false;for(double x:v)if(!std::isfinite(x)||std::abs(x)>(angular?20.:30.))return false;if(angular){gyro=v;gyro_at=t;}else{accel=v;accel_at=t;}return true;}
 double forward(int axis,double now,double speed,double derivative)const{if(axis==0||std::abs(axis)>3||accel_at<0||now<accel_at||now-accel_at>.20||speed<1.)return NAN;double a=accel[std::abs(axis)-1]*(axis<0?-1.:1.);if(std::abs(a)>9.||std::abs(a-derivative)>3.5)return NAN;if(gyro_at>=0&&now>=gyro_at&&now-gyro_at<=.2&&std::hypot(gyro[0],gyro[1],gyro[2])>.8)return NAN;return a;}
};
}
