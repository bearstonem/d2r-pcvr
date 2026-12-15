#pragma once
#include <array>
#include <cstdint>
#include <cstring>
#include <span>
#include <vector>

namespace framevr::lootbeams {
struct RuneRecipe {
    std::array<uint16_t,6> include{};
    std::array<uint16_t,3> exclude{};
    uint8_t sockets=0;
};
using TypeParents=std::array<uint16_t,2>;
// Current SDK compiled Runes row: complete at 68, include/exclude types at
// 74/86 and six signed item IDs at 92. Reject unknown layouts and bad rows.
inline bool ReadRecipe(std::span<const uint8_t> row,size_t typeCount,RuneRecipe& out) {
    out={};if(row.size()!=232||row[68]!=1)return false;
    std::memcpy(out.include.data(),row.data()+74,12);
    std::memcpy(out.exclude.data(),row.data()+86,6);
    bool any=false;for(auto id:out.include){if(id>=typeCount)return false;any|=id!=0;}
    for(auto id:out.exclude)if(id>=typeCount)return false;
    bool end=false;
    for(int i=0;i<6;++i){int32_t rune=-1;std::memcpy(&rune,row.data()+92+i*4,4);
        if(rune==-1){end=true;continue;}if(rune<0||end)return false;++out.sockets;}
    return any&&out.sockets>=2;
}
inline uint8_t RunewordSockets(uint16_t type,std::span<const TypeParents> parents,std::span<const RuneRecipe> recipes) {
    if(type==0||type>=parents.size()||parents.size()>512)return 0;
    std::array<bool,512> matches{};std::vector<uint16_t> pending{type};matches[type]=true;
    while(!pending.empty()){
        auto id=pending.back();pending.pop_back();
        for(auto parent:parents[id])if(parent&&parent<parents.size()&&!matches[parent]){matches[parent]=true;pending.push_back(parent);}
    }
    uint8_t mask=0;
    for(const auto& recipe:recipes){bool included=false,excluded=false;
        for(auto id:recipe.include)included|=id&&id<parents.size()&&matches[id];
        for(auto id:recipe.exclude)excluded|=id&&id<parents.size()&&matches[id];
        if(included&&!excluded&&recipe.sockets>=2&&recipe.sockets<=6)mask|=uint8_t(1u<<recipe.sockets);
    }
    return mask;
}
}
