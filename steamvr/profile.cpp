#include "profile.h"
#include "logging.h"
#include <atomic>
#include <cstdio>

namespace framevr::profile {
thread_local Counters* current=nullptr;
namespace {
std::atomic<uint32_t> requested{0};
std::atomic<bool> gpuEnabled{true};
std::atomic<bool> lensGpu{false};
std::atomic<bool> lensMask{false};
std::atomic<bool> hooksEnabled{true};
std::atomic<bool> slowEnabled{false};
uint32_t sequence=0,remaining=0,frames=0;
bool active=false;
bool captureHooks=false;
Counters eyes[2],totals[2];
hookmetrics::Snapshot hookBaseline{};
uint64_t hookGeneration=0;
const char* names[Count]={"camera-game","camera-sync","view","projection","skeleton-game","skeleton-mod",
    "vrs-pipeline","vrs-targets","vrs-draw","hud-bind","depth-bind","fx-setup","fx-finish"};
}
// [debug] profile_slow=1 only (a developer's tool, off by default, so players' games never measure or log this):
// a capture of its own when the game turns slow: SlowPairs pairs in a row averaging over SlowMs, at most one
// each SlowEverySeconds. The requested capture is over in the first seconds of play, and a drop to 10 fps two
// seconds after it (2026-12-22) left no GPU times to say what was slow.
constexpr double SlowMs=70,PauseMs=500,SlowEverySeconds=60;
constexpr uint32_t SlowPairs=30,SlowCapture=120,SlowSequence=900000;
static bool TurnedSlow(){
    if(!slowEnabled.load(std::memory_order_relaxed))return false;
    static double last=0,sum=0,captured=-1e18;static uint32_t pairs=0;
    const double now=Us()/1000,took=now-last;last=now;
    if(remaining||took>PauseMs){pairs=0;sum=0;return false;}   // a capture running, or a loading screen
    sum+=took;if(++pairs<SlowPairs)return false;
    const bool slow=sum/pairs>SlowMs&&now-captured>SlowEverySeconds*1000;
    if(slow){
        captured=now;char line[160];
        std::snprintf(line,sizeof line,"Frame profile: %u pairs averaged %.1f ms, capturing %u with GPU times",pairs,sum/pairs,SlowCapture);
        logging::Write(line);
    }
    pairs=0;sum=0;return slow;
}
double Us(){static const double scale=[](){LARGE_INTEGER f;QueryPerformanceFrequency(&f);return 1e6/f.QuadPart;}();LARGE_INTEGER t;QueryPerformanceCounter(&t);return t.QuadPart*scale;}
void Request(uint32_t n){static uint32_t last=0;if(n&&n!=last)requested.store(n);last=n;}
void ConfigureGpu(bool on){gpuEnabled.store(on,std::memory_order_relaxed);}
void ConfigureLensGpu(bool on){lensGpu.store(on,std::memory_order_relaxed);}
bool LensGpu(){return lensGpu.load(std::memory_order_relaxed);}
void ConfigureLensMask(bool on){lensMask.store(on,std::memory_order_relaxed);}
bool LensMask(){return lensMask.load(std::memory_order_relaxed);}
void ConfigureHooks(bool on){hooksEnabled.store(on,std::memory_order_relaxed);}
void ConfigureSlow(bool on){slowEnabled.store(on,std::memory_order_relaxed);}
bool GpuEnabled(){return gpuEnabled.load(std::memory_order_relaxed);}
void BeginPair(){
    const bool slow=TurnedSlow();
    if(const auto next=requested.exchange(0)){
        sequence=next;remaining=360;frames=0;totals[0]={};totals[1]={};captureHooks=hooksEnabled.load();
        hookmetrics::Stop();hookBaseline=captureHooks?hookmetrics::Start(++hookGeneration):hookmetrics::Read();
        logging::Write(captureHooks?"Frame profile: start 360 gameplay pairs; main eye scopes plus all-thread inclusive hook counters, high-frequency callbacks sampled 1/64; worker times overlap and GPU spans include queue starvation":
            "Frame profile: start 360 gameplay pairs; all-thread hook counters disabled for baseline timing comparison");
    }
    else if(slow){   // no hook counters: they would add to what is measured
        static uint32_t serial=0;
        sequence=SlowSequence+ ++serial;remaining=SlowCapture;frames=0;totals[0]={};totals[1]={};captureHooks=false;
        hookmetrics::Stop();hookBaseline=hookmetrics::Read();
    }
    else if(remaining&&captureHooks&&!hookmetrics::epoch.load())hookmetrics::epoch.store(++hookGeneration);
    active=remaining>0;current=nullptr;eyes[0]={};eyes[1]={};
}
bool Active(){return active;}
void SkipPair(){active=false;current=nullptr;hookmetrics::Stop();}
void BeginEye(unsigned eye){current=active?&eyes[eye&1]:nullptr;}
void FinishPair(double gap,double begin,double left,double right,double end,double cpuL,double cpuR,const FrameTiming& x){
    current=nullptr;if(!active)return;
    ++frames;--remaining;
    char line[640];
    std::snprintf(line,sizeof line,"Frame profile,%u,%u,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%u",
        sequence,frames,gap,begin,left,right,end,cpuL,cpuR,x.waitFrameMs,x.locateMs,x.inputMs,
        x.acquireMs[0],x.acquireMs[1],x.copySubmitMs[0],x.copySubmitMs[1],x.waitGpuMs,x.releaseMs,x.submitMs,
        x.gpuSceneMs[0],x.gpuSceneMs[1],x.gpuEffectsMs[0],x.gpuEffectsMs[1],x.gpuCopyMs[0],x.gpuCopyMs[1],x.gpuValid?1:0);
    logging::Write(line);
    for(int e=0;e<2;++e)for(int b=0;b<Count;++b){auto& t=totals[e][b];const auto& s=eyes[e][b];t.calls+=s.calls;t.samples+=s.samples;t.us+=s.us;}
    if(frames%120==0){
        for(int e=0;e<2;++e)for(int b=0;b<Count;++b){const auto& c=totals[e][b];
            std::snprintf(line,sizeof line,"Frame scope,%u,%u,%d,%s,%llu,%llu,%.3f",sequence,frames,e,names[b],(unsigned long long)c.calls,(unsigned long long)c.samples,c.samples?c.us*c.calls/c.samples/frames/1000:0);
            logging::Write(line);
        }
        if(!remaining)hookmetrics::Stop();
        const auto snapshot=hookmetrics::Read();
        for(unsigned t=0;captureHooks&&t<hookmetrics::MaxThreads;++t)if(snapshot[t].id)for(int b=0;b<hookmetrics::Count;++b) {
            const auto& now=snapshot[t].counters[b];const auto& before=hookBaseline[t].counters[b];
            const auto calls=now.calls-before.calls,samples=now.samples-before.samples;
            if(!calls)continue;
            const double estimate=samples?double(now.nanos-before.nanos)*double(calls)/double(samples)/frames/1e6:0;
            std::snprintf(line,sizeof line,"Frame hook,%u,%u,%llu,%s,%llu,%llu,%.3f,%llu",sequence,frames,
                (unsigned long long)snapshot[t].id,hookmetrics::Names[b],(unsigned long long)calls,
                (unsigned long long)samples,estimate,(unsigned long long)(now.bytes-before.bytes));
            logging::Write(line);
        }
        if(hookmetrics::overflow.load())logging::Write("Frame profile: all-thread registry full; some threads are not included");
    }
    if(!remaining){active=false;logging::Write("Frame profile: complete; diagnostic scopes and GPU queries idle");}
}
}
