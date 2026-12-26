#pragma once
#include "frame_math.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

// Blood on the visor. Value-only: the transport supplies the published life
// snapshot and tracked poses; nothing here reads native memory or XR state.
//
// Every loss of life below 60 % runs more blood (Marks), evenly down to none left,
// and healing, from any source, fades what it uncovers. With the face wipe gesture on, scrubbing a
// hand side to side in front of the face wipes blood at any time; while still
// hurt the visor then stays clean until the next hit or ReturnSeconds. Danger,
// the red closing in near death, is the wound itself: only healing takes it.
// Splatter artwork is placed around the rim, worst wounds nearer the centre;
// large blobs grow slow drips that run down and dry while the splat remains.
namespace framevr::blood {
struct Mark {float life,coverage;};
// Worst first: the blood at this much life, a straight line between two marks. None from the last mark up.
inline constexpr std::array<Mark,2> Marks{{{0.f,1.f},{.60f,0.f}}};
inline constexpr std::array<float,3> HealSteps{.10f,.25f,.50f};   // life fractions that healing past counts as a step
constexpr float DangerFrom=.60f,DangerFull=0.f;    // life fractions between which Danger goes 0..1
constexpr float RiseRate=4;         // coverage per second while a new wound spreads
constexpr float SplashRate=8;       // opacity per second as one splat lands
constexpr float HealFadeSeconds=1,WipeFadeSeconds=.2f;
constexpr float HitFraction=.005f;  // life lost between readings that counts as a new hit
constexpr float WipePerStroke=.18f; // a full visor clears in six strokes
// Wiping takes the blood, not the wound (owner 2026-12-22: "after 5-10 seconds the blood should be back or after
// a hit"): still hurt this long after the last stroke, it runs again, at this much coverage a second.
constexpr double ReturnSeconds=5.5;
constexpr float ReturnRate=.35f;    // a full visor in about three seconds
// Head-local face volume (OpenXR view: +X right, +Y up, -Z forward). Grip
// poses sit in the palm, several centimetres in front of the visor shell.
constexpr float FaceHalfWidth=.18f,FaceTop=.10f,FaceBottom=-.22f,FaceNear=.02f,FaceFar=-.32f;
constexpr float Reverse=.025f;      // hysteresis before a turn counts
constexpr float MinStroke=.06f;     // lateral travel between turns
constexpr float MaxOffAxis=.8f;     // vertical/depth travel relative to lateral
constexpr float MaxStrokeSpeed=2.5f;// m/s; faster passes are weapon swings
constexpr double MaxStrokeSeconds=.75,EngagedSeconds=.6;

// Unknown or dead: -1 holds the current blood.
inline float Target(float health,float maxHealth) {
    if(!std::isfinite(health)||!std::isfinite(maxHealth)||health<=0||maxHealth<=0)return -1;
    const float fraction=health/maxHealth;
    if(fraction>=Marks.back().life)return 0;
    if(fraction<=Marks[0].life)return Marks[0].coverage;
    size_t i=1;
    while(fraction>Marks[i].life)++i;
    const auto& worse=Marks[i-1];const auto& better=Marks[i];
    return worse.coverage+(better.coverage-worse.coverage)*(fraction-worse.life)/(better.life-worse.life);
}
// How close to death: 0 from DangerFrom up, 1 from DangerFull down. Unknown or dead: -1 holds.
inline float Danger(float health,float maxHealth) {
    if(!std::isfinite(health)||!std::isfinite(maxHealth)||health<=0||maxHealth<=0)return -1;
    return std::clamp((DangerFrom-health/maxHealth)/(DangerFrom-DangerFull),0.f,1.f);
}
// How far the world's colour is drained, and the world darkened, near death, from Danger (eased as it is drawn): none from FadeFrom life up,
// FadeMost with none left, evenly between.
constexpr float FadeFrom=.15f,FadeMost=.45f;
inline float Fade(float danger) {
    if(!std::isfinite(danger)||danger<=0)return 0;
    const float life=DangerFrom-std::min(danger,1.f)*(DangerFrom-DangerFull);
    return FadeMost*std::clamp((FadeFrom-life)/FadeFrom,0.f,1.f);
}
inline bool InFace(math::Vec p) {
    return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z)&&
        std::fabs(p.x)<=FaceHalfWidth&&p.y<=FaceTop&&p.y>=FaceBottom&&p.z<=FaceNear&&p.z>=FaceFar;
}

