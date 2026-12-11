#include "support_report.h"
#include <cstdlib>
#include <fstream>
using namespace framevr::support;
static void Check(bool ok,const char* message) {
    if(!ok){std::fprintf(stderr,"%s\n",message);std::exit(1);}
}

int main(int argc,char** argv) {
    const std::string prefix="[2026-12-11 14:01:02.003] [INFO] [Frame] ";
    const auto timing=prefix+"Frame pacing: runtime predicted 90.0 Hz\n";
    const auto turns=prefix+"vrcam: eyes by turns - 90.0 frames/s (each eye 45.0/s)\n";
    const auto runtime=prefix+"Frame OpenXR: runtime SteamVR version 2.0.0\n";
    const auto game=prefix+"vrcam: D2R PCVR 0.4.1 (plugin d2r-pcvr-vrcam): game build 3.4.95032\n";
    const auto safe=runtime+game+timing+turns;
    Check(Excerpt(safe)==safe,"startup and both timing modes");
    Check(Excerpt(timing+turns,true)==turns,"partial first record");
    Check(Excerpt("[\n"+timing.substr(0,timing.size()-1)).empty(),"truncated records");
    const auto bad=prefix+"Frame VR settings: C:\\Users\\Secret\\Settings.json\n"+
        prefix+"Frame hitch: /home/Secret/config\n"+prefix+"Frame pacing: name@example.com\n"+
        prefix+"vrcam: hero Secret\n"+prefix+"Frame pacing: "+std::string(800,'x')+"\n";
    Check(Excerpt(bad).empty(),"exclude paths, addresses, unrelated messages and oversized lines");
    Snapshot data{};
    data.applied=framevr::settings::Defaults();
    data.timing.valid=true;data.timing.fps=90;data.video.resolutionScale=80;
    const auto summary=Summary(data);
    Check(summary.find("90 fps")!=summary.npos&&summary.find("Scale 80%")!=summary.npos&&
          summary.find("gameplay.motion_controls=")!=summary.npos,"snapshot fields");
    const auto zip=Archive(summary,Excerpt(bad+safe),Excerpt(timing));
    Check(zip.starts_with("PK\003\004")&&zip.substr(zip.size()-22,4)=="PK\005\006"&&
          zip.find("Secret")==zip.npos&&zip.find("previous.log")!=zip.npos,"ZIP structure and privacy");
    if(argc==2)Check(bool(std::ofstream(argv[1],std::ios::binary)<<zip),"write fixture");
    std::puts("Support report checks passed");
}
