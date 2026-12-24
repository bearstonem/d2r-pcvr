#include <windows.h>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>
#include <D2RLPlugin/api.h>
#include "message_lines.h"
#include "../steamvr/message_lines.h"
#include "logging.h"
#include "memory.h"

namespace messagelines {
namespace {
using framevr::messagelines::Kind;
using framevr::messagelines::Lines;
std::atomic<unsigned> hidden{0};
// Published whole and never freed: a label may be set while the language changes. A new one only then.
std::atomic<const Lines*> lines{nullptr};

// A widget's name (+0x08) and parent (+0x30), read guarded: a build that moved them finds no list, and
// then only the character's own lines are left out.
bool Named(uintptr_t widget,std::string_view name) {
    uintptr_t at=0;char text[32]{};
    return framevr::ReadMemory(&at,reinterpret_cast<const void*>(widget+0x08),sizeof at)&&at&&name.size()<sizeof text&&
           framevr::ReadMemory(text,reinterpret_cast<const void*>(at),name.size()+1)&&!text[name.size()]&&name==text;
}
// The text of a row in the list the message panel shows. The wrist chat's and the chat window's rows
// have the same name in another panel.
bool MessageRow(const void* label) {
    auto widget=reinterpret_cast<uintptr_t>(label);
    if(!widget||!Named(widget,"MessageText"))return false;
    for(int i=0;i<6;++i) {
        uintptr_t parent=0;
        if(!framevr::ReadMemory(&parent,reinterpret_cast<const void*>(widget+0x30),sizeof parent)||!parent)return false;
        if(Named(parent,"HUDMessagePanel"))return true;
        widget=parent;
    }
    return false;
}
// Each new outline once, a few a session: which kinds came, never what they said.
void Tell(Kind kind,bool out,std::string_view text) {
    static std::mutex mutex;static std::vector<std::string> told;
    const std::string line="Frame messages: "+std::string(framevr::messagelines::KindNames[int(kind)])+(out?", left out":", shown")+
        ", like \""+framevr::messagelines::Outline(text,kind)+"\"";
    std::lock_guard lock(mutex);
    if(told.size()>=24)return;
    for(const auto& t:told)if(t==line)return;
    told.push_back(line);
    framevr::logging::Write(line.c_str());
}
}
void Hide(unsigned kinds){hidden.store(kinds,std::memory_order_relaxed);}
void Refresh(const D2RL::PluginContext* context,const D2RL::LocalizationService* strings) {
    namespace ml=framevr::messagelines;
    static uint64_t at=0;static std::string language;   // the first refusal's text stands for the language
    const auto now=GetTickCount64();
    if(!strings||!strings->getStringByKey||(at&&now-at<5000))return;
    at=now;
    char text[1024]{};
    const auto ask=[&](const char* key)->const char* {
        text[0]=0;
        if(strings->getStringByKey(context,key,text,sizeof text,nullptr)!=D2RL::Localization::Result::Success)text[0]=0;
        text[sizeof text-1]=0;
        return text;
    };
    if(!*ask(ml::RefusalKeys[0])||language==text)return;
    language=text;
    auto* read=new Lines;
    for(const char* key:ml::RefusalKeys)read->Refusal(ask(key));
    ml::EachQuoteKey([&](const std::string& key){read->Quote(ask(key.c_str()));});
    for(const char* key:ml::ChatFormKeys)read->ChatForm(ask(key));
    for(const char* key:ml::ChatWordKeys)read->ChatWord(ask(key));
    for(const char* key:ml::GameFormKeys)read->GameForm(ask(key));
    lines.store(read,std::memory_order_release);
    char line[160];std::snprintf(line,sizeof line,"Frame messages: known in the game's language: %u refusals, %u character quotes, %u chat forms",
        unsigned(read->refusals.size()),unsigned(read->quotes.size()),unsigned(read->chat.size()+read->chatWords.size()));
    framevr::logging::Write(line);
}
bool LeaveOut(const void* widget,const char* text,size_t size) {
    const unsigned out=hidden.load(std::memory_order_relaxed);
    if(!out||!text||!size||size>4096)return false;
    const auto* known=lines.load(std::memory_order_acquire);
    if(!known)return false;
    const std::string_view line(text,size);
    auto kind=known->Spoken(line);
    if(kind==Kind::Game) {
        if(!MessageRow(widget))return false;   // some other label of the interface
        kind=known->Of(line);
    }
    const bool leave=(out&Bit(kind))!=0;
    Tell(kind,leave,line);
    return leave;
}
}
