#pragma once
#include "skill_slots.h"
#include <cmath>

namespace framevr::skills {
// Right hand = 0. Input edges, ownership and cast arbitration are independent
// of native pointers. No queued casts: losing arbitration requires a release.
struct HandInput {
    bool active=false,occupied=false,click[2]{},face[2][2]{};
    bool tracked=true;   // both controllers, grip and aim
    float trigger[2]{},grip[2]{};
    uint64_t context=0,layout=0;
    unsigned independentSlots=0; // only bindings supported by the physical spell adapter
    double time=0;
};
struct HandOutput {int wheel=-1,slot=-1,hand=0;bool interact=false;int spells[2]{-1,-1};uint64_t activation[2]{};};
// The face slot a bow quiver press names, read from the raw buttons: a press
// while the trigger holds the string still counts, unlike a native cast which
// needs the single action owner. A gripped bow hand selects its grip layer
// only when that layer has an assignment. assigned(slot) returns a skill id.
struct FacePress {int slot=-1,hand=0;};
template<class Assigned> FacePress QuiverFace(const HandInput& in,Assigned assigned) {
    for(int h=0;h<2;++h)for(int b=0;b<2;++b)if(in.face[h][b]) {
        const int plain=HandSlot(h,b+1),gripped=HandSlot(h,b+3);
        return {in.grip[h]>.6f&&assigned(gripped)>=0?gripped:plain,h};
    }
    return {};
}
// A step longer than this is a pause, not a slow frame: it closes the wheel and drops the press. At .1 s, a
// session at 10 fps (2026-12-22) could not open or keep the wheel, and so not reach VR Settings; nor at .25 s one at
// 3 to 6 fps (2026-12-24, frames of up to 560 ms).
constexpr double LongestStep=.75;
// An open wheel stays open this long while a controller is not tracked. The pointing hand passes in front of the
// one that holds the wheel, and a headset that tracks with its own cameras loses that one for about half a second:
// each time the wheel closed, and the skill being picked with it (Piotrek, 2027-01-01).
constexpr double WheelUntracked=5;
class HandControls {
    bool clickWas[2]{},held[2][3]{},blocked[2][3]{{true,true,true},{true,true,true}};
    bool primed=false;
    int wheel=-1,cast=-1,castHand=0,castButton=-1;
    bool castGrip=false;
    int spell[2]{-1,-1},spellButton[2]{-1,-1};
    bool spellGrip[2]{};
    uint64_t activation[2]{};
    uint64_t context=0,layout=0;
    double at=0,lostAt=0;
public:
    void Suspend(){primed=false;Close();}
    void Close(){lostAt=0;wheel=cast=spell[0]=spell[1]=-1;for(auto& h:blocked)for(auto& b:h)b=true;}
    int Wheel()const{return wheel;}
    bool Held()const{return lostAt>0;}   // the wheel is open through lost tracking: nothing is pressed meanwhile
    HandOutput Step(const HandInput& in) {
        HandOutput out;
        const bool changed=!primed||in.context!=context||!std::isfinite(in.time)||in.time<=at||in.time-at>LongestStep;
        const bool live=in.active&&in.context&&!changed&&std::isfinite(in.trigger[0]+in.trigger[1]+in.grip[0]+in.grip[1]);
        const bool valid=live&&in.tracked;
        if(!live||in.tracked||wheel<0)lostAt=0;
        else {
            if(!(lostAt>0))lostAt=in.time;
            if(in.time-lostAt<=WheelUntracked&&!(in.click[wheel]&&!clickWas[wheel])) {   // its own stick still closes it
                layout=in.layout;at=in.time;
                for(int h=0;h<2;++h){
                    clickWas[h]=in.click[h];held[h][0]=in.trigger[h]>.55f;
                    for(int b=0;b<2;++b)held[h][b+1]=in.face[h][b];
                    for(auto& b:blocked[h])b=true;
                }
                out.wheel=wheel;return out;
            }
            lostAt=0;
        }
        if(!valid){Close();}
        const bool reassigned=layout!=in.layout;
        if(reassigned){const int prior=wheel;Close();wheel=prior;}
        layout=in.layout;
        primed=in.active&&in.tracked&&std::isfinite(in.time);context=in.context;at=in.time;
        bool edge[2][3]{};bool toggled=false;
        for(int h=0;h<2;++h) {
            for(int b=0;b<3;++b) {
                const bool down=b==0?in.trigger[h]>(held[h][b]?.2f:.55f):in.face[h][b-1];
                edge[h][b]=down&&!held[h][b]&&!blocked[h][b];
                held[h][b]=down;
                if(!down&&valid&&!in.occupied)blocked[h][b]=false;
            }
            if(in.click[h]&&!clickWas[h]&&valid&&!in.occupied) {
                const int next=wheel==h?-1:h;Close();wheel=next;toggled=true;
            }
            clickWas[h]=in.click[h];
        }
        if(!valid||in.occupied||wheel>=0||toggled||reassigned) {
            cast=spell[0]=spell[1]=-1;for(auto& h:blocked)for(auto& b:h)b=true;
            out.wheel=wheel;return out;
        }
        if(cast>=0&&(!held[castHand][castButton]||
            (castButton>0&&(in.grip[castHand]>.6f)!=castGrip))) {
            if(held[castHand][castButton])blocked[castHand][castButton]=true;
            cast=-1;
        }
        for(int h=0;h<2;++h)if(spell[h]>=0&&(!held[h][spellButton[h]]||
            !(in.independentSlots&(1u<<spell[h]))||
            (spellButton[h]>0&&(in.grip[h]>.6f)!=spellGrip[h]))) {
            if(held[h][spellButton[h]])blocked[h][spellButton[h]]=true;
            spell[h]=-1;
        }
        // Physical spells have independent hand ownership. Native animated
        // actions still have one owner; losing presses require release.
        for(int h=0;h<2;++h)for(int b=0;b<3;++b)if(edge[h][b]) {
            const bool grip=in.grip[h]>.6f;
            const int slot=HandSlot(h,b+(b&&grip?2:0));
            if(cast<0&&spell[h]<0&&(in.independentSlots&(1u<<slot))) {
                spell[h]=slot;spellButton[h]=b;spellGrip[h]=grip;
                ++activation[h];
            }
            else if(cast<0&&spell[0]<0&&spell[1]<0){castHand=h;castButton=b;castGrip=grip;cast=slot;}
            else blocked[h][b]=true;
        }
        out.spells[0]=spell[0];out.spells[1]=spell[1];
        for(int h=0;h<2;++h)if(spell[h]>=0)out.activation[h]=activation[h];
        out.slot=cast;out.hand=castHand;return out;
    }
};
}