// One hand. A stroke is the lateral travel between two turns; the entry
// point counts as the first turn. Pausing, drifting, leaving the face or a
// fast weapon-speed pass restarts tracking.
class Scrub {
    math::Vec anchor{},peak{};
    double anchorAt=0,peakAt=0,strokeAt=-1;
    int direction=0;
    bool tracking=false;
public:
    void Reset(){*this=Scrub{};}
    bool Engaged(double now) const {return strokeAt>=0&&now>=strokeAt&&now-strokeAt<=EngagedSeconds;}
    bool Step(math::Vec p,double now,bool allowed) {
        if(!allowed||!InFace(p)||!std::isfinite(now)){Reset();return false;}
        if(!tracking){tracking=true;anchor=peak=p;anchorAt=peakAt=now;return false;}
        if(direction==0) {
            if(std::fabs(p.x-anchor.x)>=Reverse){direction=p.x>anchor.x?1:-1;peak=p;peakAt=now;}
            else if(now-anchorAt>MaxStrokeSeconds){anchor=peak=p;anchorAt=peakAt=now;}
            return false;
        }
        if((p.x-peak.x)*direction>=0){peak=p;peakAt=now;return false;}
        if(now-peakAt>MaxStrokeSeconds){direction=0;anchor=peak=p;anchorAt=peakAt=now;return false;}
        if((peak.x-p.x)*direction<Reverse)return false;
        const float dx=std::fabs(peak.x-anchor.x),off=std::hypot(peak.y-anchor.y,peak.z-anchor.z);
        const double dt=peakAt-anchorAt;
        const bool valid=dx>=MinStroke&&off<=MaxOffAxis*dx&&dt>0&&dt<=MaxStrokeSeconds&&dx/dt<=MaxStrokeSpeed;
        anchor=peak;anchorAt=peakAt;direction=-direction;peak=p;peakAt=now;
        if(valid)strokeAt=now;
        return valid;
    }
};

