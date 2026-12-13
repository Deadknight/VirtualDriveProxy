package com.virtualdrive.engine
enum class Source { CAR,GPS }
data class Motion(val kph:Double,val atMs:Long,val source:Source=Source.CAR,val acceleration:Double?=null,val throttle:Double?=null)
fun main(){ val v=VehiclePhysics();val c=PhysicsConfig();val t=VirtualThrottle();for(i in 0..200){val ms=i*10L;val kph=if(ms<1000)36.0 else 43.2;val sampleAt=if(ms<1000)0L else 1000L;val r=t.update(Motion(kph,sampleAt),ms,.01,v,c,grade=GradeSample(.04,0,"HU"));if(i%10==0)println(listOf(ms,r.throttle,r.acceleration,r.forceN,r.powerKw,r.braking,r.referenceAccel).joinToString(","))}}
