#pragma once
#include <array>
#include <algorithm>
#include <cstdint>
namespace framevr::menualerts {
enum Kind { Quest, Character, Skills, Count };
// Native UISwitcher panels order; unavailable tabs keep their logical index.
inline constexpr int Tab[Count]={1,2,4};
struct State {
    uint64_t session=0;
    bool quest=false;
    void Session(uint64_t value){if(session!=value){session=value;quest=false;}}
    void QuestAlert(bool reading){if(session&&!reading)quest=true;}
    void VisitQuest(){quest=false;}
    std::array<bool,Count> Pending(int stats,int skills)const {
        return {session&&quest,session&&stats>0,session&&skills>0};
    }
};
// Keep the native 50x65 badge inside the 90px tab viewport.
inline int BadgeY(int y,int height,int tabHeight){
    if(height<=0||tabHeight<height+8)return y;
    return std::clamp(y,4,tabHeight-height-4);
}
}
