#pragma once
#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

// The character's own short refusals ("I can't.", "Not in town.", "Not enough mana."): the game prints the
// spoken line in its message list too, and on the message panel (message_panel.h) they would push the
// news out. Told apart by the game's string keys, so in whatever language it runs; the voice is untouched.
// Every other line stays, the character's own about places, quests and bosses included (sor_act1_...).
// Value-only: vr/refusal_lines.cpp asks the game for the texts.
namespace framevr::refusals {
// d2r: the game's own strings (vo.json). First the lines every class shares, then each class's.
inline constexpr std::array Keys{
    // Impossible; I can't; Not enough mana; I need mana; I can't use this yet; I am overburdened;
    // I can't carry anymore; Not in town; Not here; I can't do that here; It's locked; I need a key
    "d2r:Playersubtitles00","d2r:Playersubtitles01","d2r:Playersubtitles17","d2r:Playersubtitles18",
    "d2r:Playersubtitles21","d2r:Playersubtitles22","d2r:Playersubtitles23","d2r:Playersubtitles24",
    "d2r:Playersubtitles25","d2r:Playersubtitles26","d2r:Playersubtitles27","d2r:Playersubtitles28",
    "d2r:ama_cantcarry","d2r:ama_overburdened","d2r:ama_cantuseyet","d2r:ama_impossible","d2r:ama_cant","d2r:ama_needkey",
    "d2r:ama_locked","d2r:ama_notenoughmana","d2r:ama_needmana","d2r:ama_nothere","d2r:ama_notintown",
    "d2r:ass_cantcarrymore","d2r:ass_overburdened","d2r:ass_cantuseyet","d2r:ass_impossible","d2r:ass_icant","d2r:ass_needkey",
    "d2r:ass_itslocked","d2r:ass_notenoughmana","d2r:ass_ineedmana","d2r:ass_nothere","d2r:ass_notintown",
    "d2r:bar_cantcarry","d2r:bar_overburdened","d2r:bar_cantuse","d2r:bar_impossible","d2r:bar_cant","d2r:bar_needkey",
    "d2r:bar_locked","d2r:bar_notenoughmana","d2r:bar_needmana","d2r:bar_nothere","d2r:bar_notintown",
    "d2r:dru_cantcarrymore","d2r:dru_overburdened","d2r:dru_cantuseyet","d2r:dru_impossible","d2r:dru_icant","d2r:dru_needkey",
    "d2r:dru_locked","d2r:dru_notenoughmana","d2r:dru_ineedmana","d2r:dru_nothere","d2r:dru_notintown",
    "d2r:nec_cantcarry","d2r:nec_overburdened","d2r:nec_cantuseyet","d2r:nec_impossible","d2r:nec_icant","d2r:nec_needkey",
    "d2r:nec_itslocked","d2r:nec_notenoughmana","d2r:nec_needmana","d2r:nec_cantdohere","d2r:nec_notintown",
    "d2r:pal_cantcarry","d2r:pal_overburdened","d2r:pal_cantuseyet","d2r:pal_impossible","d2r:pal_icant","d2r:pal_needkey",
    "d2r:pal_itslocked","d2r:pal_notenoughmana","d2r:pal_needmana","d2r:pal_nothere","d2r:pal_notintown",
    "d2r:sor_cantcarrymore","d2r:sor_overburdened","d2r:sor_cantuseyet","d2r:sor_impossible","d2r:sor_icant","d2r:sor_needkey",
    "d2r:sor_locked","d2r:sor_notenoughmana","d2r:sor_ineedmana","d2r:sor_nothere","d2r:sor_notintown",
    "d2r:war_cantcarry","d2r:war_overburdened","d2r:war_cantuseyet","d2r:war_impossible","d2r:war_icant","d2r:war_needkey",
    "d2r:war_itslocked","d2r:war_notenoughmana","d2r:war_needmana","d2r:war_cantdohere","d2r:war_notintown",
};
// As the list gets it: spaces and the game's color codes (y-umlaut, c, one more) in front do not count.
inline std::string_view Plain(std::string_view s) {
    for(;;) {
        if(!s.empty()&&(s.front()==' '||s.front()=='\n'||s.front()=='\r'))s.remove_prefix(1);
        else if(s.size()>=4&&s.substr(0,3)=="\xC3\xBF" "c")s.remove_prefix(4);
        else break;
    }
    while(!s.empty()&&(s.back()==' '||s.back()=='\n'||s.back()=='\r'))s.remove_suffix(1);
    return s;
}
constexpr size_t Longest=160;   // bytes; the longest refusal is 66 in any language
enum class Match {No,Line,Ending};   // Ending: a refusal with something else in front of it - not one of these lines
struct Lines {
    std::vector<std::string> texts;
    void Add(std::string_view text) {
        text=Plain(text);
        if(text.empty()||text.size()>Longest)return;   // some languages leave a shared line empty
        for(const auto& t:texts)if(t==text)return;
        texts.emplace_back(text);
    }
    Match Find(std::string_view text) const {
        if(text.empty()||text.size()>Longest)return Match::No;
        text=Plain(text);
        auto found=Match::No;
        for(const auto& t:texts) {
            if(text==t)return Match::Line;
            if(text.size()>t.size()&&text.substr(text.size()-t.size())==t)found=Match::Ending;
        }
        return found;
    }
};
}
