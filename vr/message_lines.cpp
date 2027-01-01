#include <windows.h>
#include <atomic>
#include <cstring>
#include <mutex>
#include <string>
#include <string_view>
#include <D2RLPlugin/api.h>
#include "message_lines.h"
#include "../steamvr/message_lines.h"
#include "logging.h"
#include "memory.h"
#include "sigscan.h"

namespace messagelines {
namespace {
using framevr::messagelines::Kind;
using framevr::messagelines::Lines;
std::atomic<unsigned> hidden{0};
// Published whole and never freed: a label may be set while the language changes. A new one only then.
std::atomic<const Lines*> lines{nullptr};
std::mutex voiceMutex;
framevr::messagelines::MercenaryVoice voice;   // voiceMutex

// A widget's name (+0x08) and parent (+0x30), read guarded: a build that moved them finds no list, and
// then nothing is left out.
bool Named(uintptr_t widget,std::string_view name) {
    uintptr_t at=0;char text[32]{};
    return framevr::ReadMemory(&at,reinterpret_cast<const void*>(widget+0x08),sizeof at)&&at&&name.size()<sizeof text&&
           framevr::ReadMemory(text,reinterpret_cast<const void*>(at),name.size()+1)&&!text[name.size()]&&name==text;
}
// The list the message panel shows. The wrist chat and the chat window have the same kind in other panels.
bool MessageList(const void* list) {
    auto widget=reinterpret_cast<uintptr_t>(list);
    for(int i=0;widget&&i<4;++i) {
        uintptr_t parent=0;
        if(!framevr::ReadMemory(&parent,reinterpret_cast<const void*>(widget+0x30),sizeof parent)||!parent)return false;
        if(Named(parent,"HUDMessagePanel"))return true;
        widget=parent;
    }
    return false;
}
bool LeaveOut(const void* list,std::string_view line) {
    const unsigned out=hidden.load(std::memory_order_relaxed);
    if(!out||line.empty()||line.size()>4096||!MessageList(list))return false;
    const auto* known=lines.load(std::memory_order_acquire);
    if(!known)return false;
    return (out&Bit(known->Of(line)))!=0;
}

// A line the mercenary spoke, under its own name: written over the game's text, never longer than it.
void NameMercenary(char* data,size_t& size) {
    const auto* known=lines.load(std::memory_order_acquire);
    if(!known||size>4096)return;
    std::string made;
    {std::lock_guard lock(voiceMutex);made=voice.Instead(*known,{data,size},GetTickCount64());}
    if(made.empty()||made.size()>size)return;
    std::memcpy(data,made.data(),made.size());data[made.size()]=0;size=made.size();
}

// The game writes a chat list's line here, into its own string, each time it measures or fills a row: the
// speaker, the words and the links are all in it. Empty, the row has no height, text or link.
struct String {char* data;size_t size;};   // the head of the game's string
using FormatFn=String*(*)(void* list,String* out,const void* entry);
constexpr uint64_t FormatRva=0x84d290;
FormatFn original=nullptr;
String* Format(void* list,String* out,const void* entry) {
    auto& slot=reinterpret_cast<FormatFn const volatile&>(original);
    auto call=slot;
    while(!call){YieldProcessor();call=slot;}   // the hook is in, its way back is written next
    String* made=call(list,out,entry);
    if(made&&made->data&&made->size&&LeaveOut(list,{made->data,made->size})){made->size=0;made->data[0]=0;}
    if(made&&made->data&&made->size)NameMercenary(made->data,made->size);
    return made;
}
void Install() {
    static uint64_t next=0;static int tries=0;
    const auto now=GetTickCount64();
    if(original||tries>=30||now<next)return;
    next=now+1000;++tries;
    constexpr uint8_t entry[]={0x48,0x89,0x5c,0x24,0x08,0x56,0x57,0x41,0x56,0x48,0x81,0xec,0x90,0,0,0};
    constexpr uint8_t stamp[]={0x8b,0x93,0x18,0x02,0,0,0xff,0xca,0x83,0xfa,0x03};   // the entry's time, before the words
    constexpr uint8_t measure[]={0x49,0x8b,0xcd,0xe8,0xef,0x04,0,0};                // a row's height: list, string, entry
    constexpr uint8_t fill[]={0x48,0x8d,0x55,0,0x4d,0x8b,0xc7,0x4d,0x89,0xae,0x60,0x05,0,0,0x48,0x8b,0xce,0xe8,0xca,0xed,0xff,0xff};
    const bool hooked=d2rsig::Check(0x84d2c6,stamp,sizeof stamp)&&d2rsig::Check(0x84cd99,measure,sizeof measure)&&
       d2rsig::Check(0x84e4b0,fill,sizeof fill)&&
       d2rsig::Hook(FormatRva,entry,sizeof entry,reinterpret_cast<void*>(&Format),reinterpret_cast<void**>(&original));
    if(!hooked&&tries==30)framevr::logging::Write("Frame messages: this game build's list is not known; every line shows");
}
}
void Hide(unsigned kinds){hidden.store(kinds,std::memory_order_relaxed);}
void MercenarySpeaks(const char* name) {
    std::lock_guard lock(voiceMutex);
    voice.Speaks(name?name:"",GetTickCount64());
}
void Refresh(const D2RL::PluginContext* context,const D2RL::LocalizationService* strings) {
    namespace ml=framevr::messagelines;
    static uint64_t at=0;static std::string language;   // the first refusal's text stands for the language
    const auto now=GetTickCount64();
    Install();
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
    read->SpeakerForm(ask(ml::SpeakerFormKey));
    for(const char* key:ml::ChatFormKeys)read->ChatForm(ask(key));
    for(const char* key:ml::ChatWordKeys)read->ChatWord(ask(key));
    for(const char* key:ml::GameFormKeys)read->GameForm(ask(key));
    lines.store(read,std::memory_order_release);
    if(read->speaker.empty())framevr::logging::Write("Frame messages: the game's speaker form is not known; spoken lines may show");
}
}
