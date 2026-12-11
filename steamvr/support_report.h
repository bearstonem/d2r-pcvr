#pragma once
#include "vr_settings.h"
#include "../vr/pcvr_identity.h"
#include <cstdint>
#include <string>
#include <string_view>

namespace framevr::support {
struct Snapshot {
    settings::Values applied;
    settings::GameVideo video;
    settings::PerformanceReadout timing;
    uint32_t adapterLow;
    int32_t adapterHigh;
};
bool Save(const Snapshot& snapshot);

inline std::string Summary(const Snapshot& s) {
    std::string out="D2R PCVR " D2RPCVR_VERSION "\nReview before sharing. Only selected frame log excerpts are included.\n";
    out+=settings::PerformanceLine(s.timing)+"\n";
    if(s.timing.valid)out+="Frame budget (ms): "+std::to_string(s.timing.budgetMs)+"\n";
    const auto game=settings::GameVideoLine(s.video);
    out+=game.empty()?"Game video settings unavailable\n":game+"\n";
    out+="\nApplied VR settings (numeric values)\n";
    for(size_t i=0;i<s.applied.size();++i) {
        const auto& d=settings::Definitions[i];
        if(!d.section||!d.key||!*d.key)continue;
        char line[192];
        std::snprintf(line,sizeof line,"%ls.%ls=%.7g\n",d.section,d.key,double(s.applied[i]));
        out+=line;
    }
    return out;
}

// Export only named diagnostics. Never copy free-form messages, paths, INIs,
// player names, voice data or dumps. Drop partial records at both window edges.
inline std::string Excerpt(std::string_view bytes,bool skipFirst=false) {
    std::string out;
    constexpr std::string_view marker="] [INFO] [Frame] ";
    while(!bytes.empty()) {
        const auto end=bytes.find('\n');
        if(end==bytes.npos)break;
        auto line=bytes.substr(0,end);
        bytes.remove_prefix(end+1);
        if(skipFirst){skipFirst=false;continue;}
        if(line.ends_with('\r'))line.remove_suffix(1);
        if(line.size()<24+marker.size()||line.size()>640||!line.starts_with('[')||line.substr(24,marker.size())!=marker)continue;
        auto stamp=line.substr(1,23),msg=line.substr(24+marker.size());
        if(stamp.find_first_not_of("0123456789- :.")!=stamp.npos)continue;
        if(!(msg.starts_with("Frame pacing: ")||msg.starts_with("Frame hitch: ")||
             msg.starts_with("Frame OpenXR: runtime ")||msg.starts_with("Frame capability: D3D12 ")||
             msg.starts_with("vrcam: D2R PCVR ")||msg.starts_with("vrcam: a pair, ms: ")||
             msg.starts_with("vrcam: eyes by turns - ")||msg.starts_with("Frame layers: ten seconds: ")))continue;
        if(msg.find_first_of("\\@\r\t")!=msg.npos||msg.find('\0')!=msg.npos)continue;
        auto slash=msg.find('/');
        if(msg.starts_with("vrcam: eyes by turns - ")) {
            while(slash!=msg.npos&&(msg.substr(slash).starts_with("/s ")||msg.substr(slash).starts_with("/s)")))
                slash=msg.find('/',slash+1);
        }
        if(slash!=msg.npos)continue;
        out.append(line).push_back('\n');
    }
    return out;
}

// Three bounded UTF-8 text files, stored without compression. Fixed names,
// no source paths, extra fields, host metadata or external archiver.
inline std::string Archive(const std::string& summary,const std::string& current,const std::string& previous) {
    std::string zip,central;
    auto word=[](std::string& s,uint32_t v){s.push_back(char(v));s.push_back(char(v>>8));};
    auto dword=[&](std::string& s,uint32_t v){word(s,v);word(s,v>>16);};
    auto add=[&](std::string_view name,const std::string& data) {
        uint32_t crc=~0u;
        for(unsigned char c:data) {
            crc^=c;
            for(int bit=0;bit<8;++bit)crc=(crc>>1)^((crc&1)?0xedb88320u:0u);
        }
        const auto offset=uint32_t(zip.size());
        std::string fields;
        word(fields,20);word(fields,0x800);word(fields,0); // version, UTF-8, stored
        word(fields,0);word(fields,33); // DOS epoch
        dword(fields,~crc);dword(fields,uint32_t(data.size()));dword(fields,uint32_t(data.size()));
        word(fields,uint32_t(name.size()));word(fields,0);
        dword(zip,0x04034b50);zip+=fields;zip+=name;zip+=data;
        dword(central,0x02014b50);word(central,20);central+=fields;
        central.append(10,'\0');dword(central,offset);central+=name;
    };
    add("summary.txt",summary);
    add("current.log",current);
    add("previous.log",previous);
    const auto offset=uint32_t(zip.size());
    zip+=central;dword(zip,0x06054b50);dword(zip,0);
    word(zip,3);word(zip,3);dword(zip,uint32_t(central.size()));dword(zip,offset);word(zip,0);
    return zip;
}
}
