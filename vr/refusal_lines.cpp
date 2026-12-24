#include <windows.h>
#include <atomic>
#include <cstdio>
#include <string>
#include <string_view>
#include <D2RLPlugin/api.h>
#include "refusal_lines.h"
#include "../steamvr/refusal_lines.h"
#include "logging.h"

namespace refusallines {
namespace {
std::atomic<bool> hide{false};
// Published whole and never freed: a label may be set while the language changes. A new one only then.
std::atomic<const framevr::refusals::Lines*> lines{nullptr};
}
void Hide(bool on){hide.store(on,std::memory_order_relaxed);}
void Refresh(const D2RL::PluginContext* context,const D2RL::LocalizationService* strings) {
    using D2RL::Localization::Result;
    static uint64_t at=0;static std::string language;   // the first line's text stands for the language
    const auto now=GetTickCount64();
    if(!strings||!strings->getStringByKey||(at&&now-at<5000))return;
    at=now;
    char text[256]{};
    if(strings->getStringByKey(context,framevr::refusals::Keys[0],text,sizeof text,nullptr)!=Result::Success||!text[0]||language==text)return;
    language=text;
    auto* read=new framevr::refusals::Lines;
    for(const char* key:framevr::refusals::Keys) {
        text[0]=0;
        if(strings->getStringByKey(context,key,text,sizeof text,nullptr)==Result::Success)read->Add(text);
    }
    lines.store(read,std::memory_order_release);
    char line[120];std::snprintf(line,sizeof line,"Frame messages: %u refusal lines known in the game's language",unsigned(read->texts.size()));
    framevr::logging::Write(line);
}
bool Hidden(const char* text,size_t size) {
    using framevr::refusals::Match;
    if(!hide.load(std::memory_order_relaxed)||!text||!size||size>framevr::refusals::Longest)return false;
    const auto* known=lines.load(std::memory_order_acquire);
    if(!known)return false;
    const auto match=known->Find(std::string_view(text,size));
    if(match==Match::No)return false;
    // The first few of each, never the text: it may be a player's.
    static std::atomic<int> toldLine{0},toldEnding{0};
    if(match==Match::Line&&toldLine.fetch_add(1,std::memory_order_relaxed)<3)framevr::logging::Write("Frame messages: a refusal line left out");
    if(match==Match::Ending&&toldEnding.fetch_add(1,std::memory_order_relaxed)<3)framevr::logging::Write("Frame messages: a line that only ends as a refusal, kept");
    return match==Match::Line;
}
}
