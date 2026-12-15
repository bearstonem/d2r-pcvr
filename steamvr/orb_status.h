#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace framevr::orbs {
// AttributeBallWidget's native state/stat pairs: life 100/74, mana 106/26.
// Preview is an absolute percentage of the orb, not extra life to add.
struct Status {
    bool known=false,poisoned=false;
    int lifePreview=0,manaPreview=0;
    bool operator==(const Status&) const=default;
};
template<class State,class Stat> Status Read(State state,Stat stat) {
    return {true,state(2)!=0,state(100)?std::clamp(stat(74),0,100):0,
                            state(106)?std::clamp(stat(26),0,100):0};
}
inline float Preview(const Status& s,bool mana,float fill) {
    return s.known?std::max(fill,float(mana?s.manaPreview:s.lifePreview)*.01f):fill;
}
// Native health orb uses a +0.3 HSV hue shift for poison. Preserve the
// sprite's saturation/value and leave its stone frame untouched.
inline void Poison(uint8_t* p) {
    float r=p[0]/255.f,g=p[1]/255.f,b=p[2]/255.f;
    const float hi=std::max({r,g,b}),lo=std::min({r,g,b}),d=hi-lo;
    if(d<=0)return;
    float h=hi==r?(g-b)/d:hi==g?(b-r)/d+2:(r-g)/d+4;
    h=std::fmod(h+7.8f,6.f);
    const float x=d*(1-std::abs(std::fmod(h,2.f)-1));
    r=g=b=0;
    if(h<1){r=d;g=x;}else if(h<2){r=x;g=d;}else if(h<3){g=d;b=x;}
    else if(h<4){g=x;b=d;}else if(h<5){r=x;b=d;}else{r=d;b=x;}
    p[0]=uint8_t((r+lo)*255);p[1]=uint8_t((g+lo)*255);p[2]=uint8_t((b+lo)*255);
}
inline void Empty(uint8_t* p,float previewAlpha) {
    const float shade=p[0]*.2126f+p[1]*.7152f+p[2]*.0722f;
    const float dark[]={7+shade*.21f,9+shade*.23f,12+shade*.26f};
    for(int c=0;c<3;++c)p[c]=uint8_t(dark[c]+(p[c]-dark[c])*previewAlpha);
}
}
