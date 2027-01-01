#pragma once
#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

// Which of the game's message lines the message panel (message_panel.h) shows. The game prints four
// kinds into one list and does not mark them, so each line is told by its text - never by English words:
//   Refusal  the character's "I can't.", "Not in town.": spoken only, never shown.
//   Quote    what the character says of a place, a quest or a dead boss (VR Settings, Off by default).
//   Chat     a player's words: "Name: ...", and the game's own whisper and shout forms (On by default).
//   Game     all the rest: terror zones, Diablo's invasion, players coming and going (On by default).
// Refusals and quotes are looked up by the game's string keys, so in the language it runs in, bare or
// behind the speaker the game sets before them ("Sorceress says: Not in town."). A line
// nothing claims is Game. Value-only: vr/message_lines.cpp asks the game for the texts.
namespace framevr::messagelines {
enum class Kind {Game,Chat,Quote,Refusal};
constexpr unsigned Bit(Kind kind) {return 1u<<unsigned(kind);}
// The kinds left out. Panel off: none, the list is the game's.
constexpr unsigned Hidden(bool panel,bool chat,bool game,bool quotes) {
    return !panel?0:Bit(Kind::Refusal)|(chat?0:Bit(Kind::Chat))|(game?0:Bit(Kind::Game))|(quotes?0:Bit(Kind::Quote));
}

// d2r: the game's own strings (vo.json). First the refusals every class shares, then each class's.
inline constexpr std::array RefusalKeys{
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
// The quotes: every class has each of these, the class in front ("d2r:sor_act1_entry_jail") ...
inline constexpr std::array Classes{"ama","ass","bar","dru","nec","pal","sor","war"};
inline constexpr std::array QuoteKeys{
    "act1_entry_wilderness","act1_entry_denofevil","act1_entry_burialground","act1_entry_monastery","act1_entry_forgottentower",
    "act1_entry_jail","act1_entry_catacombs","act1_complete_denofevil","act1_complete_burialground","act1_find_treeofinifuss",
    "act1_find_cairnstones","act1_find_tristram","act1_rescue_cain","act1_complete_toolsoftrade","act1_complete_forgottentower",
    "act1_complete_andariel",
    "act2_complete_radamentlair","act2_begin_taintedsun","act2_entry_clawviperlair","act2_complete_taintedsun",
    "act2_entry_arcanesanctuary","act2_complete_summoner","act2_complete_tombs",
    "act3_complete_lamesentome","act3_complete_bladeofoldreligion","act3_find_jadefigurine","act3_complete_guardiantower",
    "act4_free_izual","act4_kill_diablo",
    "act5_entry_wilderness","act5_complete_stopsiege","act5_rescue_qualkehksoldiers","act5_entry_nihlathaksland",
    "act5_complete_nihlathaksecret","act5_entry_mountaintop","act5_entry_worldstone","act5_complete_defeatbaal",
};
// ... or behind ("d2r:FindingTempleSor") ...
inline constexpr std::array ClassEndings{"Ama","Ass","Bar","Dru","Nec","Pal","Sor","War"};
inline constexpr std::array QuoteStems{
    "EnteringRadament","FindingSummoner","FindingdecoyTomb","FindingTrueTomb","FindingLamEsen","FindingBeneathCity",
    "FindingDrainLever","CompletingBeneathCity","FindingTemple","FindingGuardianTower",
};
// ... but for these, spelled their own way.
inline constexpr std::array OddQuoteKeys{
    "d2r:FindingLamEsenwar","d2r:FindingDrainLeverwar","d2r:war_act2_find_summoner",
    "d2r:ama_act3_complete_blackenedtemple","d2r:ass_act3_complete_blackenedtemple","d2r:bar_act3_complete_blackenedtemple",
    "d2r:dru_act3_complete_blackenedtemple","d2r:pal_act3_complete_blackenedtemple","d2r:sor_act3_complete_blackenedtemple",
    "d2r:nec_act3_complete_brokentemple","d2r:war_act3_complete_brokentemple",
};
template<class F>void EachQuoteKey(F&& each) {
    for(const char* key:QuoteKeys)for(const char* c:Classes)each("d2r:"+std::string(c)+"_"+key);
    for(const std::string stem:QuoteStems)for(const std::string c:ClassEndings) {
        if(c=="War"&&(stem=="FindingLamEsen"||stem=="FindingDrainLever"))continue;
        each("d2r:"+stem+c);
    }
    for(const char* key:OddQuoteKeys)each(std::string(key));
}
// The form the game puts its own characters' words in: %s the speaker ("Sorceress"), then the words.
inline constexpr const char* SpeakerFormKey="d2r:DialogSpeakerFormatString";
// The forms the game puts a player's words in: %s the name, then the words.
inline constexpr std::array ChatFormKeys{"d2r:strwhisperworked","d2r:strbnetchatFrom","d2r:strbnetchatSentto"};
// Between the name and the words: " whispers: ", " shouts: ".
inline constexpr std::array ChatWordKeys{"d2r:chatmsg1","d2r:chatmsg2"};
// The game's own lines that read like "Name: words" in some language.
inline constexpr std::array GameFormKeys{"d2r:OnlinePrefix","d2r:OfflinePrefix","d2r:DesecratedAutomapLevel","d2r:D2CommandsTimeDisplay",
    "d2r:JoinChannelAlert","d2r:LeftChannelAlert","d2r:StreamOpenFailureAlert","d2r:StreamCloseFailureAlert",
    "d2r:DebugDisplayFPS","d2r:DebugDisplayPing","d2r:DebugDisplayPhysicalMemory","d2r:DebugDisplayMemoryPage","d2r:DebugDisplayVideo"};

// The words alone: no color codes (y-umlaut, c, one more), no link marks (|H...|h, |h), every run of
// spaces and line ends one space, none at the ends.
inline std::string Plain(std::string_view s) {
    std::string out;
    bool space=false;
    for(size_t i=0;i<s.size();) {
        if(s.substr(i,3)=="\xC3\xBF" "c"){i+=4;continue;}
        if(s.substr(i,2)=="|h"){i+=2;continue;}
        if(s.substr(i,2)=="|H") {
            const auto end=s.find("|h",i);
            if(end!=s.npos){i=end+2;continue;}
        }
        const bool wide=s.substr(i,2)=="\xC2\xA0";   // the no-break space French sets before a colon
        if(wide||s[i]==' '||s[i]=='\n'||s[i]=='\r'||s[i]=='\t'){space=true;i+=wide?2:1;continue;}
        if(space&&!out.empty())out+=' ';
        space=false;out+=s[i++];
    }
    return out;
}
// Behind the first colon of a plain line (the wide one of Chinese and Japanese too), or npos.
inline size_t BehindColon(std::string_view s) {
    const auto narrow=s.find(':'),wide=s.find("\xEF\xBC\x9A");
    size_t at=narrow<wide?narrow+1:wide==s.npos?s.npos:wide+3;
    if(at!=s.npos&&at<s.size()&&s[at]==' ')++at;
    return at;
}
// "Name: words", "[Game] Name: words", "<Name>: words", "Name#1234: words": one word as a name can be.
inline bool Speaks(std::string_view s) {
    if(!s.empty()&&s[0]=='[') {
        const auto end=s.find(']');
        if(end==s.npos||end>40)return false;
        s.remove_prefix(end+1);
        while(!s.empty()&&s[0]==' ')s.remove_prefix(1);
    }
    const bool angle=!s.empty()&&s[0]=='<';
    if(angle)s.remove_prefix(1);
    const auto letter=[](unsigned char c){return c>=0x80||(c>='a'&&c<='z')||(c>='A'&&c<='Z');};
    size_t n=0;
    while(n<s.size()&&s.substr(n,3)!="\xEF\xBC\x9A"&&(letter(s[n])||(n&&((s[n]>='0'&&s[n]<='9')||s[n]=='-'||s[n]=='_'||s[n]=='#'))))++n;
    if(n<2||n>64)return false;
    s.remove_prefix(n);
    if(angle&&!s.empty()&&s[0]=='>')s.remove_prefix(1);
    if(!s.empty()&&s[0]==' ')s.remove_prefix(1);
    return s.size()>1&&(s[0]==':'||(s.substr(0,3)=="\xEF\xBC\x9A"&&s.size()>3));
}

constexpr size_t LongestRefusal=160,LongestQuote=400,LongestSpeaker=96;   // bytes; in any language at most 66 and 186
struct Lines {
    struct Form {std::string before,between;};
    std::unordered_set<std::string> refusals,quotes;
    std::vector<Form> speaker,chat;         // around the name
    std::vector<std::string> chatWords,game;
    // Some languages leave a line empty: it never matches anything.
    void Refusal(std::string_view text) {if(auto s=Plain(text);!s.empty()&&s.size()<=LongestRefusal)refusals.insert(std::move(s));}
    void Quote(std::string_view text) {if(auto s=Plain(text);!s.empty()&&s.size()<=LongestQuote)quotes.insert(std::move(s));}
    void SpeakerForm(std::string_view text) {Around(text,speaker);}
    void ChatForm(std::string_view text) {Around(text,chat);}
    static void Around(std::string_view text,std::vector<Form>& forms) {
        const auto s=Plain(text);const auto name=s.find("%s"),words=name==s.npos?name:s.find("%s",name+2);
        if(words==s.npos||words-name<4)return;
        Form f{s.substr(0,name),s.substr(name+2,words-name-2)};
        while(!f.between.empty()&&f.between.back()==' ')f.between.pop_back();
        if(!f.between.empty())forms.push_back(std::move(f));
    }
    void ChatWord(std::string_view text) {if(auto s=Plain(text);s.size()>2)chatWords.push_back(std::move(s));}
    void GameForm(std::string_view text) {
        auto s=Plain(text);if(const auto value=s.find('%');value!=s.npos)s.resize(value);
        if(s.size()>2)game.push_back(std::move(s));
    }
    // The character's own words, whole; Game for any other text.
    Kind Spoken(const std::string& words) const {
        return refusals.count(words)?Kind::Refusal:quotes.count(words)?Kind::Quote:Kind::Game;
    }
    // A line of the message list.
    Kind Of(std::string_view line) const {
        const auto s=Plain(line);
        if(const auto spoken=Spoken(s);spoken!=Kind::Game)return spoken;
        for(const auto& f:speaker)if(s.starts_with(f.before)) {
            auto at=s.find(f.between,f.before.size()+1);
            if(at==s.npos||at-f.before.size()>LongestSpeaker)continue;
            at+=f.between.size();
            if(at<s.size()&&s[at]==' ')++at;
            if(const auto spoken=Spoken(s.substr(at));spoken!=Kind::Game)return spoken;
        }
        // A quote behind any other name. Not so for refusals: "Name: Not in town." may be a player's answer.
        if(const auto behind=BehindColon(s);behind!=s.npos&&s.size()-behind>=20&&quotes.count(s.substr(behind)))return Kind::Quote;
        for(const auto& f:game)if(s.starts_with(f))return Kind::Game;
        for(const auto& f:chat)if(s.starts_with(f.before)) {
            const auto at=s.find(f.between,f.before.size()+1);
            if(at!=s.npos&&at-f.before.size()<=64)return Kind::Chat;
        }
        for(const auto& w:chatWords)if(const auto at=s.find(w);at!=s.npos&&at>0&&at<=80)return Kind::Chat;
        return Speaks(s)?Kind::Chat:Kind::Game;
    }
    // Where the words begin in a plain line that names its speaker, in the game's own form or "Name: words";
    // npos for any other line.
    size_t WordsAt(std::string_view s) const {
        for(const auto& f:speaker)if(s.starts_with(f.before)) {
            auto at=s.find(f.between,f.before.size()+1);
            if(at==s.npos||at-f.before.size()>LongestSpeaker)continue;
            at+=f.between.size();
            if(at<s.size()&&s[at]==' ')++at;
            if(at<s.size())return at;
        }
        return Speaks(s)?BehindColon(s):s.npos;
    }
};

// The mercenary's voice lines (companion_ai.cpp) are a character's recordings, and the game prints them
// with the hero as their speaker, whichever unit they are played on. The line that comes with one is found
// by its time: the first new spoken line after the sound that is none of the hero's refusals or quotes. From
// then on that exact line is the mercenary's. The hero saying the very same by the game's emotes is not told apart.
struct MercenaryVoice {
    static constexpr uint64_t WaitMs=3000;
    static constexpr size_t Remembered=64;
    std::string name;                       // the mercenary's
    std::vector<uint64_t> until;            // a sound each, oldest first: its line may come until then
    std::vector<std::string> said,seen;     // plain lines: the mercenary's; all others lately, oldest first
    void Speaks(std::string_view who,uint64_t now) {name=who;until.push_back(now+WaitMs);}
    static bool Has(const std::vector<std::string>& in,const std::string& s) {
        for(const auto& e:in)if(e==s)return true;
        return false;
    }
    static void Add(std::vector<std::string>& to,const std::string& s) {
        if(to.size()>=Remembered)to.erase(to.begin());
        to.push_back(s);
    }
    // What to print instead of a line, never longer than it (it is written over the game's own text): the
    // game's form with the mercenary's name, else "Name: words", else the words alone. Empty: as it is.
    std::string Instead(const Lines& lines,std::string_view line,uint64_t now) {
        const auto s=Plain(line);
        const auto at=lines.WordsAt(s);
        if(at==s.npos)return {};
        const auto words=s.substr(at);
        if(!Has(said,s)) {
            while(!until.empty()&&now>=until.front())until.erase(until.begin());
            const bool known=Has(seen,s);
            if(known||until.empty()||lines.Spoken(words)!=Kind::Game){if(!known)Add(seen,s);return {};}
            Add(said,s);until.erase(until.begin());
        }
        if(name.empty())return words;
        for(const auto& f:lines.speaker)if(s.starts_with(f.before)&&s.find(f.between,f.before.size()+1)<at) {
            auto made=f.before+name+f.between+" "+words;
            if(made.size()<=line.size())return made;
            break;
        }
        auto made=name+": "+words;
        return made.size()<=line.size()?made:words;
    }
};
}
