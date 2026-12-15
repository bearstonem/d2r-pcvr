#include "orb_status.h"
#include <cassert>
#include <array>
#include <cstdio>

int main() {
    using namespace framevr::orbs;
    std::array<bool,107> states{};
    int life=75,mana=90,reads=0;
    auto sample=[&]{return Read([&](int id){return states.at(id);},[&](int id){
        ++reads;assert(id==74||id==26);return id==74?life:mana;
    });};
    auto s=sample();assert(s.known&&!s.poisoned&&reads==0);
    assert(Preview(s,false,.3f)==.3f); // stale recovery stats without a potion state are ignored
    states[100]=true;s=sample();assert(s.lifePreview==75&&s.manaPreview==0);
    assert(std::abs(Preview(s,false,.3f)-.75f)<.0001f); // absolute target, not .3 + .75
    assert(Preview(s,false,.9f)==.9f); // target below current fill never drains life
    states[2]=states[106]=true;s=sample();assert(s.poisoned&&s.manaPreview==90);
    life=45;s=sample();assert(s.lifePreview==45); // live native target can change under poison
    life=120;mana=-5;s=sample();assert(s.lifePreview==100&&s.manaPreview==0);
    states[100]=states[106]=false;s=sample();assert(s.lifePreview==0&&s.manaPreview==0);
    assert(Preview({},false,.4f)==.4f); // unknown sample has no recovery overlay
    uint8_t red[]={180,20,20,255};Poison(red);assert(red[1]>red[0]&&red[1]>red[2]&&red[3]==255);
    uint8_t empty[]={180,20,20,255},preview[]={180,20,20,255};
    Empty(empty,0);Empty(preview,.35f);assert(empty[0]<preview[0]&&preview[0]<180&&preview[3]==255);
    std::puts("Native orb states, absolute recovery targets, poison tint and translucent preview passed.");
}
