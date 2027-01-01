#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

// Menu walking uses ground clicks; release uses the native controller stop (type 6),
// at the current truncated grid position. Never issue another walk on release.
// The menu opening with the stick at rest counts as a release: under it the game runs no
// walk, so nothing of its own stops a hero still on his way (the stick let go, or taken
// from the walk, in the moment the menu came). Still moving a sample later, he is stopped.
namespace framevr::sheetwalk {
constexpr uint64_t ClickMs=50,SampleMs=100,CheckMs=300,SettleMs=600;
// Movement threshold for detecting a stop the game did not accept.
constexpr float LeadMin=2.5f,LeadMax=4.5f,Moving=.45f;
constexpr int MaxRepeats=2;

struct Input {
    uint64_t now=0;
    bool world=false;     // in a game, the map click hook in: a stop can be sent
    bool held=false;      // ...and the menu held with the world round it: walk clicks too
    bool pushed=false;    // the left stick past the game's dead zone
    float sx=0,sy=0;      // that stick on the game's screen
    bool hero=false;float px=0,py=0;   // the hero's position, cells
};
enum class Kind:uint8_t{None,Walk,Stop};
// Recheck at dispatch, not just when the timer queued the command. UI work can
// run after a release or a fresh push; neither may replay the previous intent.
inline bool Dispatch(Kind kind,bool world,bool menu,bool pushed) {
    return world&&(kind==Kind::Walk?(menu&&pushed):kind==Kind::Stop&&!pushed);
}
// A walk click is the held left button (type 1) after the first (type 0); a stop uses controller release (type 6).
struct Click{Kind kind=Kind::None;int x=0,y=0;bool held=false;};
// A stop watched to its end: how far he went on after the let-go and when he stood
// (moving: still walking when the watch gave up).
struct Settled{bool due=false;float cells=0;uint64_t ms=0;int repeats=0;bool moving=false;};
// opening: this stop is the menu's opening, not a repeat.
struct Output{Click click{};Settled settled{};bool repeated=false,opening=false;};

// (sx, sy) on the isometric screen as a grid direction: right = +x -y, up = -x -y.
inline bool GridDirection(float sx,float sy,float& gx,float& gy) {
    const float l=std::sqrt(sx*sx+sy*sy);
    if(!std::isfinite(l)||l<1e-4f)return false;
    gx=(sx-sy)/l*.70710678f;gy=(-sx-sy)/l*.70710678f;return true;
}
inline bool Cell(float x,float y,int& cx,int& cy) {
    if(!std::isfinite(x)||!std::isfinite(y)||x<.5f||y<.5f||x>=65534.5f||y>=65534.5f)return false;
    cx=int(std::lround(x));cy=int(std::lround(y));return true;
}
inline int MapClickType(Kind kind,bool held){return kind==Kind::Stop?6:held?1:0;}
inline bool StopCell(float px,float py,int& cx,int& cy) {
    // Native controller release uses the integer part of the current path coordinates.
    if(!std::isfinite(px)||!std::isfinite(py)||px<0||py<0||px>=65536||py>=65536)return false;
    cx=int(px);cy=int(py);return true;
}

class Walker {
    enum class State{Idle,Walking,Stopping} state=State::Idle;
    uint64_t lastClick=0,stopAt=0,releaseAt=0,sampleAt=0,stoodAt=0;
    float dx=0,dy=0,fromX=0,fromY=0,sampleX=0,sampleY=0;
    bool moving=false,held=false,opening=false;int repeats=0;
    void Idle(){const bool was=held;*this=Walker{};held=was;}
public:
    bool Busy() const{return state!=State::Idle;}
    bool Walking() const{return state==State::Walking;}
    bool Stopping() const{return state==State::Stopping;}
    bool Opens(bool menu) const{return menu&&!held;}   // Step needs the hero's place for it
    void Reset(){*this=Walker{};}
    Output Step(const Input& in) {
        Output out;
        const bool hero=in.hero&&std::isfinite(in.px)&&std::isfinite(in.py);
        const bool opened=in.held&&!held;held=in.held;
        float gx=0,gy=0;
        if(in.world&&in.held&&in.pushed&&hero&&GridDirection(in.sx,in.sy,gx,gy)) {
            if(state==State::Walking&&in.now-lastClick<ClickMs)return out;
            const float push=std::min(std::sqrt(in.sx*in.sx+in.sy*in.sy),1.f);
            const float lead=LeadMin+(LeadMax-LeadMin)*push;
            int x=0,y=0;
            if(!Cell(in.px+gx*lead,in.py+gy*lead,x,y))return out;
            out.click={Kind::Walk,x,y,state==State::Walking};
            state=State::Walking;opening=false;lastClick=in.now;dx=gx;dy=gy;
            return out;
        }
        if(state==State::Walking) {   // let go, the menu gone or the hero lost: stop him now
            int x=0,y=0;
            if(!in.world||!hero||!StopCell(in.px,in.py,x,y)){Idle();return out;}
            out.click={Kind::Stop,x,y,false};
            // The stick still pushed (the menu closed under it): the game's own walk takes
            // him on from here, so the stop is not watched and never sent again.
            if(in.pushed){Idle();return out;}
            state=State::Stopping;stopAt=releaseAt=sampleAt=in.now;
            fromX=sampleX=in.px;fromY=sampleY=in.py;repeats=0;moving=true;
            return out;
        }
        if(state==State::Idle&&opened&&in.world&&hero&&!in.pushed) {
            state=State::Stopping;opening=moving=true;repeats=0;releaseAt=sampleAt=in.now;
            stopAt=in.now>CheckMs?in.now-CheckMs:0;   // no stop sent yet: due at the first sample he moves in
            fromX=sampleX=in.px;fromY=sampleY=in.py;
            return out;
        }
        if(state!=State::Stopping)return out;
        if(!in.world||!hero||in.pushed){Idle();return out;}   // gone, or walking some other way
        if(in.now-sampleAt<SampleMs)return out;
        // Every SampleMs: still on his way? Decided only here, on a whole sample.
        const float mx=in.px-sampleX,my=in.py-sampleY,m=std::sqrt(mx*mx+my*my);
        moving=m>Moving;
        if(moving){dx=mx/m;dy=my/m;stoodAt=0;}
        else if(!stoodAt)stoodAt=sampleAt;   // standing since the last sample, at the latest
        sampleX=in.px;sampleY=in.py;sampleAt=in.now;
        if(moving&&repeats<MaxRepeats&&in.now-stopAt>=CheckMs) {
            int x=0,y=0;
            if(StopCell(in.px,in.py,x,y)){out.click={Kind::Stop,x,y,false};(opening&&!repeats?out.opening:out.repeated)=true;}
            ++repeats;stopAt=in.now;
            return out;
        }
        if(in.now-stopAt>=SettleMs&&(!moving||repeats>=MaxRepeats)) {
            const float ox=in.px-fromX,oy=in.py-fromY;
            out.settled={!opening||repeats>0,std::sqrt(ox*ox+oy*oy),(moving||!stoodAt?in.now:stoodAt)-releaseAt,repeats,moving};
            Idle();
        }
        return out;
    }
};
}