// Visor texture: one square image stretched over the field of view.
constexpr int Size=1024;
constexpr float VisorDistance=4;
struct QuadExtent {float width=0,height=0;};
inline QuadExtent VisorExtent(math::Fov left,math::Fov right) {
    // Bound the decorative visor to the angular footprint verified on Quest 3
    // through both VDXR and SteamVR. Frame's larger symmetric render frustum
    // otherwise stretches the rim splats about 20% farther from the centre.
    // Smaller views retain their existing fit; this never alters world FOV.
    constexpr float maxHorizontal=.9424778f,maxVertical=.9599311f; // 54 / 55 degrees per side
    for(const auto& f:{left,right}) {
        for(float a:{f.left,f.right,f.down,f.up})if(!std::isfinite(a)||std::fabs(a)>=1.5707963f)return {};
        if(f.left>=0||f.right<=0||f.down>=0||f.up<=0)return {};
    }
    const auto f=math::EnclosingSymmetricFov(left,right);
    return {2*VisorDistance*std::tan(std::min(f.right,maxHorizontal))*1.05f,
            2*VisorDistance*std::tan(std::min(f.up,maxVertical))*1.05f};
}
// The whole view at VisorDistance, for screen effects that must reach its edge
// (the guard strain light). No 54 / 55 degree bound, so a wider headset is
// covered to its rim; an eye turned against the head (canted displays: `turn`
// is that eye's orientation in head space) widens it to its outer corners.
// Up to ~80 degrees per side, the old visor's limit. Equals VisorExtent
// wherever that bound does not apply.
inline QuadExtent ViewExtent(math::Fov left,math::Fov right,math::Quat leftTurn={0,0,0,1},math::Quat rightTurn={0,0,0,1}) {
    constexpr float maxTan=5.6712818f; // tan 80 degrees
    const math::Fov fovs[2]={left,right};const math::Quat turns[2]={leftTurn,rightTurn};
    float h=0,v=0;
    for(int i=0;i<2;++i) {
        const auto& f=fovs[i];
        for(float a:{f.left,f.right,f.down,f.up})if(!std::isfinite(a)||std::fabs(a)>=1.5707963f)return {};
        if(f.left>=0||f.right<=0||f.down>=0||f.up<=0)return {};
        auto q=turns[i];
        const float n=std::sqrt(q.x*q.x+q.y*q.y+q.z*q.z+q.w*q.w);
        q=std::isfinite(n)&&n>.5f?math::Quat{q.x/n,q.y/n,q.z/n,q.w/n}:math::Quat{0,0,0,1};
        for(float x:{std::tan(f.left),std::tan(f.right)})for(float y:{std::tan(f.down),std::tan(f.up)}) {
            const auto r=math::Rotate(q,{x,y,-1});
            if(!(r.z<-1e-3f)){h=v=maxTan;continue;} // at or past the side of the head: as far as a quad can go
            h=std::max(h,std::fabs(r.x/-r.z));v=std::max(v,std::fabs(r.y/-r.z));
        }
    }
    return {2*VisorDistance*std::min(h,maxTan)*1.05f,2*VisorDistance*std::min(v,maxTan)*1.05f};
}
// Splatter art: SpriteCount square cells side by side (assets/blood-splatters.png).
constexpr int SpriteCount=8,Cell=384,StripWidth=SpriteCount*Cell,StripHeight=Cell;
constexpr int Placements=16;
// bearing: degrees, 0 = right, 90 = down. radius: 1 = the image edge.
// Splats appear in threshold order as coverage rises and wipe in reverse.
struct Placement {int sprite;float bearing,radius;int size;float rotation;bool flip;float threshold;};
inline constexpr std::array<Placement,Placements> Layout{{
    {0,225,.86f,430, 15,false,.06f},{3, 45,.86f,450,160,true ,.12f},{6,135,.86f,410,-30,false,.18f},
    {1,315,.86f,440,200,true ,.25f},{4,270,.88f,390, 90,false,.32f},{5,180,.90f,370,-80,true ,.40f},
    {2,  0,.90f,390,100,false,.47f},{7, 90,.88f,410,  0,true ,.54f},{0,295,.66f,350,250,true ,.60f},
    {1,115,.66f,370, 20,false,.65f},{4,205,.62f,330, 40,true ,.72f},{5, 25,.62f,330,140,false,.78f},
    {3,245,.60f,310,-60,false,.84f},{6,335,.60f,320,210,true ,.89f},{2,155,.60f,320, 70,false,.94f},
    {7, 65,.58f,300,300,true ,1.f},
}};
inline uint32_t VisibleFor(float coverage) {
    uint32_t mask=0;
    for(int i=0;i<Placements;++i)if(std::isfinite(coverage)&&coverage>=Layout[i].threshold-1e-4f)mask|=1u<<i;
    return mask;
}

