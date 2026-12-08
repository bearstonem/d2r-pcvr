#pragma once
#include "grip_aim.h"
#include <mutex>

namespace framevr::gripsurface {
struct Ray { math::Vec origin{},direction{}; uint64_t session=0,stamp=0; int hand=-1; };
struct Hit { Ray ray{}; math::Vec point{}; bool valid=false; };
inline bool Matches(const Ray& now,const Ray& old) {
    const auto a=now.origin-old.origin;
    return now.session&&now.session==old.session&&now.hand==old.hand&&
        now.stamp>=old.stamp&&now.stamp-old.stamp<100&&
        a.x*a.x+a.y*a.y+a.z*a.z<1.f&&
        math::Dot(now.direction,old.direction)>.999f;
}
inline std::mutex mutex;
inline Ray requested;
inline Hit latest;
inline void Request(const Ray& ray){std::lock_guard lock(mutex);requested=ray;}
inline Ray Requested(){std::lock_guard lock(mutex);return requested;}
inline void Publish(const Hit& hit){std::lock_guard lock(mutex);latest=hit;}
inline bool Point(const Ray& ray,math::Vec& point){
    std::lock_guard lock(mutex);
    if(!latest.valid||!Matches(ray,latest.ray))return false;
    point=latest.point;return true;
}
}
