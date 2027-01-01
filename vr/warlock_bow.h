#pragma once
#include "bow_pose.h"
#include "held_pose.h"
#include <cmath>
#include <span>
#include <string_view>

// A Warlock's bow, held in his bow hand as the other classes hold theirs.
//
// The arrow does not leave along the bow: its line runs from the string hand to the bow hand, controller to
// controller (gameplay.h), the same for every class. A bow looks straight only while it is drawn on that line. The
// other classes have it in the fist, limbs up it and the arrow's way out over the knuckles, which is the controller's
// own way ahead (gameplay.h BowForward). The Warlock's animations hang every weapon in the air beside his hand,
// another way in every stance, and the grip keeps the one it was taken in: his bow stood at an angle to its arrow.
//
// So his is laid in the hand here, by the bow's own up and forward rather than by a guess at how it hangs on the
// attach bone: skeletons.cpp PoseMotionBow reads those off the bow's bones. Until it has (the first frame), or for a
// bow whose bones do not tell, they are the bone's +Y and +Z, as for every other weapon (hand_reach.h TurnInFist).
//
// Pure maths on row-vector matrices, tested in steamvr/bow_pose_test.cpp.
namespace skel::warlockbow {
// The attach bone's origin from the palm's middle, cm on his rig (HandCm: wrist -> knuckle, as in hand_reach.h): out
// of the palm and toward the fingertips. About where the other classes' weapons sit in their fists (3.2 to 3.7 and
// 1.8 to 3.3, 2026-12-29 log), not where his own hover: the arrow's line runs through the palm's middle.
inline constexpr float HandCm=7.f,OutCm=3.5f,AheadCm=2.5f;

// The bow's upper limb and the way its arrow leaves, unit and square, in its attach bone's own axes.
struct Hold {bow::Vec up{0,1,0},forward{0,0,1};bool measured=false;};
// limbs: lower toward upper; back: grip toward string; both in the frame `toAttach` takes into the attach bone's.
inline Hold Measure(bow::Vec limbs,bow::Vec back,const bow::Mat& toAttach) {
    using namespace bow;
    const Vec up=Normalized(Vector(toAttach,limbs)),behind=Vector(toAttach,back);
    const Vec square=behind-up*Dot(behind,up);
    const Vec forward=Normalized(square)*-1;
    // (a string all but in line with the limbs has no side to be on; NaN fails every test)
    if(!(std::fabs(Length(up)-1)<.01f)||!(std::fabs(Length(forward)-1)<.01f)||!(Length(square)>.2f*Length(behind)))return {};
    return {up,forward,true};
}
// The verified 13-bone rig: its rest shape on the grip as drawn, so a pulled string does not lean it.
inline Hold FromRig(const bow::Rig& rig,const bow::Mat& cog,const bow::Mat& itemLocal) {
    if(!rig.valid)return {};
    return Measure(bow::Position(rig.rest[7])-bow::Position(rig.rest[6]),rig.back,bow::Multiply(cog,itemLocal));
}
// The reduced rigs name the same three bones: where the limbs bend, and the string.
struct Bones {int upper=-1,lower=-1,string=-1;bool Known()const{return upper>=0&&lower>=0&&string>=0;}};
inline Bones Find(std::span<const std::string_view> names) {
    Bones b;
    for(size_t i=0;i<names.size();++i) {
        if(names[i]=="upperBend"||names[i]=="topBowBend")b.upper=int(i);
        else if(names[i]=="lowerBend"||names[i]=="botBowBend")b.lower=int(i);
        else if(names[i]=="bowString")b.string=int(i);
    }
    return b;
}
inline Hold FromBones(bow::Vec upper,bow::Vec lower,bow::Vec string,const bow::Mat& itemLocal) {
    return Measure(upper-lower,string-(upper+lower)*.5f,itemLocal);
}

// The attach bone laid in the hand: the bow's upper limb up the fist (along: pinky -> index knuckle), its arrow's way
// out along wrist -> middle knuckle, its origin OutCm out of the palm. The axes' lengths and the bone's handedness are
// kept. False, the bone untouched, when the hand or the bone has no shape to lay it by.
inline bool Seat(float* m,held::V wrist,held::V knuckle,held::V along,bool left,const Hold& hold) {
    using namespace held;
    const V hand=Sub(knuckle,wrist);const float length=Len(hand);
    if(!(length>1e-4f)||!std::isfinite(length))return false;
    const V z=Scale(hand,1/length),square=Sub(along,Scale(z,Dot(along,z)));const float width=Len(square);
    if(!(width>1e-4f)||!std::isfinite(width))return false;
    const V up=Scale(square,1/width);
    float r[16];
    for(int i=0;i<16;++i){r[i]=m[i];if(!std::isfinite(r[i]))return false;}
    const auto row=[&](int i){return V{r[i*4],r[i*4+1],r[i*4+2]};};
    const float det=Dot(row(0),Cross(row(1),row(2)));
    if(!(std::fabs(det)>1e-9f))return false;
    Turn(r,{hold.forward.x,hold.forward.y,hold.forward.z},{hold.up.x,hold.up.y,hold.up.z},det<0?-1.f:1.f,z,up);
    const V out=left?Cross(z,up):Cross(up,z);   // the palm's side, as hand_reach.h FloatPoint
    const V at=Add(Add(wrist,Scale(z,length*(.5f+AheadCm/HandCm))),Scale(out,length*OutCm/HandCm));
    r[12]=at.x;r[13]=at.y;r[14]=at.z;
    for(const float x:r)if(!std::isfinite(x))return false;
    for(int i=0;i<16;++i)m[i]=r[i];
    return true;
}
}