struct Input {
    double time=0;
    uint64_t session=0,epoch=0;
    bool enabled=false,active=false,fresh=false,vitalsKnown=false;
    bool world=false;               // frontend/loading must never show the visor
    bool wipe=true;                  // face wipe gesture setting
    float health=0,maxHealth=0;
    math::Vec head{};math::Quat headRotation{0,0,0,1};
    math::Vec hand[2]{};
    bool tracked[2]{},busy[2]{}; // busy: bottle held, trigger squeezed, bow drawn
};
struct Output {
    float coverage=0,band=0;                // the blood there is, and what this life calls for
    float danger=0;                         // how close to death, 0..1; a wipe does not lower it
    uint32_t visible=0;                     // splats with any opacity
    std::array<float,Placements> opacity{}; // 0..1 per splat
    std::array<float,Placements> age{};     // seconds each visible splat has been on the visor
    bool fading=false;                      // a splat is landing or fading: repaint smoothly
    bool stroke[2]{},block[2]{};
    bool clean=false;                       // a scrub removed the last blood
    bool healed=false;                      // life came back past one of HealSteps, or above all blood, this step, and blood goes
};
class Engine {
    uint64_t session=0,epoch=0;
    double last=0;
    float coverage=0,band=0,health=-1;      // band and health: last fresh reading
    float danger=0;
    bool rising=false;
    double wipedAt=-1;                      // the last stroke, while what it took has not come back
    Scrub scrub[2];
    std::array<float,Placements> opacity{},fadeRate{};
    std::array<bool,Placements> on{};
    std::array<double,Placements> shownAt=[]{std::array<double,Placements> a{};a.fill(-1);return a;}();
public:
    void Reset(){*this=Engine{};}
    Output Step(const Input& in) {
        Output out;
        if(!in.enabled||!std::isfinite(in.time)){Reset();return out;}
        // Keep the stain through loading, but never expose it on frontend frames.
        if(!in.world)return out;
        // Loading screens publish no player; keep the stain through them.
        if(in.session&&in.session!=session){const auto keep=last;Reset();session=in.session;last=keep;}
        const double dt=in.time-last;
        const bool continuous=last>0&&dt>0&&dt<=.15&&in.epoch==epoch;
        last=in.time;epoch=in.epoch;
        float fadeOut=1/HealFadeSeconds;
        if(in.fresh&&in.vitalsKnown) {
            const float target=Target(in.health,in.maxHealth);
            if(target>=0) {
                // Only current life moves blood. A max-life change (Battle Orders,
                // Oak Sage, +life gear, or one expiring) shifts the band without
                // splashing or fading; the next hit or heal acts on the new band.
                // Poison and other slow losses are no hit: they add blood as they go,
                // but do not undo a wipe.
                const bool fell=health<0||in.health<health,rose=health>=0&&in.health>health;
                const bool hit=health>=0&&(health-in.health)>=HitFraction*in.maxHealth;
                if((target>band&&fell&&wipedAt<0)||(hit&&target>0))rising=true;
                if(target<band&&rose&&coverage>target) {
                    coverage=target;
                    out.healed=target<=0;
                    for(const float life:HealSteps){const float step=Target(life,1);out.healed=out.healed||(band>=step&&target<step);}
                }
                if(coverage>=target)rising=false;
                const float deadly=Danger(in.health,in.maxHealth);
                if(fell)danger=std::max(danger,deadly);else if(rose)danger=std::min(danger,deadly);
                band=target;health=in.health;
            }
        }
        if(rising&&coverage<band) {
            coverage=continuous?std::min(band,coverage+float(dt)*RiseRate):band;
            if(coverage>=band)rising=false;
        }
        if(wipedAt>=0) {
            if(coverage>=band)wipedAt=-1;   // back, or healed
            else if(continuous&&in.fresh&&in.vitalsKnown&&in.health>0&&in.time-wipedAt>=ReturnSeconds)
                coverage=std::min(band,coverage+float(dt)*ReturnRate);
        }
        const auto inverse=math::Conjugate(in.headRotation);
        for(int h=0;h<2;++h) {
            // Gesture off, or nothing to wipe: scrubbing neither wipes nor claims combat.
            const bool allowed=continuous&&in.wipe&&in.active&&in.tracked[h]&&!in.busy[h]&&coverage>0;
            const auto local=math::Rotate(inverse,in.hand[h]-in.head);
            if(scrub[h].Step(local,in.time,allowed)) {
                coverage=std::max(0.f,coverage-WipePerStroke);rising=false;wipedAt=in.time;
                out.stroke[h]=true;out.clean=out.clean||coverage<=0;fadeOut=1/WipeFadeSeconds;
            }
            out.block[h]=allowed&&scrub[h].Engaged(in.time);
        }
        const float step=continuous?float(dt):0;
        for(int i=0;i<Placements;++i) {
            const bool now=std::isfinite(coverage)&&coverage>=Layout[i].threshold-1e-4f;
            if(on[i]&&!now)fadeRate[i]=fadeOut;
            on[i]=now;
            opacity[i]=now?std::min(1.f,opacity[i]+step*SplashRate):std::max(0.f,opacity[i]-step*fadeRate[i]);
            if(opacity[i]<=0){shownAt[i]=-1;continue;}
            if(shownAt[i]<0||shownAt[i]>in.time)shownAt[i]=in.time; // a wiped splat returns fresh
            out.visible|=1u<<i;out.opacity[i]=opacity[i];out.age[i]=float(in.time-shownAt[i]);
            out.fading=out.fading||opacity[i]<1;
        }
        out.coverage=coverage;out.band=band;out.danger=danger;
        return out;
    }
};

