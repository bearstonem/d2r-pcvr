#include "death_camera.h"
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
 // Showdown: a killer that stands still is circled, slowly and kept centred; walking off ends it where it is.
 {Camera c;Target t{1,1000,9,{0,0,-6}};
  c.Step(1,1000,{},head,0,1.7f,upm,10,t);
  for(uint64_t at=1011;at<=1000+Camera::FocusDelayMs+Camera::FocusMs+Camera::IdleMs-100;at+=11){t.at=at;c.Step(1,at,{},head,0,1.7f,upm,10,t);}
  assert(!c.Circling()&&c.shift==math::Vec{});   // not before it has stood IdleMs
  const auto bearing=[&](){const Vec e=c.Eye();return std::atan2(e.x-t.position.x,e.z-t.position.z);};
  const float startBearing=bearing(),startDistance=std::hypot(c.Eye().x,c.Eye().z+6);
  float lastBearing=startBearing,maxSpin=0,lowest=c.height;
  const uint64_t circleFrom=c.at;
  for(uint64_t at=circleFrom+11;at<circleFrom+12000;at+=11){
   t.at=at;c.Step(1,at,{},head,0,1.7f,upm,10,t);
   maxSpin=std::max(maxSpin,Angle(bearing(),lastBearing)/.011f);lastBearing=bearing();lowest=std::min(lowest,c.height);
   float y,p;Toward(c,t.position,upm,y,p);
   if(c.orbitWeight>.5f)assert(Angle(c.yaw,y)<.02f&&std::fabs(c.pitch-p)<.02f);   // dead centre while it circles
  }
  assert(c.Circling()&&Angle(bearing(),startBearing)>.6f);   // well round it in 12 s
  assert(maxSpin<=Camera::OrbitRate*1.05f);                  // never faster than OrbitRate
  const float distance=std::hypot(c.Eye().x,c.Eye().z+6);
  assert(distance<startDistance*.8f&&distance>startDistance*(1-Camera::PushIn)-.01f);   // drifted in
  assert(lowest>=Camera::LowM*upm-1e-3f&&c.height<Camera::RiseM*upm-.5f);            // and down
  // It walks off: the circling eases out, and the camera stays where it was left.
  const Vec left=c.Eye();
  const uint64_t walkFrom=c.at;
  for(uint64_t at=walkFrom+11,step=0;at<walkFrom+3000;at+=11,++step){t.at=at;t.position={step*.04f,0,-6};c.Step(1,at,{},head,0,1.7f,upm,10,t);}
  assert(!c.Circling());
  const Vec after=c.Eye();
  assert(std::hypot(after.x-left.x,after.z-left.z)<.3f);}   // only what the easing-out carried it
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
 std::puts("Death camera: fast lift, ceiling, pull-back, hand-over to the killer, framed hold, re-frame, rate limit, showdown orbit, hitches, stale targets, reset and head freedom passed");
}
