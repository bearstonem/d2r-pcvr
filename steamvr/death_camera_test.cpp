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
  // Walked off the middle: re-framed in one smooth turn, then still again.
  t.position={5,0,-6};
  for(uint64_t at=3211;at<4400;at+=11){t.at=at;c.Step(1,at,{},head,0,1.7f,upm,10,t);}
  Toward(c,t.position,upm,yaw,pitch);
  assert(Angle(c.yaw,yaw)<.03f&&std::fabs(c.pitch-pitch)<.03f);
  // A stale killer: the view holds.
  const float still=c.yaw;
  for(uint64_t at=4411;at<5100;at+=11)c.Step(1,at,{},head,0,1.7f,upm,10,t);
  assert(Angle(c.yaw,still)<1e-3f&&!c.following);
  assert(!Fresh(t,2,4400)&&!Fresh(t,1,5100)&&!Fresh(t,1,4300));}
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
 // The death screen's look: ramps in, and the spirit's wisps rise from the corpse and are gone in a few seconds.
 {using namespace deathlook;
  assert(Ramp(0)==0&&Ramp(RampS)==1&&Ramp(.2f*RampS)>.45f);
  for(float t=0;t<RampS;t+=.05f)assert(Ramp(t+.05f)>=Ramp(t));
  const Vec corpse{10,2,-4};const float u=3;
  for(int i=0;i<Wisps;++i) {
   float lastY=-1e9f,peak=0;
   for(float t=0;t<8;t+=.02f) {
    const auto w=WispAt(i,t,corpse,u);
    assert(w.alpha>=0&&w.alpha<=.56f&&std::isfinite(w.radius));
    if(w.alpha>0){assert(w.at.y>corpse.y&&w.at.y>=lastY-1e-4f);lastY=w.at.y;peak=std::max(peak,w.alpha);   // always rising, above the body
     assert(std::hypot(w.at.x-corpse.x,w.at.z-corpse.z)<.5f*u);}                                          // round the body, not off across the room
   }
   assert(peak>.3f);
   assert(WispAt(i,WispStartS+WispEveryS*i+WispLifeS+.01f,corpse,u).alpha==0);
  }
  assert(WispAt(0,1.f,corpse,u).radius>WispAt(1,1.f,corpse,u).radius);   // the spirit is the largest
  assert(WispAt(0,.5f,corpse,u).alpha>0&&WispAt(0,4.f,corpse,u).alpha==0);   // leaves as the camera lifts, gone in seconds
  assert(WispAt(-1,1,corpse,u).alpha==0&&WispAt(Wisps,1,corpse,u).alpha==0&&WispAt(2,1,corpse,0).alpha==0);}
 std::puts("Death camera: fast lift, ceiling, pull-back, hand-over to the killer, framed hold, re-frame, rate limit, hitches, stale targets, reset, head freedom and the death screen's look passed");
}