inline float Hash(int x,int y,uint32_t seed) {
    uint32_t h=uint32_t(x)*374761393u+uint32_t(y)*668265263u+seed*2246822519u;
    h=(h^(h>>13))*1274126177u;h^=h>>16;
    return float(h&0xffffffu)/float(0xffffffu);
}
inline float SmoothStep(float a,float b,float x){const float t=std::clamp((x-a)/(b-a),0.f,1.f);return t*t*(3-2*t);}

// Drips: up to two per splat, from its largest blobs. Timing is independent of
// the artwork, so the frame thread can tell when a repaint is needed.
constexpr int DripsPerSplat=2;
struct DripMotion {float delay,speed,length,width;}; // s, px/s, px, px at Size
inline DripMotion Motion(int placement,int drip) {
    return {.5f+2.5f*Hash(placement,drip,31),7+9*Hash(placement,drip,32),
            70+170*Hash(placement,drip,33),3.5f+3*Hash(placement,drip,34)};
}
inline int DripLength(int placement,int drip,float age) {
    const auto m=Motion(placement,drip);
    if(!std::isfinite(age)||age<=m.delay)return 0;
    return int(std::min(m.length,(age-m.delay)*m.speed));
}
// Changes only when a splat appears/leaves, its opacity moves a 1/32 step or a
// drip grows a whole pixel. Settled splats with dried drips stop repainting.
inline uint64_t PaintKey(uint32_t visible,const std::array<float,Placements>& age,const std::array<float,Placements>& opacity) {
    uint64_t key=visible;
    for(int i=0;i<Placements;++i)if(visible>>i&1) {
        key=key*1000003u+uint64_t(std::lround(std::clamp(opacity[i],0.f,1.f)*32));
        for(int d=0;d<DripsPerSplat;++d)key=key*1000003u+uint64_t(DripLength(i,d,age[i]))+1;
    }
    return key;
}

