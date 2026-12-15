#pragma once
#include "frame_math.h"
#include "dual_wield.h"
#include "weapon_surface.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <mutex>

namespace framevr::weaponblood {
// Only the game thread deposits a stain. The local pose thread owns wiping.
// A small per-character cache keeps a swapped-out weapon dirty.
struct Stain {
    uint32_t item=0;
    float amount=0;
    uint64_t hit=0,touch=0,rub=0,seen=0;
    math::Vec start{},last{},direction{};
    int durability=-1;
    uint64_t identity=0;
    int saved=-1;
    bool restored=false;
};
inline constexpr float HitsToSaturate=120.f;
// A shield beside the striking weapon catches some of the spray; a shield bash
// drives its own face into the body. In hits, as Hit's share.
inline constexpr float SpatterShare=.35f,BashShare=3.f;
inline constexpr float RubShare=.0625f;   // one counted stroke takes this much off
inline std::atomic<bool> enabled{true},rubSound{false};
inline std::mutex guard;
inline std::array<Stain,16> stains{};
inline uint64_t owner=0,sequence=0;
inline uint32_t Item(const dualwield::Equipment& gear,int hand) {
    if(gear.displayed[hand])return gear.displayed[hand];
    if(hand)return 0;
    // The main weapon can occupy slot 5 when the shield occupies slot 4.
    return gear.id[1]&&gear.type[1]&&!gear.type[0]?gear.id[1]:(gear.id[0]?gear.id[0]:gear.id[1]);
}
// The other weapon-slot item: a shield, or the second weapon of a pair.
inline uint32_t OffItem(const dualwield::Equipment& gear) {
    const uint32_t main=Item(gear,0);
    if(gear.displayed[1]&&gear.displayed[1]!=main)return gear.displayed[1];
    const uint32_t other=gear.id[0]==main?gear.id[1]:gear.id[0];
    return other!=main?other:0;
}
// A shield held alone (fists) is the only item, which Item names for hand 0.
inline uint32_t ShieldItem(const dualwield::Equipment& gear) {
    const uint32_t off=OffItem(gear);
    return off?off:Item(gear,0);
}
// Remember condition even before the first hit. A slot change is not a
// repair. Only a previously damaged item returning to full clears its film.
inline Stain& Entry(uint64_t session,uint32_t item){
    if(owner!=session){stains={};owner=session;}
    auto* entry=&stains.front();
    for(auto& s:stains){
        if(s.item==item)return s;
        if(!s.item||s.seen<entry->seen)entry=&s;
    }
    *entry={item};
    return *entry;
}
inline void Condition(uint64_t session,uint32_t item,int current,int maximum,uint64_t identity=0){
    if(!session||!item||(!identity&&maximum<=0))return;
    std::lock_guard lock(guard);
    auto& s=Entry(session,item);
    if(identity&&s.identity&&identity!=s.identity)s={item};
    if(identity)s.identity=identity;
    if(maximum>0&&current>=0&&current<=maximum){
        if(current==maximum&&s.durability>=0&&s.durability<current){
            s.amount=0;s.touch=0;s.restored=true;
        }
        s.durability=current;
    }
    s.seen=++sequence;
}
inline void Hit(uint64_t session,uint32_t item,uint64_t now,float share=1.f){
    if(!session||!item||!(share>0)||!enabled.load(std::memory_order_relaxed))return;
    std::lock_guard lock(guard);
    auto* entry=&Entry(session,item);
    entry->amount=std::min(1.f,entry->amount+std::min(share,HitsToSaturate)/HitsToSaturate);
    entry->seen=++sequence;entry->hit=now;entry->touch=0;entry->direction={};
}
inline bool Dirty(uint64_t session,uint32_t item){
    std::lock_guard lock(guard);
    if(!session||owner!=session||!item)return false;
    for(const auto& s:stains)if(s.item==item&&s.amount>0)return true;
    return false;
}
// Work in the weapon's moving axes, in metres. Include the whole mesh:
// heads, guards, short blades and the part behind the gripping hand.
inline bool Contact(const Surface& part,float unit,math::Vec palm,math::Vec& point){
    using namespace math;
    const auto& m=part.world;
    const Vec delta=palm-Vec{m[12],m[13],m[14]}*unit;
    auto row=[&](int i){return Vec{m[i],m[i+1],m[i+2]}*unit;};
    const Vec x=row(0),y=row(4),z=row(8);
    const Vec scale{std::sqrt(Dot(x,x)),std::sqrt(Dot(y,y)),std::sqrt(Dot(z,z))};
    if(!(scale.x>1e-5f&&scale.y>1e-5f&&scale.z>1e-5f))return false;
    point={Dot(delta,x)/scale.x,Dot(delta,y)/scale.y,Dot(delta,z)/scale.z};
    constexpr float radius=.12f;
    const auto& mesh=*part.mesh;
    auto relative=[&](Vec v){return Vec{v.x*scale.x,v.y*scale.y,v.z*scale.z}-point;};
    // Reject distant hands before walking triangles.
    if(std::abs(point.x)>mesh.extent.x*scale.x+radius||
       std::abs(point.y)>mesh.extent.y*scale.y+radius||
       std::abs(point.z)>mesh.extent.z*scale.z+radius)return false;
    auto nearEdge=[](Vec a,Vec b){
        const auto d=b-a;
        const auto p=a+d*std::clamp(-Dot(a,d)/std::max(Dot(d,d),1e-12f),0.f,1.f);
        return Dot(p,p)<=radius*radius;
    };
    for(size_t i=0;i+2<mesh.indices.size();i+=3){
        const auto a=relative(mesh.vertices[mesh.indices[i]]);
        const auto b=relative(mesh.vertices[mesh.indices[i+1]]);
        const auto c=relative(mesh.vertices[mesh.indices[i+2]]);
        if(std::min({a.y,b.y,c.y})>radius||std::max({a.y,b.y,c.y})<-radius)continue;
        if(nearEdge(a,b)||nearEdge(b,c)||nearEdge(c,a))return true;
        const auto n=Cross(b-a,c-a);
        const float nn=Dot(n,n),d=Dot(a,n);
        if(nn>1e-16f&&d*d<=radius*radius*nn&&Dot(Cross(a,b),n)>=0&&
           Dot(Cross(b,c),n)>=0&&Dot(Cross(c,a),n)>=0)return true;
    }
    return false;
}
// stroke: on a counted stroke, its way in the weapon's axes (unit length);
// left as it was otherwise.
inline float Sample(uint64_t session,uint32_t item,uint64_t now,const math::Vec* point,math::Vec* stroke=nullptr){
    std::lock_guard lock(guard);
    if(!session||owner!=session||!item)return 0;
    for(auto& s:stains)if(s.item==item&&s.amount>0){
        if(!point||now<s.hit||now-s.hit<250)return s.amount;
        using namespace math;
        const auto jump=*point-s.last;
        if(!s.touch||now-s.touch>180||Dot(jump,jump)>.20f*.20f){
            s.start=*point;s.direction={};
        }
        s.last=*point;s.touch=now;
        // Count a pass in any direction, then require a return stroke.
        // Slide the endpoint forward until the hand actually turns back.
        const auto travel=*point-s.start;
        const float along=Dot(travel,s.direction);
        if(along>0)s.start=*point;
        else if(now-s.rub>=140&&Dot(travel,travel)>=.07f*.07f&&
                (Dot(s.direction,s.direction)<.5f||along<-.03f)){
            s.direction=Normalized(travel);s.start=*point;s.rub=now;
            s.amount=std::max(0.f,s.amount-RubShare);
            if(stroke)*stroke=s.direction;
            rubSound.store(true,std::memory_order_relaxed);
        }
        return s.amount;
    }
    return 0;
}
}
