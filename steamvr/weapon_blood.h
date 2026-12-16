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
// Fractions of demon blood, undead grime and insect ichor. The remainder
// is ordinary blood. Keep the mix separate from coverage while wiping.
inline math::Vec Residue(uint32_t cls,uint32_t flags){
    // MonStats hcIdx families include their guest variants in later acts.
    if((cls>=68&&cls<=72)||(cls>=87&&cls<=95)||(cls>=114&&cls<=117)||
       (cls>=122&&cls<=126)||(cls>=180&&cls<=184)||(cls>=190&&cls<=194)||
       cls==227||cls==268||(cls>=284&&cls<=288)||cls==339||(cls>=551&&cls<=555)||
       cls==654||cls==655||(cls>=679&&cls<=681)||cls==685||(cls>=715&&cls<=718))
        return {0,0,1};
    if(flags&0x1800u)return {0,1,0};
    if(flags&0x2000u)return {1,0,0};
    return {};
}
struct Stain {
    uint32_t item=0;
    float amount=0;
    math::Vec mix{};
    int savedMix=0;
    uint64_t hit=0,touch=0,rub=0,seen=0;
    math::Vec start{},last{},direction{},holderStart{},wiperStart{};
    uint64_t began=0;
    unsigned passes=0;
    float removal=0;
    int durability=-1;
    float wear=0; // live condition only, never persisted with blood
    uint64_t identity=0;
    int saved=-1;
    bool restored=false;
};
inline constexpr float HitsToSaturate=300.f;
// Half-hit margin accommodates rounding when restoring the saved fraction.
inline constexpr float VisibleAt=14.5f/HitsToSaturate;
// A shield beside the striking weapon catches some of the spray; a shield bash
// drives its own face into the body. In hits, as Hit's share.
inline constexpr float SpatterShare=.35f,BashShare=3.f;
// Eight counted strokes for light stains, ten for a full coating.
inline constexpr float RubShare=1.f/10.f;
inline std::atomic<bool> enabled{true},rubSound{false};
inline std::mutex guard;
inline std::array<Stain,16> stains{};
inline uint64_t owner=0,sequence=0;
inline uint64_t profileSession=0,profileHash=0;
inline void Character(uint64_t session,const char* name,int cls,int bank){
    if(!session||!name||!*name||cls<0||bank<=0)return;
    uint64_t hash=14695981039346656037ull;
    for(int i=0;i<16&&name[i];++i)hash=(hash^uint8_t(name[i]))*1099511628211ull;
    hash=(hash^uint32_t(cls))*1099511628211ull;
    hash=(hash^uint32_t(bank))*1099511628211ull;
    std::lock_guard lock(guard);
    profileSession=session;profileHash=hash;
}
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
inline void Condition(uint64_t session,uint32_t item,int current,int maximum,uint64_t identity=0,uint64_t fingerprint=0){
    if(!session||!item)return;
    std::lock_guard lock(guard);
    auto& s=Entry(session,item);
    if(!identity&&fingerprint&&profileSession==session)
        identity=(profileHash^fingerprint)*1099511628211ull;
    if(identity&&s.identity&&identity!=s.identity)s={item};
    if(identity)s.identity=identity;
    if(maximum>0&&current>=0&&current<=maximum){
        if(current==maximum&&s.durability>=0&&s.durability<current){
            s.amount=0;s.touch=0;s.removal=0;s.restored=true;
        }
        s.durability=current;
        s.wear=current*4<maximum*3?1.f-float(current)/float(maximum):0.f;
    }else{
        s.durability=-1;s.wear=0;
    }
    s.seen=++sequence;
}
inline void Deposit(Stain& s,float delta,math::Vec mix){
    if(delta<=0)return;
    const float weight=delta/(s.amount+delta);
    s.mix=s.mix+(mix-s.mix)*weight;
    s.amount=std::min(1.f,s.amount+delta);
}
inline void Hit(uint64_t session,uint32_t item,uint64_t now,float share=1.f,math::Vec mix={}){
    if(!session||!item||!(share>0)||!enabled.load(std::memory_order_relaxed))return;
    std::lock_guard lock(guard);
    auto* entry=&Entry(session,item);
    Deposit(*entry,std::min(share,HitsToSaturate)/HitsToSaturate,mix);
    entry->seen=++sequence;entry->hit=now;entry->touch=0;entry->removal=0;entry->direction={};
}
struct Appearance {
    bool stained=false;
    math::Vec mix{};
    float wear=0;
    explicit operator bool() const {return stained||wear>0;}
};
inline Appearance Inspect(uint64_t session,uint32_t item){
    std::lock_guard lock(guard);
    if(session&&owner==session&&item)
        for(const auto& s:stains)if(s.item==item)return {s.amount>=VisibleAt,s.mix,s.wear};
    return {};
}
// Only equipped items see water. Washing never changes durability, sound
// or gesture progress. Rain events come from the HD rain audio channel.
inline std::atomic<uint64_t> rainStarted{0};
inline bool HasResidue(uint64_t session,uint32_t main,uint32_t off){
    std::lock_guard lock(guard);
    if(session&&session==owner)
        for(const auto& s:stains)if(s.item&&(s.item==main||s.item==off)&&s.amount>0)return true;
    return false;
}
inline void Wash(uint64_t session,uint32_t main,uint32_t off,float amount){
    std::lock_guard lock(guard);
    if(!session||session!=owner||!enabled.load(std::memory_order_relaxed))return;
    for(auto& s:stains)if(s.item&&(s.item==main||s.item==off)&&s.amount>0){
        s.amount=std::max(0.f,s.amount-amount);
        if(s.amount<VisibleAt){s.removal=0;s.touch=0;}
    }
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
inline float Sample(uint64_t session,uint32_t item,uint64_t now,const math::Vec* point,math::Vec* stroke=nullptr,
                    math::Vec holder={},const math::Vec* wipingHand=nullptr){
    std::lock_guard lock(guard);
    if(!session||owner!=session||!item)return 0;
    for(auto& s:stains)if(s.item==item&&s.amount>0){
        using namespace math;
        if(!point||now<s.hit||now-s.hit<350)return s.amount;
        const Vec wiper=wipingHand?*wipingHand:*point;
        const auto jump=*point-s.last;
        auto anchor=[&]{s.start=*point;s.holderStart=holder;s.wiperStart=wiper;};
        if(!s.touch||now-s.touch>90||Dot(jump,jump)>.14f*.14f){
            anchor();s.direction={};s.began=now;s.passes=0;
        }
        s.last=*point;s.touch=now;
        const auto travel=*point-s.start;
        const float along=Dot(travel,s.direction);
        if(along>0){anchor();return s.amount;}
        if(Dot(travel,travel)<.075f*.075f||(s.passes&&along>-.055f))return s.amount;

        // Relative movement is symmetric. Compare both controllers in the
        // same room frame so only the steadier item's surface is scrubbed.
        const auto moving=wiper-s.wiperStart,held=holder-s.holderStart;
        const float motion=Dot(moving,moving);
        anchor();
        if(motion<.05f*.05f||motion<1.6f*Dot(held,held)){
            s.direction={};s.began=now;s.passes=0;
            return s.amount;
        }
        s.direction=Normalized(travel);
        // Prime with an outward and return pass before removing anything.
        if(++s.passes>=3&&now-s.began>=300&&now-s.rub>=220){
            s.rub=now;
            // Keep the last visible specks until the final pass, then clear
            // the hidden buildup too so the next hit starts from clean.
            if(!s.removal){
                const float passes=8.f+std::round(2.f*s.amount);
                s.removal=(s.amount-VisibleAt)/passes;
            }
            s.amount=s.amount-VisibleAt<=s.removal*1.001f?0.f:s.amount-s.removal;
            if(stroke)*stroke=s.direction;
            rubSound.store(true,std::memory_order_relaxed);
        }
        return s.amount;
    }
    return 0;
}
}