struct DripOrigin {float x=0,y=0;bool used=false;};
// One placement rendered into visor pixels once: premultiplied RGBA.
struct Patch {
    int x=0,y=0,w=0,h=0;
    std::vector<uint8_t> rgba;
    std::array<DripOrigin,DripsPerSplat> drips{};
};
inline std::array<Patch,Placements> Prepare(const std::vector<uint8_t>& strip) {
    std::array<Patch,Placements> patches{};
    if(strip.size()!=size_t(StripWidth)*StripHeight*4)return patches;
    auto texel=[&](int sprite,int x,int y,int c)->float{
        if(x<0||y<0||x>=Cell||y>=Cell)return 0;
        const auto* p=&strip[(size_t(y)*StripWidth+sprite*Cell+x)*4];
        return c==3?p[3]:p[c]*(p[3]/255.f); // premultiplied
    };
    for(int i=0;i<Placements;++i) {
        const auto& l=Layout[i];auto& patch=patches[i];
        const float bearing=l.bearing*.0174532925f,rotation=l.rotation*.0174532925f;
        const float cx=(std::cos(bearing)*l.radius+1)*.5f*Size,cy=(std::sin(bearing)*l.radius+1)*.5f*Size;
        const int side=int(l.size*1.42f)+2;
        patch.w=patch.h=side;patch.x=int(cx)-side/2;patch.y=int(cy)-side/2;
        patch.rgba.assign(size_t(side)*side*4,0);
        const float c=std::cos(rotation),s=std::sin(rotation),scale=float(Cell)/l.size;
        for(int y=0;y<side;++y)for(int x=0;x<side;++x) {
            const float dx=x+.5f-side*.5f,dy=y+.5f-side*.5f;
            float sx=(c*dx+s*dy)*scale,sy=(-s*dx+c*dy)*scale;
            if(l.flip)sx=-sx;
            sx+=Cell*.5f-.5f;sy+=Cell*.5f-.5f;
            const int x0=int(std::floor(sx)),y0=int(std::floor(sy));
            const float fx=sx-x0,fy=sy-y0;
            for(int ch=0;ch<4;++ch) {
                const float v=(texel(l.sprite,x0,y0,ch)*(1-fx)+texel(l.sprite,x0+1,y0,ch)*fx)*(1-fy)+
                              (texel(l.sprite,x0,y0+1,ch)*(1-fx)+texel(l.sprite,x0+1,y0+1,ch)*fx)*fy;
                patch.rgba[(size_t(y)*side+x)*4+ch]=uint8_t(std::clamp(std::lround(v),0L,255L));
            }
        }
        // Drip from the bottom of the tallest solid runs: real blobs, not specks.
        std::vector<int> run(side,0),bottom(side,-1);
        for(int x=0;x<side;++x)for(int y=side-1,length=0;y>=0;--y) {
            if(patch.rgba[(size_t(y)*side+x)*4+3]>230){if(bottom[x]<0)bottom[x]=y;++length;run[x]=std::max(run[x],length);}
            else if(bottom[x]>=0)break;
        }
        for(int d=0;d<DripsPerSplat;++d) {
            int best=-1;
            for(int x=0;x<side;++x) {
                if(run[x]<10)continue;
                bool spaced=true;
                for(int k=0;k<d;++k)if(std::fabs(patch.drips[k].x-patch.x-x)<40)spaced=false;
                if(spaced&&(best<0||run[x]>run[best]))best=x;
            }
            if(best>=0)patch.drips[d]={float(patch.x+best),float(patch.y+bottom[best]-2),true};
        }
    }
    return patches;
}
constexpr float MaxAlpha=.88f,ClearRadius=.28f;
inline void Over(uint8_t* d,float r,float g,float b,float a) { // premultiplied source
    const float keep=1-a/255.f;
    d[0]=uint8_t(r+d[0]*keep);d[1]=uint8_t(g+d[1]*keep);d[2]=uint8_t(b+d[2]*keep);d[3]=uint8_t(std::min(255.f,a+d[3]*keep));
}
// Straight-alpha RGBA, Size x Size. The centre of the view is never covered.
inline std::vector<uint8_t> Compose(const std::array<Patch,Placements>& patches,uint32_t visible,
                                    const std::array<float,Placements>& age,const std::array<float,Placements>& opacity) {
    std::vector<uint8_t> rgba(size_t(Size)*Size*4,0);
    for(int i=0;i<Placements;++i) {
        const auto& p=patches[i];
        const float o=std::isfinite(opacity[i])?std::clamp(opacity[i],0.f,1.f):0.f;
        if(!(visible>>i&1)||p.rgba.empty()||o<=0)continue;
        for(int y=std::max(0,-p.y);y<p.h&&p.y+y<Size;++y)for(int x=std::max(0,-p.x);x<p.w&&p.x+x<Size;++x) {
            const auto* s=&p.rgba[(size_t(y)*p.w+x)*4];
            if(s[3])Over(&rgba[(size_t(p.y+y)*Size+p.x+x)*4],s[0]*o,s[1]*o,s[2]*o,s[3]*o);
        }
    }
    for(int i=0;i<Placements;++i)if(visible>>i&1)for(int d=0;d<DripsPerSplat;++d) {
        const auto& o=patches[i].drips[d];
        const int length=DripLength(i,d,age[i]);
        const float fade=std::isfinite(opacity[i])?std::clamp(opacity[i],0.f,1.f):0.f;
        if(!o.used||length<=0||fade<=0)continue;
        const auto m=Motion(i,d);
        auto dab=[&](float cx,float cy,float radius) {
            for(int y=int(cy-radius-1);y<=int(cy+radius+1);++y)for(int x=int(cx-radius-1);x<=int(cx+radius+1);++x) {
                if(x<0||y<0||x>=Size||y>=Size)continue;
                const float a=std::clamp(radius+.5f-std::hypot(x+.5f-cx,y+.5f-cy),0.f,1.f)*240*fade;
                if(a>0)Over(&rgba[(size_t(y)*Size+x)*4],92*a/255,4*a/255,4*a/255,a);
            }
        };
        for(int step=0;step<=length;step+=2) {
            const float t=float(step)/std::max(1,length);
            dab(o.x+1.2f*std::sin(step*.045f+i+d),o.y+step,m.width*.5f*(1-.3f*t));
        }
        dab(o.x+1.2f*std::sin(length*.045f+i+d),o.y+length,m.width*.8f); // bead at the tip
    }
    for(int y=0;y<Size;++y)for(int x=0;x<Size;++x) {
        auto* p=&rgba[(size_t(y)*Size+x)*4];
        if(!p[3])continue;
        const float u=(x+.5f)/Size*2-1,v=(y+.5f)/Size*2-1;
        const float alpha=p[3]*MaxAlpha*SmoothStep(ClearRadius,ClearRadius+.2f,std::sqrt(u*u*.85f+v*v));
        for(int c=0;c<3;++c)p[c]=uint8_t(std::min(255.f,p[c]*255.f/p[3]));
        p[3]=uint8_t(std::lround(alpha));
    }
    return rgba;
}
// Convert a freshly composed image once, before caching/uploading. Cached XR
// images are submitted as premultiplied, with no runtime conversion requested.
// sRGB textures decode before blending, so multiply in linear light.
inline void Premultiply(std::vector<uint8_t>& rgba,bool srgb) {
    static const auto encoded=[] {
        std::array<uint8_t,256*256> table{};
        for(int a=0;a<256;++a)for(int c=0;c<256;++c) {
            const float v=c/255.f;
            const float linear=(v<=.04045f?v/12.92f:std::pow((v+.055f)/1.055f,2.4f))*a/255.f;
            const float out=linear<=.0031308f?linear*12.92f:1.055f*std::pow(linear,1.f/2.4f)-.055f;
            table[size_t(a)*256+c]=uint8_t(std::clamp(std::lround(out*255),0L,255L));
        }
        return table;
    }();
    for(size_t i=0;i+3<rgba.size();i+=4) {
        const unsigned a=rgba[i+3];
        for(int c=0;c<3;++c)rgba[i+c]=srgb?encoded[a*256+rgba[i+c]]:uint8_t((unsigned(rgba[i+c])*a+127)/255);
    }
}
// Development fallback when the artwork is not embedded: clustered discs.
inline std::vector<uint8_t> FallbackStrip() {
    std::vector<uint8_t> rgba(size_t(StripWidth)*StripHeight*4,0);
    for(int sprite=0;sprite<SpriteCount;++sprite)for(int k=0;k<22;++k) {
        const float t=Hash(sprite,k,7),cx=Cell*(.15f+.7f*t),cy=Cell*(.85f-.7f*t+.25f*(Hash(sprite,k,8)-.5f));
        const float radius=k<3?18+14*Hash(sprite,k,9):2+7*Hash(sprite,k,9);
        for(int y=int(cy-radius-1);y<=int(cy+radius+1);++y)for(int x=int(cx-radius-1);x<=int(cx+radius+1);++x) {
            if(x<0||y<0||x>=Cell||y>=Cell)continue;
            const float a=std::clamp(radius+.5f-std::hypot(x+.5f-cx,y+.5f-cy),0.f,1.f);
            auto* p=&rgba[(size_t(y)*StripWidth+sprite*Cell+x)*4];
            if(a*255>p[3]){p[0]=106;p[1]=6;p[2]=6;p[3]=uint8_t(a*255);}
        }
    }
    return rgba;
}
}
