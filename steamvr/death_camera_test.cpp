#include "death_camera.h"
#include "death_look.h"
#include <cassert>
#include <cstdio>
using namespace framevr;using namespace deathcam;
namespace {
float Angle(float a,float b){return std::fabs(std::remainder(a-b,6.2831853f));}
// Where the camera looks (yaw, pitch) at the killer's head from its point.
void Toward(const Camera& c,Vec killer,float upm,float& yaw,float& pitch) {
    const Vec d=killer+Vec{0,Camera::HeadM*upm,0}-c.Eye();
    yaw=std::atan2(-d.x,-d.z);pitch=std::atan2(d.y,std::hypot(d.x,d.z));
}
}
int main(){
 const math::Quat head{0,0,0,1};const float upm=1;
 // The lift leaves at once and is done inside LiftMs; the ceiling holds it from the start.
 {Camera c;Target none{};
  c.Step(1,1000,{},head,0,1.7f,upm,10,none);
  assert(c.active&&c.height==1.7f);
  c.Step(1,1100,{},head,0,1.7f,upm,10,none);
  const float rise=Camera::RiseM*upm-1.7f;
  assert(c.height-1.7f>.35f*rise);   // a third of the way in a tenth of a second
  float last=c.height,lastStep=1e9f;
  for(uint64_t at=1110;at<=1000+Camera::LiftMs;at+=10){
   c.Step(1,at,{},head,0,1.7f,upm,10,none);
   assert(c.height>=last&&c.height-last<=lastStep+1e-4f);   // rising, never faster than the step before
   lastStep=c.height-last;last=c.height;
  }
  assert(std::fabs(c.height-Camera::RiseM*upm)<1e-3f);
  c.Step(1,1800,{},head,0,1.7f,upm,2.1f,none);assert(c.height<=2.1f);   // a lower ceiling at once
  // With no killer it looks down at the corpse, no further than LowestPitch.
  for(uint64_t at=1810;at<3000;at+=10)c.Step(1,at,{},head,0,1.7f,upm,10,none);
  assert(std::fabs(c.pitch-Camera::LowestPitch)<.02f&&!c.following&&c.pull==math::Vec{});}
 // With a killer: drawn back from it, and the look handed over to it within about a second.
 {Camera c;Target t{1,1000,42,{0,0,-8}};
  c.Step(1,1000,{},head,0,1.7f,upm,10,t);
  float maxRate=0,lastYaw=c.yaw,lastPitch=c.pitch;
  for(uint64_t at=1011;at<=2600;at+=11){
   t.at=at;c.Step(1,at,{},head,0,1.7f,upm,10,t);
   maxRate=std::max({maxRate,Angle(c.yaw,lastYaw)/.011f,std::fabs(c.pitch-lastPitch)/.011f});
   lastYaw=c.yaw;lastPitch=c.pitch;
   if(at<1000+Camera::FocusDelayMs)assert(!c.following);
   if(at==1000+11*114){float y,p;Toward(c,t.position,upm,y,p);assert(Angle(c.yaw,y)<.05f&&std::fabs(c.pitch-p)<.05f);}   // on the killer by 1.25 s
  }
  assert(c.following&&maxRate<=Camera::MaxRate+1e-3f);
  assert(c.pull.z>.99f*Camera::PullBackM*upm&&std::fabs(c.pull.x)<1e-4f);   // away from the killer (it is at -z)
  float yaw,pitch;Toward(c,t.position,upm,yaw,pitch);
  assert(Angle(c.yaw,yaw)<.03f&&std::fabs(c.pitch-pitch)<.03f);
  // Small drift: the camera holds still.
  const float heldYaw=c.yaw,heldPitch=c.pitch;
  t.position={.8f,0,-8};
  for(uint64_t at=2611;at<3200;at+=11){t.at=at;c.Step(1,at,{},head,0,1.7f,upm,10,t);}
  assert(Angle(c.yaw,heldYaw)<1e-3f&&std::fabs(c.pitch-heldPitch)<1e-3f);
  // Darting about anywhere in view, even far off the middle (a fast lancer): the view never moves.
  for(uint64_t at=3211,n=0;at<7000;at+=11,++n){
   t.at=at;t.position={(n/14)%2?4.f:-4.f,0,(n/9)%2?-5.f:-10.f};
   c.Step(1,at,{},head,0,1.7f,upm,10,t);
   assert(c.InView(t.position)&&Angle(c.yaw,heldYaw)<1e-3f&&std::fabs(c.pitch-heldPitch)<1e-3f);
  }
  // Running out of view: re-framed in one smooth turn once it has left completely, then still again.
  lastYaw=c.yaw;lastPitch=c.pitch;maxRate=0;bool left=false;
  for(uint64_t at=7011;at<10000;at+=11){
   const float s=std::min(1.f,float(at-7011)*.001f/2.f);   // 2 s run, about 6 m/s
   t.at=at;t.position={12*s,0,-8+8*s};
   const bool shown=c.InView(t.position)||c.InView(t.position+Vec{0,Camera::HeadM*upm,0});
   c.Step(1,at,{},head,0,1.7f,upm,10,t);
   if(!left&&shown)assert(Angle(c.yaw,lastYaw)<1e-4f);   // no turn while any of it still shows
   left=left||!shown;
   maxRate=std::max({maxRate,Angle(c.yaw,lastYaw)/.011f,std::fabs(c.pitch-lastPitch)/.011f});
   lastYaw=c.yaw;lastPitch=c.pitch;
  }
  assert(left&&maxRate<=Camera::ReframeRate+1e-3f);
  Toward(c,t.position,upm,yaw,pitch);
  assert(Angle(c.yaw,yaw)<.03f&&std::fabs(c.pitch-pitch)<.03f&&!c.reframing);
  // Darting back in view after the re-frame: still again.
  const float settledYaw=c.yaw;
  for(uint64_t at=10011;at<11000;at+=11){t.at=at;t.position={12.f+((at/150)%2?2.f:-2.f),0,0};c.Step(1,at,{},head,0,1.7f,upm,10,t);}
  assert(Angle(c.yaw,settledYaw)<.012f&&!c.reframing);   // only the last of the settle
  // A stale killer: the view holds.
  const float still=c.yaw;
  for(uint64_t at=11011;at<11700;at+=11)c.Step(1,at,{},head,0,1.7f,upm,10,t);
  assert(Angle(c.yaw,still)<1e-3f&&!c.following);
  assert(!Fresh(t,2,11000)&&!Fresh(t,1,11700)&&!Fresh(t,1,t.at-1));}
 // A long frame (a hitch) never throws the view: the follow is exact for any frame time.
 {Camera c;Target t{1,1000,7,{6,0,0}};
  c.Step(1,1000,{},head,0,1.7f,upm,10,t);
  for(uint64_t at=1100;at<=3000;at+=100){t.at=at;c.Step(1,at,{},head,0,1.7f,upm,10,t);assert(std::isfinite(c.yaw+c.pitch));}
  float yaw,pitch;Toward(c,t.position,upm,yaw,pitch);
  assert(Angle(c.yaw,yaw)<.05f);}
 // A new session starts over at the new corpse.
 {Camera c;c.Step(1,1000,{},head,0,1.7f,upm,10,{});c.Reset();assert(!c.active);
  c.Step(2,7000,{5,3,7},head,1,1.7f,upm,10,{});
  assert(c.session==2&&c.anchor==math::Vec({5,3,7})&&c.yaw==1);}
 // The viewer may freely turn their head relative to the captured neutral pose.
 {Camera d;const auto initial=math::Yaw(.6f);
  const auto base=d.Step(1,1000,{},initial,.6f,1.7f,1,3,{});
  assert(std::fabs(math::Heading(math::Multiply(base,math::Yaw(.8f)))-.8f)<.001f);}
 // The death screen's look: ramps in quickly, never backwards, and settles at full.
 {using namespace deathlook;
  assert(Ramp(0)==0&&Ramp(RampS)==1&&Ramp(10)==1&&Ramp(.2f*RampS)>.45f);
  for(float t=0;t<RampS;t+=.05f)assert(Ramp(t+.05f)>=Ramp(t));
  assert(Darken>0&&Darken<1&&Lift>0&&Lift<Darken);}
 std::puts("Death camera: fast lift, ceiling, pull-back, hand-over to the killer, held while in view, re-frame once out of view, rate limit, hitches, stale targets, reset, head freedom and the death screen's look passed");
}
