// [game_patches]: see game_patches.h. Everything here but Configure and the hooks of the once-per-pair patches
// runs on the draw thread, between frames; those hooks run inside an eye pass and say which thread each is on.
#include <windows.h>
#include <intrin.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <mutex>
#include <string>
#include <vector>
#include "game_patches.h"
#include "game_patch_signatures.h"
#include "sigscan.h"
#include "memory.h"
#include "logging.h"
#include "d2rcam.h"
#include "../steamvr/game_patch_plan.h"
#include "../steamvr/cull_volume.h"
#include "../steamvr/shadow_view.h"
#include "../steamvr/foveation.h"
#include "../steamvr/profile.h"
#include "../steamvr/native_lock.h"

namespace headskip { int CountModels(bool on); }   // vr/head_skip.cpp

namespace framevr {
void* GameSwapchainNative();
void SealPaletteReads(uint32_t slots);
void RetirePaletteSlot(unsigned slot);
}   // steamvr/transport.h: the window's swap chain below ReShade, or null

namespace gamepatches {
namespace {
using namespace abi;
using gamepatch::SigMatches;

enum class State : uint8_t { Off, Waiting, Applied, Refused };
const char* Name(State s) {
    return s == State::Off ? "off" : s == State::Applied ? "applied" : s == State::Refused ? "refused" : "waiting for the game's code";
}

void Say(const std::string& text) { framevr::logging::Write(("Frame game patches: " + text).c_str()); }

// The game's code is decrypted as it is first run. A place whose bytes differ is looked at again on later
// frames, and given up after this many looks (the code of a frame's draw has run after the first frames).
constexpr uint32_t MaxLooks = 40, LookEvery = 16;

struct Patch {
    const char* key;                    // the name in [game_patches]
    std::atomic<bool> wanted{false};
    State state = State::Off;           // draw thread only
    uint32_t looks = 0;
    uint32_t maxLooks = MaxLooks;       // looks before a place that differs is given up
    explicit Patch(const char* k, uint32_t most = MaxLooks) : key(k), maxLooks(most) {}
};

// One stretch of the game's code as it is now. False (and `differs` set) when it cannot be read or is not
// what the fingerprint says.
template <size_t N>
bool Holds(uint64_t rva, const uint16_t (&sig)[N], uint8_t* live, uint64_t& differs) {
    const uintptr_t at = d2rsig::Addr(rva);
    if (at && framevr::ReadMemory(live, reinterpret_cast<const void*>(at), N) && SigMatches(live, sig, N)) return true;
    differs = rva;
    return false;
}

std::string Hex(uint64_t v) {
    char text[24];
    snprintf(text, sizeof text, "0x%llX", static_cast<unsigned long long>(v));
    return text;
}

// A place that did not hold: looked at again later, or given up (said once).
void NotYet(Patch& p, uint64_t differs) {
    if (++p.looks < p.maxLooks) { p.state = State::Waiting; return; }
    p.state = State::Refused;
    Say(std::string(p.key) + " refused: bytes differ at RVA " + Hex(differs) + " (the game's code there is not what this mod knows; the game is left as it is)");
}
void Refuse(Patch& p, const std::string& why) {
    p.state = State::Refused;
    Say(std::string(p.key) + " refused: " + why + " (nothing more is written)");
}

// --- transparent_filter -----------------------------------------------------------------------------------
// One page for the cave, within a relative jump of `near`: free address space is looked for above the
// place, then below it, as hook libraries do. Never freed: a few bytes, for the life of the game.
void* PageNear(uintptr_t around) {
    SYSTEM_INFO si{};
    GetSystemInfo(&si);
    const uintptr_t gran = si.dwAllocationGranularity ? si.dwAllocationGranularity : 0x10000;
    const uintptr_t reach = 0x7FE00000;   // 2 GB less 2 MB: the jumps are a few bytes from `around` and the page's start
    const uintptr_t lowest = std::max<uintptr_t>(reinterpret_cast<uintptr_t>(si.lpMinimumApplicationAddress), around > reach ? around - reach : 0);
    const uintptr_t highest = std::min<uintptr_t>(reinterpret_cast<uintptr_t>(si.lpMaximumApplicationAddress), around + reach);
    const SIZE_T size = 0x1000;
    const auto up = [gran](uintptr_t v) { return (v + gran - 1) / gran * gran; };
    MEMORY_BASIC_INFORMATION mbi{};
    int steps = 0;
    for (uintptr_t at = up(around); at + size <= highest && steps < 4096; ++steps) {
        if (!VirtualQuery(reinterpret_cast<void*>(at), &mbi, sizeof mbi)) break;
        if (mbi.State == MEM_FREE) {
            if (void* p = VirtualAlloc(reinterpret_cast<void*>(at), size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE)) return p;
            at += gran;   // refused here: the next place an allocation may start
            continue;
        }
        at = up(reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize);   // past this used stretch
    }
    steps = 0;
    for (uintptr_t at = around / gran * gran; at >= lowest + gran && steps < 4096; ++steps) {
        at -= gran;
        if (!VirtualQuery(reinterpret_cast<void*>(at), &mbi, sizeof mbi)) break;
        if (mbi.State == MEM_FREE) {
            if (void* p = VirtualAlloc(reinterpret_cast<void*>(at), size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE)) return p;
            continue;
        }
        const uintptr_t base = reinterpret_cast<uintptr_t>(mbi.AllocationBase ? mbi.AllocationBase : mbi.BaseAddress);
        at = base / gran * gran;   // below this used stretch next
    }
    return nullptr;
}

Patch filter{"transparent_filter"};
uint8_t* filterCave = nullptr;                              // the page; its code is written once
uint8_t filterWas[gamepatch::FilterSiteBytes] = {};         // the game's 8 bytes
uint8_t filterNow[gamepatch::FilterSiteBytes] = {};         // ours

void ApplyFilter() {
    uint8_t head[sizeof FilterHeadSig / 2], loop[sizeof FilterLoopSig / 2], skip[sizeof FilterSkipSig / 2];
    uint64_t differs = 0;
    if (!Holds(FilterHeadRva, FilterHeadSig, head, differs) || !Holds(FilterLoopRva, FilterLoopSig, loop, differs) ||
        !Holds(FilterSkipRva, FilterSkipSig, skip, differs)) return NotYet(filter, differs);
    // Nothing in the function may jump into the middle of the instruction the jump replaces.
    const uintptr_t function = d2rsig::Addr(FilterFunctionRva), site = d2rsig::Addr(FilterLoopRva), skipAt = d2rsig::Addr(FilterSkipRva);
    std::vector<uint8_t> body(size_t(FilterFunctionEnd - FilterFunctionRva));
    if (!function || !framevr::ReadMemory(body.data(), reinterpret_cast<const void*>(function), body.size())) return NotYet(filter, FilterFunctionRva);
    if (gamepatch::BranchesInto(body.data(), body.size(), function, site + 1, site + gamepatch::FilterLoadBytes - 1))
        return Refuse(filter, "a jump in the game's function at RVA " + Hex(FilterFunctionRva) + " may land inside the instruction at RVA " + Hex(FilterLoopRva));
    if (!filterCave) {
        auto* page = static_cast<uint8_t*>(PageNear(site));
        if (!page) return Refuse(filter, "no free memory within a relative jump of the game's code for the few bytes of new code");
        const gamepatch::FilterPlan plan = gamepatch::PlanFilter(site, skipAt, reinterpret_cast<uintptr_t>(page), loop[gamepatch::FilterLoadBytes]);
        DWORD old = 0;
        if (!plan.ok) { VirtualFree(page, 0, MEM_RELEASE); return Refuse(filter, "the new code would be out of a relative jump's reach"); }
        std::memset(page, 0xCC, 0x1000);
        std::memcpy(page, plan.cave, sizeof plan.cave);
        if (!VirtualProtect(page, 0x1000, PAGE_EXECUTE_READ, &old)) { VirtualFree(page, 0, MEM_RELEASE); return Refuse(filter, "the new code's page could not be made runnable"); }
        FlushInstructionCache(GetCurrentProcess(), page, 0x1000);
        std::memcpy(filterWas, loop, sizeof filterWas);
        std::memcpy(filterNow, plan.site, sizeof filterNow);
        filterCave = page;
    }
    // The loader's checked write: the 8 bytes must still be the game's. One aligned 8 bytes, between frames.
    if (!d2rsig::Patch(FilterLoopRva, filterWas, sizeof filterWas, filterNow, sizeof filterNow)) return Refuse(filter, "the loader refused the write at RVA " + Hex(FilterLoopRva));
    uint8_t back[sizeof filterNow] = {};
    if (!framevr::ReadMemory(back, reinterpret_cast<const void*>(site), sizeof back) || std::memcmp(back, filterNow, sizeof back))
        return Refuse(filter, "the loader took the write at RVA " + Hex(FilterLoopRva) + " but the bytes there are not what was written");
    filter.state = State::Applied;
    char text[320];
    snprintf(text, sizeof text, "transparent_filter applied: the transparent pass's Ghost filter tests a draw record's flags before it reads "
             "the record's constants (jump at RVA 0x%llX to %u bytes of new code at 0x%llX; %u bytes of the game's code proven first)",
             static_cast<unsigned long long>(FilterLoopRva), unsigned(gamepatch::FilterCaveBytes), static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(filterCave)),
             unsigned(sizeof head + sizeof loop + sizeof skip));
    Say(text);
}

void RemoveFilter() {
    if (d2rsig::Patch(FilterLoopRva, filterNow, sizeof filterNow, filterWas, sizeof filterWas)) {
        filter.state = State::Off;
        Say("transparent_filter taken out: the game's own bytes are back at RVA " + Hex(FilterLoopRva));
    } else {
        filter.state = State::Refused;   // stays as it is; not tried again
        Say("transparent_filter could NOT be taken out: the loader refused the write at RVA " + Hex(FilterLoopRva) + "; it stays in until the game is closed");
    }
}

// --- profiler_accounting ---------------------------------------------------------------------------------------
Patch account{"profiler_accounting"};

void ApplyAccount() {
    uint8_t call[sizeof AccountCallSig / 2], body[sizeof AccountSig / 2];
    uint64_t differs = 0;
    if (!Holds(AccountCallRva, AccountCallSig, call, differs) || !Holds(AccountRva, AccountSig, body, differs)) return NotYet(account, differs);
    const uint8_t was[2] = {call[AccountJumpAt], call[AccountJumpAt + 1]}, now[2] = {AccountJumpAlways, call[AccountJumpAt + 1]};
    if (!d2rsig::Patch(AccountCallRva + AccountJumpAt, was, sizeof was, now, sizeof now)) return Refuse(account, "the loader refused the write at RVA " + Hex(AccountCallRva + AccountJumpAt));
    account.state = State::Applied;
    Say("profiler_accounting applied: a draw no longer takes the game's GPU profiler lock to be counted (the jump at RVA " + Hex(AccountCallRva + AccountJumpAt) +
        " is taken always; " + std::to_string(sizeof call + sizeof body) + " bytes of the game's code proven first). The game's own profiling windows would show no draws or primitives per scope");
}

void RemoveAccount() {
    const uint8_t now[2] = {AccountJumpAlways, uint8_t(AccountCallSig[AccountJumpAt + 1])}, was[2] = {uint8_t(AccountCallSig[AccountJumpAt]), uint8_t(AccountCallSig[AccountJumpAt + 1])};
    if (d2rsig::Patch(AccountCallRva + AccountJumpAt, now, sizeof now, was, sizeof was)) {
        account.state = State::Off;
        Say("profiler_accounting taken out: the game's own bytes are back at RVA " + Hex(AccountCallRva + AccountJumpAt));
    } else {
        account.state = State::Refused;
        Say("profiler_accounting could NOT be taken out: the loader refused the write at RVA " + Hex(AccountCallRva + AccountJumpAt) + "; it stays in until the game is closed");
    }
}

// --- draw_debug_names ------------------------------------------------------------------------------------------
Patch names{"draw_debug_names"};
int32_t levelWas = 0;          // the game's level before it was lowered
bool levelWritten = false;

void ApplyNames() {
    uint8_t get[sizeof LevelGetSig / 2], set[sizeof LevelSetSig / 2], begin[sizeof DrawNameBeginSig / 2], end[sizeof DrawNameEndSig / 2],
        eventBegin[sizeof EventBeginSig / 2], eventEnd[sizeof EventEndSig / 2];
    uint64_t differs = 0;
    if (!Holds(LevelGetRva, LevelGetSig, get, differs) || !Holds(LevelSetRva, LevelSetSig, set, differs) ||
        !Holds(DrawNameBeginRva, DrawNameBeginSig, begin, differs) || !Holds(DrawNameEndRva, DrawNameEndSig, end, differs) ||
        !Holds(EventBeginRva, EventBeginSig, eventBegin, differs) || !Holds(EventEndRva, EventEndSig, eventEnd, differs)) return NotYet(names, differs);
    const uintptr_t at = d2rsig::Addr(LevelRva);
    int32_t level = 0;
    if (!at || !framevr::ReadMemory(&level, reinterpret_cast<const void*>(at), sizeof level)) return NotYet(names, LevelRva);
    switch (gamepatch::LevelDecision(level)) {
    case gamepatch::Level::Refuse:
        return Refuse(names, "the number at RVA " + Hex(LevelRva) + " is " + std::to_string(level) + ", not a debug event level");
    case gamepatch::Level::Leave:
        names.state = State::Applied;
        levelWritten = false;
        Say("draw_debug_names applied: nothing to change, the game's debug event level is " + std::to_string(level) + " - it does not name its draws");
        return;
    case gamepatch::Level::Lower: break;
    }
    const int32_t lowered = gamepatch::LevelWithoutDrawNames;
    int32_t back = 0;
    if (!framevr::WriteMemory(reinterpret_cast<void*>(at), &lowered, sizeof lowered) ||
        !framevr::ReadMemory(&back, reinterpret_cast<const void*>(at), sizeof back) || back != lowered)
        return Refuse(names, "the debug event level at RVA " + Hex(LevelRva) + " could not be written");
    levelWas = level;
    levelWritten = true;
    names.state = State::Applied;
    Say("draw_debug_names applied: the game's debug event level " + std::to_string(level) + " -> " + std::to_string(lowered) +
        " (the int at RVA " + Hex(LevelRva) + "): a draw is no longer given a formatted name and its own debug event, the passes keep theirs");
}

void RemoveNames() {
    names.state = State::Off;
    if (!levelWritten) { Say("draw_debug_names off: nothing had been changed"); return; }
    levelWritten = false;
    const uintptr_t at = d2rsig::Addr(LevelRva);
    int32_t level = 0;
    if (at && framevr::ReadMemory(&level, reinterpret_cast<const void*>(at), sizeof level) && level == gamepatch::LevelWithoutDrawNames &&
        framevr::WriteMemory(reinterpret_cast<void*>(at), &levelWas, sizeof levelWas))
        Say("draw_debug_names taken out: the game's debug event level is " + std::to_string(levelWas) + " again");
    else
        Say("draw_debug_names off: the game's debug event level is no longer what this mod wrote (" + std::to_string(level) + "); left as it is");
}

// --- selection_walk --------------------------------------------------------------------------------------------
Patch selection{"selection_walk"};
uint8_t selectionWas[gamepatch::CallBytes] = {}, selectionNow[gamepatch::CallBytes] = {};

void ApplySelection() {
    uint8_t live[sizeof SelectionCallSig / 2];
    uint64_t differs = 0;
    // The game's own window test after the call, or D2RLoader 1.4.0's jump in its place.
    if (!Holds(SelectionCallRva, SelectionCallSig, live, differs) && !Holds(SelectionCallRva, SelectionCallSigLoader, live, differs))
        return NotYet(selection, differs);
    // Nothing in the function may jump into the middle of the call.
    const uint64_t callRva = SelectionCallRva + SelectionCallAt;
    const uintptr_t function = d2rsig::Addr(SelectionFunctionRva), site = d2rsig::Addr(callRva);
    std::vector<uint8_t> body(size_t(SelectionFunctionEnd - SelectionFunctionRva));
    if (!function || !site || !framevr::ReadMemory(body.data(), reinterpret_cast<const void*>(function), body.size())) return NotYet(selection, SelectionFunctionRva);
    if (gamepatch::BranchesIntoInstruction(body.data(), body.size(), function, size_t(site - function), gamepatch::CallBytes))
        return Refuse(selection, "a jump in the game's function at RVA " + Hex(SelectionFunctionRva) + " may land inside the call at RVA " + Hex(callRva));
    const gamepatch::CallNop plan = gamepatch::PlanCallNop(live + SelectionCallAt);
    if (!plan.ok) return Refuse(selection, "no call at RVA " + Hex(callRva));
    std::memcpy(selectionWas, live + SelectionCallAt, sizeof selectionWas);
    std::memcpy(selectionNow, plan.bytes, sizeof selectionNow);
    if (!d2rsig::Patch(callRva, selectionWas, sizeof selectionWas, selectionNow, sizeof selectionNow)) return Refuse(selection, "the loader refused the write at RVA " + Hex(callRva));
    selection.state = State::Applied;
    Say("selection_walk applied: the debug selection tool no longer walks every drawn entity in each eye pass (the call at RVA " + Hex(callRva) +
        " is five bytes that do nothing; " + std::to_string(sizeof live) + " bytes of the game's code proven first). The game's own selection marquee would mark nothing");
}

void RemoveSelection() {
    const uint64_t callRva = SelectionCallRva + SelectionCallAt;
    if (d2rsig::Patch(callRva, selectionNow, sizeof selectionNow, selectionWas, sizeof selectionWas)) {
        selection.state = State::Off;
        Say("selection_walk taken out: the game's own bytes are back at RVA " + Hex(callRva));
    } else {
        selection.state = State::Refused;
        Say("selection_walk could NOT be taken out: the loader refused the write at RVA " + Hex(callRva) + "; it stays in until the game is closed");
    }
}

// --- once per pair: which pass, and the hooks ---------------------------------------------------------------------
// The pass is written on the draw thread between a pair's draws (EyePass) and read by hooks during one. The
// two cull kicks and the shadow update run on the draw thread; the shadow collect and the two shadow draws
// are render tasks on any thread, and read only `shadowsKept` and `keptPasses`, which the update hook wrote
// before the pass's tasks were started and nothing writes again until the pass has ended.
std::atomic<uint8_t> passNow{uint8_t(gamepatch::Pass::Alone)};
static_assert(uint8_t(Pass::Alone) == uint8_t(gamepatch::Pass::Alone) && uint8_t(Pass::First) == uint8_t(gamepatch::Pass::First) &&
              uint8_t(Pass::Second) == uint8_t(gamepatch::Pass::Second), "the two Pass enums are one");

using Fn4 = uintptr_t (*)(uintptr_t, uintptr_t, uintptr_t, uintptr_t);
using Fn5 = uintptr_t (*)(uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t);
using Fn6 = uintptr_t (*)(uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t);

// The loader switches its detour on just before it publishes the way back to the game's function; a call
// that arrives in between waits for it (as vr/render_task_hooks.cpp does).
template <class Fn>
inline Fn Original(Fn& published) noexcept {
    auto& slot = reinterpret_cast<Fn const volatile&>(published);
    Fn call = slot;
    for (unsigned i = 0; !call; ++i) {
        if (i < 4096) YieldProcessor(); else SwitchToThread();
        call = slot;
    }
    return call;
}

// A hook over the first `bytes` of a function whose fingerprint was proven just before. It stays for the
// life of the game: a patch that is off makes its hooks pass every call through.
template <size_t N, class Fn>
bool HookIn(uint64_t rva, const uint16_t (&sig)[N], uint32_t bytes, Fn detour, Fn* original) {
    uint8_t expected[N];
    for (size_t i = 0; i < N; ++i) expected[i] = uint8_t(sig[i]);
    return bytes <= N && d2rsig::Hook(rva, expected, bytes, reinterpret_cast<void*>(detour), reinterpret_cast<void**>(original));
}

// --- shadow_view -----------------------------------------------------------------------------------------------
// An eye drawn on its own (by turns) has a shadow map of its own each time, with every caster all round the hero in
// it. In the hooks of cull_once and shadows_once: the main cull says what this pass's picture shows, the shadow
// update which views were fitted, and the casters' cull then gets the sun's matrix with its sides moved in to what
// the picture can show a shadow on (steamvr/shadow_view.h). A pair's map serves both eyes and stays the game's.
Patch shadowView{"shadow_view"};
std::atomic<bool> shadowViewOn{false};
constexpr double ShadowViewAround = 16;       // world units round the eye whose casters all stay (a metre is 2 to 8)
struct ShadowViewPass {                       // draw thread only; this pass's own, cleared where the next begins
    bool seen = false;                        // the main cull ran: its matrix is in `eye`
    uintptr_t passes = 0;                     // the shadow passes object the game has just fitted
    float eye[16] = {};
    bool two = false;                         // `next`: the picture the other eye draws after this one, about here
    float next[16] = {};
} shadowViewPass;

// The cull matrix to use for the casters: false = the game's own. pad: over 0, the map is to serve the other eye's
// next picture too, from up to that much farther on. area: the part of the map it holds.
bool ShadowViewCrop(uintptr_t matrix, float out[16], double pad = 0, shadowview::Rect* area = nullptr) {
    const ShadowViewPass& now = shadowViewPass;
    if (!shadowViewOn.load(std::memory_order_relaxed) || !now.seen || !now.passes || !matrix ||
        gamepatch::Pass(passNow.load(std::memory_order_relaxed)) != gamepatch::Pass::Alone) return false;
    float sun[16], fitted[16], other[16];
    std::memcpy(sun, reinterpret_cast<const void*>(matrix), sizeof sun);
    std::memcpy(fitted, reinterpret_cast<const void*>(now.passes + ShadowViewMatrix), sizeof fitted);
    if (std::memcmp(sun, fitted, sizeof sun)) return false;   // not the view the game fitted in this pass
    const uintptr_t second = now.passes + ShadowViewSize;
    const bool two = *reinterpret_cast<const uint8_t*>(second + ShadowViewOn) != 0;
    if (two) std::memcpy(other, reinterpret_cast<const void*>(second + ShadowViewMatrix), sizeof other);
    return shadowview::Crop(sun, two ? other : nullptr, now.eye, ShadowViewAround, out, area, pad > 0 && now.two ? now.next : nullptr, pad);
}

// --- shadows_once ----------------------------------------------------------------------------------------------
Patch shadows{"shadows_once"};
std::atomic<bool> shadowsOn{false};           // applied and wanted
std::atomic<bool> shadowsKept{false};         // this pass keeps the first pass's views, shadow map and culled casters
std::atomic<uintptr_t> keptPasses{0};         // the shadow passes object that is so
gamepatch::ShadowPair shadowPair;             // draw thread only
Fn6 originalShadowUpdate = nullptr;
Fn4 originalShadowCollect = nullptr, originalShadowKick = nullptr;
Fn5 originalShadowRender = nullptr;
Fn4 shadowSpot = nullptr;                     // the game's spot light update
Fn4 shadowBucket = nullptr;                   // the game's bucket lookup: (Frame*, name*) -> bucket*
uintptr_t shadowBucketName[2] = {};
bool shadowHooksIn = false;
std::atomic<uint32_t> shadowsKeptPasses{0}, shadowsOwnPasses{0}, shadowCollectsOut{0}, shadowDrawsOut{0}, shadowKicksOut{0};

// Standalone By turns draws only. The existing verified hooks run in order:
// fit, kick, collect, render. Do not retain game pointers for dereferencing in
// another frame. No locks are held while calling into the renderer.
struct SunHistory {
    framevr::NativeMutex lock;
    gamepatch::SunFrame current{},previous{};
    uintptr_t frame=0;
    bool kicked=false;
    bool held=false;   // the light stood still between the last two draws: worth drawing the next map for both eyes
    std::atomic<uint64_t> serial{0};
    std::atomic<bool> watching{false};
    std::atomic<uint32_t> compared{0},reused{0};
} sunHistory;

// The map drawn for two turns is wider by this on each side: the eyes' distance, and the head's turn in a frame.
constexpr double SunPad = 0.06;

bool KeepSun(uintptr_t view,uintptr_t frame,uintptr_t camera,uintptr_t flag,uintptr_t bucket,
             gamepatch::SunFrame& drawn) {
    auto& h=sunHistory;
    if(uint32_t(flag)!=0x2000 || !h.watching.load(std::memory_order_acquire))return false;
    std::lock_guard lock(h.lock);
    // At most one attempt per pass. An unexpected second draw invalidates it.
    const auto now=h.current;
    h.current={};
    const auto prior=h.previous;
    h.previous={};
    if(!view||view!=now.view||!camera||!bucket||!frame||frame!=h.frame||!h.kicked||!now.casters||
       !*reinterpret_cast<const uint8_t*>(view+ShadowViewOn))return false;
    auto candidate=now;
    candidate.at=GetTickCount64();
    std::memcpy(&candidate.light,reinterpret_cast<const void*>(view+ShadowLightLevel),sizeof(float));
    std::memcpy(candidate.fit,reinterpret_cast<const void*>(view+ShadowViewMatrix),sizeof candidate.fit);
    if(!std::isfinite(candidate.light)||candidate.light<=0)return false;
    for(int i=0;i<16;++i)if(!std::isfinite(candidate.fit[i]))return false;
    if(prior.serial){
        h.held=gamepatch::SunHeld(prior,candidate);
        h.compared.fetch_add(1,std::memory_order_relaxed);
    }
    if(gamepatch::SameSun(prior,candidate)){
        h.reused.fetch_add(1,std::memory_order_relaxed);
        return true;
    }
    drawn=candidate;
    return false;
}

uintptr_t ShadowUpdateHook(uintptr_t passes, uintptr_t settings, uintptr_t context, uintptr_t registry, uintptr_t camera, uintptr_t bounds) {
    const Fn6 call = Original(originalShadowUpdate);
    const bool on = shadowsOn.load(std::memory_order_relaxed);
    const auto pass = gamepatch::Pass(passNow.load(std::memory_order_relaxed));
    // The camera's "look-at point set" byte: the game's fit reads the same byte of the same object next.
    const bool lookAt = on && pass != gamepatch::Pass::Alone && camera && *reinterpret_cast<const uint8_t*>(camera + CameraHasLookAt) != 0;
    if (gamepatch::ShadowUpdate(on, pass, passes, lookAt, shadowPair) == gamepatch::Shadow::Keep) {
        // The two views stay as the first pass fitted them; the spot lights are this pass's own.
        shadowSpot(passes + ShadowSpotOffset, settings, context, camera);
        keptPasses.store(passes, std::memory_order_relaxed);
        shadowsKept.store(true, std::memory_order_release);
        shadowsKeptPasses.fetch_add(1, std::memory_order_relaxed);
        return 0;
    }
    if (on && pass == gamepatch::Pass::Second) shadowsOwnPasses.fetch_add(1, std::memory_order_relaxed);
    if(sunHistory.watching.load(std::memory_order_acquire)){
        std::lock_guard lock(sunHistory.lock);
        if(pass!=gamepatch::Pass::Alone||!on||!camera||!passes||sunHistory.current.view||
           !*reinterpret_cast<const uint8_t*>(camera+CameraHasLookAt))sunHistory.current={};
        else sunHistory.current.view=passes;
    }
    shadowViewPass.passes = passes;
    return call(passes, settings, context, registry, camera, bounds);
}

uintptr_t ShadowKickHook(uintptr_t registry, uintptr_t list, uintptr_t matrix, uintptr_t d) {
    const Fn4 call = Original(originalShadowKick);
    if (!shadowsKept.load(std::memory_order_acquire)) {
        alignas(16) float crop[16];
        double pad = 0;
        if(sunHistory.watching.load(std::memory_order_acquire)){   // no map to take over in this pass, and the next may take this one
            std::lock_guard lock(sunHistory.lock);
            if(sunHistory.held && sunHistory.previous.serial+1!=sunHistory.current.serial)pad=SunPad;
        }
        shadowview::Rect area = shadowview::Whole;
        const bool cropped = ShadowViewCrop(matrix, crop, pad, &area);
        if(sunHistory.watching.load(std::memory_order_acquire)){
            std::lock_guard lock(sunHistory.lock);
            auto& current=sunHistory.current;
            if(!matrix||!current.view||sunHistory.kicked)current={};
            else {
                current.area=area;   // whole when it was not cropped
                sunHistory.kicked=true;
            }
        }
        shadowViewPass = {};
        return call(registry, list, cropped ? reinterpret_cast<uintptr_t>(crop) : matrix, d);   // copied into the jobs, as the main cull's is
    }
    shadowKicksOut.fetch_add(1, std::memory_order_relaxed);   // the list stays empty: the game's own test leaves the wait out
    return 0;
}

uintptr_t ShadowCollectHook(uintptr_t passes, uintptr_t settings, uintptr_t frame, uintptr_t d) {
    const Fn4 call = Original(originalShadowCollect);
    if (!shadowsKept.load(std::memory_order_acquire) || passes != keptPasses.load(std::memory_order_relaxed) || !frame) {
        const auto result=call(passes,settings,frame,d);
        if(frame && sunHistory.watching.load(std::memory_order_acquire)){
            const auto bucket=shadowBucket(frame,shadowBucketName[0],0,0);
            std::lock_guard lock(sunHistory.lock);
            if(bucket && passes==sunHistory.current.view && !sunHistory.frame){
                sunHistory.frame=frame;
                std::memcpy(&sunHistory.current.casters,reinterpret_cast<const void*>(bucket+ShadowBucketCount),sizeof(uint64_t));
            }else sunHistory.current={};
        }
        return result;
    }
    // What the game does first, and all it does when both views are off: the two buckets, emptied.
    for (const uintptr_t name : shadowBucketName)
        if (const uintptr_t bucket = shadowBucket(frame, name, 0, 0)) *reinterpret_cast<uint64_t*>(bucket + ShadowBucketCount) = 0;
    shadowCollectsOut.fetch_add(1, std::memory_order_relaxed);
    return 0;
}

uintptr_t ShadowRenderHook(uintptr_t view, uintptr_t frame, uintptr_t camera, uintptr_t flag, uintptr_t bucket) {
    const Fn5 call = Original(originalShadowRender);
    if (shadowsKept.load(std::memory_order_acquire)) {
        const uintptr_t passes = keptPasses.load(std::memory_order_relaxed);
        if (view == passes || view == passes + ShadowViewSize) {   // the slice keeps what the first pass drew
            shadowDrawsOut.fetch_add(1, std::memory_order_relaxed);
            return 0;
        }
    }
    if(!sunHistory.watching.load(std::memory_order_acquire)||uint32_t(flag)!=0x2000)
        return call(view, frame, camera, flag, bucket);
    gamepatch::SunFrame drawn{};
    if(KeepSun(view,frame,camera,flag,bucket,drawn))return 0;
    const auto result=call(view,frame,camera,flag,bucket);
    if(drawn.serial){
        std::lock_guard lock(sunHistory.lock);
        if(sunHistory.serial==drawn.serial)sunHistory.previous=drawn;
    }
    return result;
}

void ApplyShadows() {
    if (!shadowHooksIn) {
        uint8_t live[128];
        uint64_t differs = 0;
        static_assert(sizeof ShadowBucketsSig / 2 <= sizeof live && sizeof ShadowKickCallSig / 2 <= sizeof live && sizeof ShadowRenderNegativeCallSig / 2 <= sizeof live);
        if (!Holds(ShadowUpdateRva, ShadowUpdateSig, live, differs) || !Holds(ShadowSpotCallRva, ShadowSpotCallSig, live, differs) ||
            !Holds(ShadowSpotRva, ShadowSpotSig, live, differs) || !Holds(ShadowFitCentreRva, ShadowFitCentreSig, live, differs) ||
            !Holds(ShadowFitExtentRva, ShadowFitExtentSig, live, differs) || !Holds(ShadowCollectRva, ShadowCollectSig, live, differs) ||
            !Holds(ShadowBucketsRva, ShadowBucketsSig, live, differs) || !Holds(ShadowBucketLookupRva, ShadowBucketLookupSig, live, differs) ||
            !Holds(ShadowRenderRva, ShadowRenderSig, live, differs) || !Holds(ShadowRenderPassRva, ShadowRenderPassSig, live, differs) ||
            !Holds(ShadowRenderEndRva, ShadowRenderEndSig, live, differs) || !Holds(ShadowRenderSunCallRva, ShadowRenderSunCallSig, live, differs) ||
            !Holds(ShadowRenderNegativeCallRva, ShadowRenderNegativeCallSig, live, differs) || !Holds(ShadowKickRva, CullKickSig, live, differs) ||
            !Holds(ShadowKickCallRva, ShadowKickCallSig, live, differs) || !Holds(ShadowWaitRva, ShadowWaitSig, live, differs))
            return NotYet(shadows, differs);
        shadowSpot = reinterpret_cast<Fn4>(d2rsig::Addr(ShadowSpotRva));
        shadowBucket = reinterpret_cast<Fn4>(d2rsig::Addr(ShadowBucketLookupRva));
        for (int i = 0; i < 2; ++i) shadowBucketName[i] = d2rsig::Addr(ShadowBucketNameRva[i]);
        if (!shadowSpot || !shadowBucket || !shadowBucketName[0] || !shadowBucketName[1]) return NotYet(shadows, ShadowSpotRva);
        // Four hooks, each over whole instructions of a proven prologue. One refused leaves the others in, passing
        // every call through: nothing is kept for a second pass unless all four are in.
        if (!originalShadowUpdate && !HookIn(ShadowUpdateRva, ShadowUpdateSig, ShadowUpdateHookBytes, &ShadowUpdateHook, &originalShadowUpdate))
            return Refuse(shadows, "the hook at RVA " + Hex(ShadowUpdateRva) + " was refused");
        if (!originalShadowKick && !HookIn(ShadowKickRva, CullKickSig, CullKickHookBytes, &ShadowKickHook, &originalShadowKick))
            return Refuse(shadows, "the hook at RVA " + Hex(ShadowKickRva) + " was refused");
        if (!originalShadowCollect && !HookIn(ShadowCollectRva, ShadowCollectSig, ShadowCollectHookBytes, &ShadowCollectHook, &originalShadowCollect))
            return Refuse(shadows, "the hook at RVA " + Hex(ShadowCollectRva) + " was refused");
        if (!originalShadowRender && !HookIn(ShadowRenderRva, ShadowRenderSig, ShadowRenderHookBytes, &ShadowRenderHook, &originalShadowRender))
            return Refuse(shadows, "the hook at RVA " + Hex(ShadowRenderRva) + " was refused");
        shadowHooksIn = true;
    }
    shadowPair = {};
    shadowsOn.store(true);
    shadows.state = State::Applied;
    Say("shadows_once applied: the second eye pass of a pair keeps the first's sun and negative-light shadow views, shadow map and culled casters "
        "(hooks at RVA " + Hex(ShadowUpdateRva) + " the fit, " + Hex(ShadowKickRva) + " the casters' cull, " + Hex(ShadowCollectRva) + " the collect, " +
        Hex(ShadowRenderRva) + " the draw; 16 stretches of the game's code proven first). Every other draw, and a pair whose camera has no look-at point, runs as the game does");
}

void RemoveShadows() {
    shadowsOn.store(false);
    shadows.state = State::Off;
    Say("shadows_once off: its four hooks stay in the game's code and pass every call through");
}

// --- cull_once -------------------------------------------------------------------------------------------------
Patch cullOnce{"cull_once"};
std::atomic<bool> cullOn{false};
Fn4 originalCullKick = nullptr;
bool cullHookIn = false;
constexpr double CullMargin = 0.03;           // each side of the volume wider by this tangent (1.7 degrees), the apex set back by this share
struct CullPair {                             // draw thread only
    bool first = false;                       // the first pass's own matrix is in `left`
    bool combined = false;                    // the first pass culled with `volume`
    float left[16] = {}, volume[16] = {};
} cullPair;
bool cullRelationOk = false;                  // the second eye's matrix in terms of the first's, from the pair before
double cullRelation[16] = {};
std::atomic<uint32_t> cullSkipped{0}, cullOutside{0}, cullNoVolume{0};

// [render] lens_culling: the game culls objects to the camera's whole projection, the wide symmetric one. This
// narrows a pass's cull to the eye's drawn area, the rectangle its pixels are clipped to (foveation.h EdgeCullAreaNow,
// cullvolume::Crop), wider by CullMargin: a box culled for it has no pixel inside the scissor. Objects are culled against
// flat planes, the rectangle's four sides: its round corners cull none, its sides moved in at the high levels do. Only the
// camera's cull: the shadow casters have their own kick (shadows_once) and matrices.
enum class Sample : uint8_t { None, Whole, Narrow };
struct CullSampling {                         // draw thread only
    uint32_t frame = 0;
    bool whole = false;                       // this frame culls with the whole projection, to count what the drawn area culls more
    Sample counting = Sample::None;           // what the models being counted were culled with
    uint64_t models[2] = {};                  // drawn in the sampled frames: whole, narrow
    uint32_t frames[2] = {}, narrowed = 0;
    bool noCount = false;                     // head_skip's hook is not in
} cullSampling;
// One frame in this many. Odd, so by turns the samples take both eyes; the frame two later, of the same eye, is counted
// to compare.
constexpr uint32_t CullSampleEvery = 31;

// The first kick of a frame: what the last sampled one drew is taken, and whether this one is counted chosen.
void CullSample() {
    CullSampling& s = cullSampling;
    const uint32_t at = s.frame++ % CullSampleEvery;
    const Sample next = at == 0 ? Sample::Whole : at == 2 ? Sample::Narrow : Sample::None;
    s.whole = next == Sample::Whole;
    if (s.counting == Sample::None && next == Sample::None) return;
    const int models = headskip::CountModels(next != Sample::None);
    if (s.counting != Sample::None) {
        s.noCount = models < 0;
        if (models >= 0) { const int k = s.counting == Sample::Whole ? 0 : 1; s.models[k] += uint32_t(models); ++s.frames[k]; }
    }
    s.counting = next;
}
void CullSampleStop() {
    if (cullSampling.counting != Sample::None) headskip::CountModels(false);
    cullSampling.counting = Sample::None;
    cullSampling.whole = false;
}

// The camera of an eye with this view (half of it, as tangents), and no other.
bool ViewIs(const float own[16], float across, float high, double half[2]) {
    return cullvolume::HalfView(own, half) && std::fabs(half[0] - across) <= 0.01 * half[0] && std::fabs(half[1] - high) <= 0.01 * half[1];
}

// An eye's matrix (this pass's, or the other eye's) narrowed to its drawn area; false when it stays whole.
bool NarrowToArea(const float own[16], bool lookAt, bool other, float out[16]) {
    framevr::foveation::EdgeCullArea area;
    if (!lookAt || cullSampling.whole || !framevr::foveation::EdgeCullAreaNow(area, other)) return false;
    // Another camera than the eye's is left alone.
    double half[2];
    if (!ViewIs(own, area.across, area.high, half)) return false;
    const auto step = [](int at) { return 2.0 * at / framevr::AreaSteps - 1.0; };
    const double lo[2] = {std::fmax(-1.0, step(area.view.left) - CullMargin / half[0]), std::fmax(-1.0, -step(area.view.bottom) - CullMargin / half[1])},
                 hi[2] = {std::fmin(1.0, step(area.view.right) + CullMargin / half[0]), std::fmin(1.0, -step(area.view.top) + CullMargin / half[1])};
    return cullvolume::Crop(own, lo, hi, out);
}

// A job copies its camera matrix verbatim. Only that job's call into the box
// test may use these planes. Never narrow a shared stereo volume or a shadow.
using BoxFn = unsigned char (*)(const float*,const float*,const float*);
BoxFn originalBox = nullptr;
uintptr_t boxCaller = 0;
std::atomic<bool> lensBoxes{false};
std::atomic<bool> lensCounts{false};
std::atomic<bool> quickChecks{false};   // [render] culling_checks
struct LensPass {
    float matrix[16]{};
    cullvolume::PlainLensPlanes plain;
    cullvolume::LensPlanes planes;   // the same, for quickChecks
    cullvolume::SmallBoxes tiny;
    bool active=false,corners=false,smalls=false;   // active: either
} lensPass;
SRWLOCK lensLock=SRWLOCK_INIT;
std::atomic<uint64_t> lensGeneration{0};
std::atomic<uint32_t> cornerDrops{0},smallDrops{0},smallPasses{0};
std::atomic<float> smallShare{0};   // [render] small_objects: cullvolume::SmallShare, 0 off
// corners: the matrix is narrowed to the eye's drawn area. tiny: over 0, the boxes smaller than that go too.
void PublishLens(const float* matrix,bool corners=false,float tiny=0) {
    if(!originalBox)return;
    framevr::foveation::EdgeCullArea area;
    LensPass next;
    if(matrix && corners && lensBoxes.load() && framevr::foveation::EdgeCullAreaNow(area,false) && area.view.corner>0) {
        next.plain.Set(matrix,area.view.Corner());
        next.planes.Set(next.plain);
        next.corners=true;
    }
    next.smalls=matrix && tiny>0 && next.tiny.Set(matrix,tiny);
    next.active=next.corners || next.smalls;
    if(next.active)std::memcpy(next.matrix,matrix,sizeof next.matrix);
    if(next.smalls)smallPasses.fetch_add(1,std::memory_order_relaxed);
    AcquireSRWLockExclusive(&lensLock);
    lensPass=next;
    lensGeneration.fetch_add(1,std::memory_order_release);
    ReleaseSRWLockExclusive(&lensLock);
}
// A box is kept when the game's test and ours both keep it, so either can be asked first. quickChecks: ours first, the
// cheaper; what lies behind the eye or past a corner is dropped without the game's eight corners. Off: the game's first.
unsigned char LensBoxHook(const float* matrix,const float* lo,const float* hi) {
    const auto test=Original(originalBox);
    if(reinterpret_cast<uintptr_t>(_ReturnAddress())!=boxCaller)return test(matrix,lo,hi);
    const bool quick=quickChecks.load(std::memory_order_relaxed);
    const unsigned char kept=quick?1:test(matrix,lo,hi);
    if(!kept)return kept;
    static thread_local struct {uint64_t seen=0;LensPass pass;} local;
    if(local.seen!=lensGeneration.load(std::memory_order_acquire)) {
        AcquireSRWLockShared(&lensLock);
        local.pass=lensPass;
        local.seen=lensGeneration.load(std::memory_order_relaxed);
        ReleaseSRWLockShared(&lensLock);
    }
    const LensPass& pass=local.pass;
    const bool mine=pass.active && !std::memcmp(matrix,pass.matrix,sizeof pass.matrix);
    const bool corner=mine && pass.corners && (quick?pass.planes.Outside(lo,hi):pass.plain.Outside(lo,hi));
    if(!corner && !(mine && pass.smalls && pass.tiny.Drops(lo,hi)))return quick?test(matrix,lo,hi):kept;
    // The counts are of the boxes the game alone would have kept.
    if(lensCounts.load(std::memory_order_relaxed) && (!quick || test(matrix,lo,hi)))(corner?cornerDrops:smallDrops).fetch_add(1,std::memory_order_relaxed);
    return 0;
}

uintptr_t CullKickHook(uintptr_t registry, uintptr_t list, uintptr_t matrix, uintptr_t d) {
    const Fn4 call = Original(originalCullKick);
    const auto pass = gamepatch::Pass(passNow.load(std::memory_order_relaxed));
    shadowViewPass = {};
    if (matrix && pass == gamepatch::Pass::Alone && shadowViewOn.load(std::memory_order_relaxed)) {
        std::memcpy(shadowViewPass.eye, reinterpret_cast<const void*>(matrix), sizeof shadowViewPass.eye);
        shadowViewPass.seen = true;
    }
    const bool sharing = cullOn.load(std::memory_order_relaxed) && pass != gamepatch::Pass::Alone, edgeCulling = framevr::foveation::EdgeCulling();
    if (pass != gamepatch::Pass::Second) {
        if (edgeCulling && (framevr::profile::Active() || lensCounts.load())) CullSample();
        else if (cullSampling.counting != Sample::None) CullSampleStop();
    }
    // Only for a matrix of an eye's own, never for the volume two eyes share.
    const float tiny = pass == gamepatch::Pass::Alone ? smallShare.load(std::memory_order_relaxed) : 0.f;
    if (!matrix || (!sharing && !edgeCulling && !(tiny > 0))) { PublishLens(nullptr); cullPair = {}; return call(registry, list, matrix, d); }
    // own: the camera's matrix as it is; mine: narrowed to this eye's drawn area.
    float own[16], point[3];
    alignas(16) float mine[16];
    std::memcpy(own, reinterpret_cast<const void*>(matrix), sizeof own);
    // Without a look-at point the game's shadow fit goes by the visible set's bounds, which a pass that does
    // not cull does not have: such a camera is culled per eye, as the game does.
    const bool lookAt = d2rcam::LookAtNow(point);
    const bool narrow = NarrowToArea(own, lookAt, false, mine);
    // Narrow the receivers, never test a caster against the lens itself.
    if(narrow && shadowViewPass.seen) {
        std::memcpy(shadowViewPass.eye,mine,sizeof mine);
        if(sunHistory.watching.load(std::memory_order_acquire)) {   // the other eye's drawn area, or all of it
            if(!NarrowToArea(own,lookAt,true,shadowViewPass.next))std::memcpy(shadowViewPass.next,own,sizeof own);
            shadowViewPass.two=true;
        }
    }
    if (narrow) ++cullSampling.narrowed; else std::memcpy(mine, own, sizeof mine);
    const uintptr_t used = narrow ? reinterpret_cast<uintptr_t>(mine) : matrix;   // the kick copies it into its jobs
    float across = 0, high = 0;
    double half[2];
    const bool eyes = tiny > 0 && lookAt && framevr::foveation::EyeViewNow(across, high) && ViewIs(own, across, high, half);
    PublishLens(!sharing ? mine : nullptr, narrow, eyes ? tiny : 0.f);
    if (!sharing) { cullPair = {}; return call(registry, list, used, d); }
    if (pass == gamepatch::Pass::First) {
        cullPair = {};
        cullPair.first = true;
        std::memcpy(cullPair.left, own, sizeof own);
        if (lookAt && cullRelationOk) {
            float other[16];
            alignas(16) float both[16];
            cullvolume::Apply(own, cullRelation, other);
            NarrowToArea(other, lookAt, true, other);
            const cullvolume::Pyramid eye = cullvolume::Decompose(mine);
            if (cullvolume::Combine(eye, cullvolume::Decompose(other), CullMargin, both) && cullvolume::Contains(both, eye)) {
                std::memcpy(cullPair.volume, both, sizeof both);
                cullPair.combined = true;
                return call(registry, list, reinterpret_cast<uintptr_t>(both), d);   // the kick copies it into its jobs
            }
        }
        return call(registry, list, used, d);
    }
    // Second: left out only when this eye's own pyramid is inside the volume the first pass culled with.
    const CullPair pair = cullPair;
    cullPair = {};
    cullRelationOk = pair.first && cullvolume::Relation(pair.left, own, cullRelation);
    if (pair.combined && lookAt && cullvolume::Contains(pair.volume, cullvolume::Decompose(mine))) {
        cullSkipped.fetch_add(1, std::memory_order_relaxed);   // the list stays empty: the game's own test leaves the wait out
        return 0;
    }
    (pair.combined ? cullOutside : cullNoVolume).fetch_add(1, std::memory_order_relaxed);
    return call(registry, list, used, d);
}

void ApplyCull() {
    if (!cullHookIn) {
        uint8_t live[128];
        uint64_t differs = 0;
        static_assert(sizeof CullJobSig / 2 <= sizeof live && sizeof CullKickCallSig / 2 <= sizeof live);
        if (!Holds(CullKickRva, CullKickSig, live, differs) || !Holds(CullKickCallRva, CullKickCallSig, live, differs) ||
            !Holds(CullWaitRva, CullWaitSig, live, differs) || !Holds(CullJobRva, CullJobSig, live, differs) ||
            !Holds(CullJobCopyRva, CullJobCopySig, live, differs) || !Holds(CullFrustumCopyRva, CullFrustumCopySig, live, differs) ||
            !Holds(CullJobTestRva, CullJobTestSig, live, differs) || !Holds(CullBoxRva, CullBoxSig, live, differs) ||
            !Holds(CullBoxFrontRva, CullBoxFrontSig, live, differs) || !Holds(CullBoxEndRva, CullBoxEndSig, live, differs) ||
            !Holds(ShadowFitCentreRva, ShadowFitCentreSig, live, differs) || !Holds(ShadowFitExtentRva, ShadowFitExtentSig, live, differs))
            return NotYet(cullOnce, differs);
        if (!HookIn(CullKickRva, CullKickSig, CullKickHookBytes, &CullKickHook, &originalCullKick))
            return Refuse(cullOnce, "the hook at RVA " + Hex(CullKickRva) + " was refused");
        cullHookIn = true;
    }
    cullPair = {};
    cullRelationOk = false;
    cullOn.store(cullOnce.wanted.load());
    cullOnce.state = State::Applied;
    if (!cullOn.load()) return Say("Edge culling: camera hook ready, eyes culled separately");
    Say("cull_once applied: the first eye pass of a pair culls with one volume that holds both eyes' views, and the second, when its own view is "
        "inside that volume, does not cull again (hook at RVA " + Hex(CullKickRva) + "; 12 stretches of the game's code proven first). The first pair "
        "after this line, every other draw, and a second eye outside the volume are culled as the game does");
}

void RemoveCull() {
    cullOn.store(false);
    cullOnce.state = State::Off;
    Say("Camera culling hook idle");
}

// --- shadow_view, in and out: it is part of the two patches' hooks above -----------------------------------------
void ApplyShadowView() {
    if (!shadowHooksIn || !cullHookIn) {
        if (shadows.state == State::Waiting || cullOnce.state == State::Waiting) return;   // still looked for: again later
        return Refuse(shadowView, "it needs the hooks of shadows_once and cull_once");
    }
    shadowViewPass = {};
    shadowViewOn.store(true);
    shadowView.state = State::Applied;
    Say("shadow_view applied: an eye drawn on its own leaves out the shadow casters whose shadow cannot fall in its picture; the shadow map, its fit and a pair's casters stay the game's");
}

void RemoveShadowView() {
    shadowViewOn.store(false);
    shadowView.state = State::Off;
    Say("shadow_view off: every caster round the hero is drawn into the shadow map again");
}

// --- present_once ----------------------------------------------------------------------------------------------
// Nothing of the game's code is changed but one hook's jump. The swap chain below ReShade (the one ReShade
// itself calls: reshade::api::swapchain::get_native) gets a copy of its function table with Present replaced;
// ReShade's own Present, its effects and every add-on event (the eye's copy to the headset among them) run for
// both passes as they do, and only the call below them is answered S_OK for a pair's first pass.
Patch presentOnce{"present_once"};
std::atomic<bool> presentOn{false};           // applied and wanted
std::atomic<DWORD> presentThread{0};          // the draw thread, from EyePass
gamepatch::PresentPair presentPair;           // draw thread only
Fn4 originalPresentTarget = nullptr;
bool presentTargetHookIn = false;
using PresentFn = HRESULT (STDMETHODCALLTYPE*)(void*, UINT, UINT);
constexpr size_t PresentTableMost = 128;      // entries copied when they can be read; never fewer than the interface has
uintptr_t presentTable[gamepatch::TableBefore + PresentTableMost] = {};   // the copy the swap chain points at while it is in
std::atomic<PresentFn> presentOriginal{nullptr};
std::atomic<uintptr_t> presentChain{0};       // the swap chain whose table is the copy
uintptr_t presentChainTable = 0;              // its own table, to put back
std::atomic<uint32_t> presentsHeld{0}, presentsMade{0}, presentWaitsOut{0}, presentWaitsNone{0};

HRESULT STDMETHODCALLTYPE PresentShim(void* chain, UINT interval, UINT flags) {
    const PresentFn call = presentOriginal.load(std::memory_order_relaxed);
    // DXGI_PRESENT_TEST (1) presents nothing and ReShade does nothing for it: never the pass's present.
    if (presentOn.load(std::memory_order_relaxed) && reinterpret_cast<uintptr_t>(chain) == presentChain.load(std::memory_order_relaxed) &&
        !(flags & 1u) && GetCurrentThreadId() == presentThread.load(std::memory_order_relaxed) &&
        gamepatch::PresentCalled(presentPair) == gamepatch::Present::Hold) {
        presentsHeld.fetch_add(1, std::memory_order_relaxed);
        return S_OK;
    }
    presentsMade.fetch_add(1, std::memory_order_relaxed);
    return call(chain, interval, flags);
}

// The game's present target of a pass (device, out*, chain). After a held present the game's wait on the swap
// chain's frame latency handle is left out: the function reads the handle as none and goes on as it does.
uintptr_t PresentTargetHook(uintptr_t device, uintptr_t out, uintptr_t chain, uintptr_t d) {
    const Fn4 call = Original(originalPresentTarget);
    if (!chain || GetCurrentThreadId() != presentThread.load(std::memory_order_relaxed) || gamepatch::PresentWaits(presentPair))
        return call(device, out, chain, d);
    auto* const handle = reinterpret_cast<uintptr_t*>(chain + PresentChainLatencyHandle);   // the game reads it next, on this thread
    const uintptr_t was = *handle;
    if (!was) { presentWaitsNone.fetch_add(1, std::memory_order_relaxed); return call(device, out, chain, d); }   // the game does not wait at all
    *handle = 0;
    const uintptr_t result = call(device, out, chain, d);
    *handle = was;
    presentWaitsOut.fetch_add(1, std::memory_order_relaxed);
    return result;
}

// The swap chain's own table back, when the chain is still there and still points at the copy.
void PresentRelease() {
    const uintptr_t chain = presentChain.exchange(0);
    uintptr_t now = 0;
    if (chain && framevr::ReadMemory(&now, reinterpret_cast<const void*>(chain), sizeof now) &&
        now == reinterpret_cast<uintptr_t>(presentTable + gamepatch::TableBefore))
        framevr::WriteMemory(reinterpret_cast<void*>(chain), &presentChainTable, sizeof presentChainTable);
}

bool Runnable(uintptr_t at) {
    MEMORY_BASIC_INFORMATION mbi{};
    return at && VirtualQuery(reinterpret_cast<const void*>(at), &mbi, sizeof mbi) && mbi.State == MEM_COMMIT &&
           (mbi.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) != 0;
}

// The copy goes on `chain`. False with `why` set when it cannot.
bool PresentTake(uintptr_t chain, std::string& why) {
    uintptr_t table = 0;
    if (!framevr::ReadMemory(&table, reinterpret_cast<const void*>(chain), sizeof table) || table < 0x10000) { why = "the swap chain's function table could not be read"; return false; }
    if (table == reinterpret_cast<uintptr_t>(presentTable + gamepatch::TableBefore)) {   // still on it (its own could not be put back): as it is
        if (!presentOriginal.load()) { why = "the swap chain has this mod's table and no Present behind it"; return false; }
        presentChain.store(chain);
        return true;
    }
    uintptr_t copied[gamepatch::TableBefore + PresentTableMost] = {};
    size_t slots = 0;
    for (const size_t tried : {PresentTableMost, size_t(64), gamepatch::SwapChainSlots})   // what follows the table in memory is copied too, and never called
        if (framevr::ReadMemory(copied, reinterpret_cast<const void*>(table - gamepatch::TableBefore * sizeof(uintptr_t)),
                                (gamepatch::TableBefore + tried) * sizeof(uintptr_t))) { slots = tried; break; }
    if (!slots) { why = "the swap chain's function table could not be copied"; return false; }
    for (size_t i = 0; i < gamepatch::SwapChain3Slots; ++i)   // what ReShade and the game call: all must be code
        if (!Runnable(copied[gamepatch::TableBefore + i])) { why = "entry " + std::to_string(i) + " of the swap chain's function table is not code"; return false; }
    uintptr_t original = 0;
    if (!gamepatch::ShimTable(copied, gamepatch::TableBefore, slots, gamepatch::PresentSlot, reinterpret_cast<uintptr_t>(&PresentShim), presentTable, original)) {
        why = "the swap chain's Present entry is not usable"; return false;
    }
    presentOriginal.store(reinterpret_cast<PresentFn>(original));
    const uintptr_t ours = reinterpret_cast<uintptr_t>(presentTable + gamepatch::TableBefore);
    uintptr_t back = 0;
    if (!framevr::WriteMemory(reinterpret_cast<void*>(chain), &ours, sizeof ours) ||
        !framevr::ReadMemory(&back, reinterpret_cast<const void*>(chain), sizeof back) || back != ours) { why = "the swap chain's table pointer could not be written"; return false; }
    presentChainTable = table;
    presentChain.store(chain);
    return true;
}

void ApplyPresent() {
    uint8_t live[160];
    uint64_t differs = 0;
    static_assert(sizeof PresentTargetSig / 2 <= sizeof live && sizeof PresentSig / 2 <= sizeof live);
    if (!presentTargetHookIn &&
        (!Holds(PresentRva, PresentSig, live, differs) || !Holds(PresentQueueRva, PresentQueueSig, live, differs) ||
         !Holds(PresentCallRva, PresentCallSig, live, differs) || !Holds(PresentTargetRva, PresentTargetSig, live, differs)))
        return NotYet(presentOnce, differs);
    // The window's swap chain as ReShade calls it; none until the headset's session has started (looked for again).
    const uintptr_t chain = reinterpret_cast<uintptr_t>(framevr::GameSwapchainNative());
    if (!chain) return;
    if (!presentTargetHookIn) {
        if (!HookIn(PresentTargetRva, PresentTargetSig, PresentTargetHookBytes, &PresentTargetHook, &originalPresentTarget))
            return Refuse(presentOnce, "the hook at RVA " + Hex(PresentTargetRva) + " was refused");
        presentTargetHookIn = true;
    }
    std::string why;
    presentPair.hold = false;   // what a held present left owed stays owed
    if (!PresentTake(chain, why)) return Refuse(presentOnce, why);
    presentOn.store(true);
    presentOnce.state = State::Applied;
    Say("present_once applied: the first eye pass of a pair no longer presents to the desktop window - ReShade and the eye's copy to the headset run "
        "as they do, the swap chain's Present below them answers without presenting, and the second pass draws into the same back buffer and presents it "
        "(the swap chain's function table copied with Present replaced; hook at RVA " + Hex(PresentTargetRva) + " leaves out the game's one wait for the "
        "swap chain that went with that present; 4 stretches of the game's code proven first). Every other draw presents as the game does");
}

void RemovePresent() {
    presentOn.store(false);
    presentPair.hold = false;
    PresentRelease();
    presentOnce.state = State::Off;
    Say("present_once off: every pass presents again; the swap chain has its own function table back, the hook stays in the game's code and passes every call through");
}

// The window's swap chain is another one (the window was made anew): the copy moves to it. Draw thread, between frames.
void PresentWatch() {
    const uintptr_t chain = reinterpret_cast<uintptr_t>(framevr::GameSwapchainNative());
    if (!chain || chain == presentChain.load(std::memory_order_relaxed)) return;
    presentPair.hold = false;
    PresentRelease();
    std::string why;
    if (PresentTake(chain, why)) { Say("present_once: the window has a new swap chain; its Present is held for a pair's first pass as before"); return; }
    presentOn.store(false);
    Refuse(presentOnce, why);
}

// --- effect_listener_guard -------------------------------------------------------------------------------------
// The game's effect-ended listener (game_patch_signatures.h) is not called for a handle that holds no effect:
// its own first instructions would take a lock at address 0x20 (two crash reports, 2026-11-08 and 11-11). Every
// other call goes on to the game's function as it was. What is left undone for a skipped call: the handle's
// entry stays on the ending effect's list (the game's tell has already marked it told, so it is not called
// again in that round) and nothing is let go - the handle holds nothing to let go. The hook runs on whichever
// thread ends an effect (the draw thread on both reports); it reads two pointers and counts.
// The function's page may still be encrypted until an effect has ended once, so it is looked for longer.
Patch ended{"effect_listener_guard", 2000};
std::atomic<bool> endedOn{false};             // applied and wanted
bool endedHookIn = false;                     // draw thread only
using EndedFn = void (*)(uintptr_t handle, uintptr_t endingAt);
EndedFn originalEnded = nullptr;
std::atomic<uint32_t> endedSkipped{0}, endedOther{0};
std::atomic<uint64_t> endedSkippedAll{0};
std::atomic<uintptr_t> endedLastHandle{0}, endedLastEffect{0};

void EndedHook(uintptr_t handle, uintptr_t endingAt) {
    const EndedFn call = Original(originalEnded);
    if (!endedOn.load(std::memory_order_relaxed)) return call(handle, endingAt);
    uintptr_t held = 0, ending = 0;
    const bool read = handle && framevr::ReadMemory(&held, reinterpret_cast<const void*>(handle + EndedEffectAt), sizeof held);
    if (endingAt) framevr::ReadMemory(&ending, reinterpret_cast<const void*>(endingAt), sizeof ending);
    if (gamepatch::EndedCall(read, held) == gamepatch::Ended::Skip) {
        endedSkipped.fetch_add(1, std::memory_order_relaxed);
        endedSkippedAll.fetch_add(1, std::memory_order_relaxed);
        endedLastHandle.store(handle, std::memory_order_relaxed);
        endedLastEffect.store(ending, std::memory_order_relaxed);
        return;
    }
    if (gamepatch::EndedOther(held, ending)) endedOther.fetch_add(1, std::memory_order_relaxed);
    call(handle, endingAt);
}

void ApplyEnded() {
    if (!endedHookIn) {
        uint8_t live[64];
        uint64_t differs = 0;
        static_assert(sizeof EndedSig / 2 <= sizeof live && sizeof EndedCallerSig / 2 <= sizeof live);
        if (!Holds(EndedRva, EndedSig, live, differs) || !Holds(EndedSiblingRva, EndedSiblingSig, live, differs) ||
            !Holds(EndedTellRva, EndedTellSig, live, differs) || !Holds(EndedCallerRva, EndedCallerSig, live, differs))
            return NotYet(ended, differs);
        // Nothing in the function may jump into the bytes the hook's jump replaces.
        const uintptr_t function = d2rsig::Addr(EndedRva);
        std::vector<uint8_t> body(size_t(EndedEnd - EndedRva));
        if (!function || !framevr::ReadMemory(body.data(), reinterpret_cast<const void*>(function), body.size())) return NotYet(ended, EndedRva);
        if (gamepatch::BranchesInto(body.data(), body.size(), function, function + 1, function + EndedHookBytes - 1))
            return Refuse(ended, "a jump in the game's function at RVA " + Hex(EndedRva) + " may land inside its first " +
                                     std::to_string(EndedHookBytes) + " bytes");
        if (!HookIn(EndedRva, EndedSig, EndedHookBytes, &EndedHook, &originalEnded))
            return Refuse(ended, "the hook at RVA " + Hex(EndedRva) + " was refused");
        endedHookIn = true;
    }
    endedOn.store(true);
    ended.state = State::Applied;
    Say("effect_listener_guard applied: the game's effect-ended listener is not called for an effect handle that holds no effect - where the "
        "game's own code would write to address 0x20 (hook at RVA " + Hex(EndedRva) + "; 4 stretches of the game's code proven first). Every "
        "other call is the game's own; a skipped one is counted here every 10 s");
}

void RemoveEnded() {
    endedOn.store(false);
    ended.state = State::Off;
    Say("effect_listener_guard off: its hook stays in the game's code and passes every call through");
}

// What the once-per-pair ones did, and what the effect guard skipped, every ten seconds while any is on (draw thread, between frames).
void Tally() {
    static ULONGLONG last = 0;
    const ULONGLONG now = GetTickCount64();
    if (!last) { last = now; return; }
    if (now - last < 10000) return;
    last = now;
    if (shadowsOn.load(std::memory_order_relaxed)) {
        const auto compared=sunHistory.compared.exchange(0),reused=sunHistory.reused.exchange(0);
        if(compared)Say("Adaptive shadow updates 10 s: reused "+std::to_string(reused)+" of "+std::to_string(compared)+" eligible sun draws");
        const uint32_t kept = shadowsKeptPasses.exchange(0), own = shadowsOwnPasses.exchange(0), kicks = shadowKicksOut.exchange(0),
                       collects = shadowCollectsOut.exchange(0), draws = shadowDrawsOut.exchange(0);
        char text[320];
        snprintf(text, sizeof text, "shadows_once 10 s: %u second passes kept the first's shadows (left out: %u caster culls, %u collects, %u shadow draws), "
                 "%u fitted and drew their own (no first pass of the pair seen, or a camera without a look-at point)", kept, kicks, collects, draws, own);
        Say(text);
    }
    const bool geometry = cullHookIn && framevr::foveation::EdgeCulling();
    const bool tiny = smallShare.load(std::memory_order_relaxed) > 0;
    if (cullOn.load(std::memory_order_relaxed) || geometry || tiny) {
        const uint32_t skipped = cullSkipped.exchange(0), outside = cullOutside.exchange(0), none = cullNoVolume.exchange(0);
        char text[320];
        snprintf(text, sizeof text, "cull_once 10 s: %u second passes not culled (inside the first's volume), %u culled their own "
                 "(%u outside the volume, %u with no volume from the first pass)", skipped, outside + none, outside, none);
        std::string all = text;
        CullSampling& s = cullSampling;
        if (geometry) {
            const double whole = s.frames[0] ? double(s.models[0]) / s.frames[0] : 0, narrow = s.frames[1] ? double(s.models[1]) / s.frames[1] : 0;
            if (s.frames[0] && s.frames[1])
                snprintf(text, sizeof text, "; lens_culling: %u passes culled to the drawn area, models drawn a frame %.0f, by the whole "
                         "projection %.0f: %.0f culled (%u and %u frames counted)", s.narrowed, narrow, whole, whole - narrow, s.frames[1], s.frames[0]);
            else
                snprintf(text, sizeof text, "; lens_culling: %u passes culled to the drawn area, models not counted%s", s.narrowed,
                         s.noCount ? " (the hook that counts them, [arms] head_skip_draws, is not in)" : "");
            all += text;
            if(originalBox && lensCounts.load())
                all += "; corner boxes dropped " + std::to_string(cornerDrops.exchange(0));
        }
        const uint32_t passes = smallPasses.exchange(0), dropped = smallDrops.exchange(0);
        if (tiny && originalBox) {
            snprintf(text, sizeof text, lensCounts.load() ? "; small_objects: %u passes, %.1f objects dropped a pass" : "; small_objects: %u passes",
                     passes, passes ? double(dropped) / passes : 0.0);
            all += text;
        }
        for (int k = 0; k < 2; ++k) { s.models[k] = 0; s.frames[k] = 0; }
        s.narrowed = 0;
        Say(all);
    }
    if (presentOn.load(std::memory_order_relaxed)) {
        const uint32_t held = presentsHeld.exchange(0), made = presentsMade.exchange(0), out = presentWaitsOut.exchange(0), none = presentWaitsNone.exchange(0);
        char text[320];
        snprintf(text, sizeof text, "present_once 10 s: %u presents held back (a pair's first pass), %u made; %u of the game's waits for the swap chain "
                 "left out with them%s", held, made, out, none ? " (the game has no frame latency handle to wait on)" : "");
        Say(text);
    }
    if (endedOn.load(std::memory_order_relaxed)) {   // a line only when something was seen: most sessions never have one
        const uint32_t skipped = endedSkipped.exchange(0), other = endedOther.exchange(0);
        if (skipped || other) {
            char text[400];
            snprintf(text, sizeof text, "effect_listener_guard 10 s: %u effect-ended calls skipped for a handle that holds no effect (each one the "
                     "game's crash writing address 0x20; %llu this session, the last handle %p, its ending effect %p); %u calls for a handle that "
                     "holds another effect than the ending one (called as the game does)", skipped,
                     static_cast<unsigned long long>(endedSkippedAll.load()), reinterpret_cast<void*>(endedLastHandle.load()),
                     reinterpret_cast<void*>(endedLastEffect.load()), other);
            Say(text);
        }
    }
}

// --- upload_pool_keep ------------------------------------------------------------------------------------------
// A hook on the upload pools' frame advance (game_patch_signatures.h). While the pools' frames lately needed more
// pages than they keep spare, the advance runs with a cap of two such frames and a quarter more (PoolKeepFor), so
// the pages wait for the next frames instead of being destroyed and made again; the game's own cap is back as soon
// as the advance returns. A busy pool also makes those pages ahead, one an advance (upload_pool_ahead). When the
// frames need fewer again (a fight over), the number kept comes down a few pages an advance and the game frees the
// rest itself: nothing is held beyond what the frames of the last seconds asked for.
Patch poolKeep{"upload_pool_keep"};
using Fn1 = uintptr_t (*)(uintptr_t);
std::atomic<bool> poolKeepOn{false};
Fn1 originalPoolAdvance = nullptr;
bool poolHookIn = false;
constexpr uint64_t PoolHoldMs = 4000;         // a frame's pages are kept in mind this long
// upload_pool_ahead: a pool that drew busy frames in the last 30 s makes one page an advance, onto its spare list,
// while it owns fewer than it keeps (the game's own page call with the spare list set aside, so it makes one).
std::atomic<bool> poolAheadOn{true};
Fn1 poolGetPage = nullptr;                    // 0xf15590 once its bytes are proven; null: nothing made ahead
constexpr uint64_t PoolBusyMs = 30000;
constexpr uint32_t PoolReleaseStep = 4;       // spares given back at most an advance
constexpr uint32_t PoolListLimit = 4096;      // a list longer than this is not walked further
struct PoolSeen {                             // draw thread only (the renderer's frame start)
    uintptr_t pool = 0, allocator = 0;
    uint32_t native = 0, kept = 0, page = 0, frameMost = 0, keptMost = 0, inFlightMost = 0;
    gamepatch::PoolPeak peak;
    // The pool's pages (in flight and spare) after its last advance; what the frames since made, and what an advance let go.
    uint32_t totalAfter = 0, made = 0, madeMost = 0, letGo = 0;
    bool counted = false;
    uint64_t busyAt = 0;                       // when one of its frames last drew busy (gamepatch::PoolBusy)
    uint32_t ahead = 0;                        // pages made ahead in these 10 s
};

// One new page onto the pool's spare list, made by the game's own page call (game_patch_signatures.h): the spare list
// is set aside empty for the call, so the call makes a page instead of taking one, and is put back as it was; the
// new node, linked to itself, goes to the list's end as the advance links a retired page. The draw thread, in the
// frame advance, when nothing takes pages from the pool (the game's advance changes the same list there). 0: none.
uintptr_t PoolMakeSpare(uintptr_t pool) {
    auto* head = reinterpret_cast<uintptr_t*>(pool + PoolSpares);   // [0] the first node, [1] the last
    auto* count = reinterpret_cast<uint32_t*>(pool + PoolSpareCount);
    const uintptr_t sentinel = pool + PoolSpares, first = head[0], last = head[1];
    const uint32_t had = *count;
    // Do not detach a list that is being rebuilt or whose tail no longer
    // belongs to this pool. Only the native allocator may repair its links.
    if (!first || !last || (first == sentinel) != (had == 0) || (last == sentinel) != (had == 0) ||
        (had && (reinterpret_cast<const uintptr_t*>(first)[1] != sentinel ||
                 reinterpret_cast<const uintptr_t*>(last)[0] != sentinel))) return 0;
    head[0] = head[1] = sentinel;
    *count = 0;
    const uintptr_t page = poolGetPage(pool);
    head[0] = first;                                                  // the spares' own links were never changed
    head[1] = last;
    *count = had;
    if (!page) return 0;
    auto* node = reinterpret_cast<uintptr_t*>(page);
    node[0] = sentinel;
    node[1] = last;
    reinterpret_cast<uintptr_t*>(last)[0] = page;                     // the sentinel itself when the list was empty
    head[1] = page;
    ++*count;
    return page;
}
PoolSeen poolsSeen[8];
// Each native advance recycles exactly one of three lists (PoolAdvanceSig).
// Keep tracking even if spare-page retention is toggled off mid-pair.
struct PalettePool {
    uintptr_t owner=0;
    uint64_t advance=0;
    uint32_t slot=0;
};
PalettePool palettePools[8];
std::atomic<uint32_t> borrowedSlots{0};
void AdvancePalettePool(uintptr_t pool) {
    for(auto& p:palettePools) {
        if(p.owner && p.owner!=pool)continue;
        const auto current=*reinterpret_cast<const uint32_t*>(pool+0x58);
        if(current>=3)return;
        p.owner=pool;
        p.slot=(current+1)%3;
        ++p.advance;
        framevr::RetirePaletteSlot(unsigned(&p-palettePools)*3+p.slot);
        return;
    }
}
uint64_t poolSaidAt = 0;
// VR Settings > Diagnostics: the last 10 s in one line (SayPools, the draw thread; UploadPoolsLine, the menu's).
SRWLOCK poolLineLock = SRWLOCK_INIT;
std::string poolLine;

uint32_t PoolListLength(uintptr_t head) noexcept {
    uint32_t n = 0;
    for (uintptr_t node = *reinterpret_cast<const uintptr_t*>(head); node && node != head && n < PoolListLimit; ++n)
        node = *reinterpret_cast<const uintptr_t*>(node);
    return n;
}

void SayPools(uint64_t now) {
    if (now - poolSaidAt < 10000) return;
    poolSaidAt = now;
    {
        uint32_t pools = 0, above = 0, keptMost = 0, native = 0, made = 0, ahead = 0;
        for (const PoolSeen& s : poolsSeen) {
            if (!s.pool) continue;
            ++pools;
            if (s.keptMost > s.native) ++above;
            if (s.keptMost > keptMost) { keptMost = s.keptMost; native = s.native; }
            made += s.made;
            ahead += s.ahead;
        }
        char summary[200];
        if (above) snprintf(summary, sizeof summary, "Upload pools, last 10 s: %u, %u above the game's size; most spare %u (game %u); made %u, ahead %u",
                            pools, above, keptMost, native, made, ahead);
        else snprintf(summary, sizeof summary, "Upload pools, last 10 s: %u, all at the game's own size; %u pages made", pools, made);
        AcquireSRWLockExclusive(&poolLineLock);
        poolLine = summary;
        ReleaseSRWLockExclusive(&poolLineLock);
    }
    std::string line;
    for (PoolSeen& s : poolsSeen) {
        if (!s.pool || (s.keptMost <= s.native && !s.made && !s.ahead)) {
            s.frameMost = s.keptMost = s.inFlightMost = s.made = s.madeMost = s.letGo = s.ahead = 0;
            continue;
        }
        char part[340];
        snprintf(part, sizeof part, "%s%.1f MiB pages: a frame used up to %u, up to %u kept spare (the game keeps %u), %u in flight at most, "
                 "%u made by frames (at most %u in one frame), %u made ahead, %u let go", line.empty() ? "" : "; ", s.page / 1048576.0,
                 s.frameMost, s.keptMost, s.native, s.inFlightMost, s.made, s.madeMost, s.ahead, s.letGo);
        line += part;
        s.frameMost = s.keptMost = s.inFlightMost = s.made = s.madeMost = s.letGo = s.ahead = 0;
    }
    if (!line.empty()) Say("upload_pool_keep 10 s: " + line);
}

uintptr_t PoolAdvanceHook(uintptr_t pool) {
    const Fn1 call = Original(originalPoolAdvance);
    if (pool < 0x10000) return call(pool);
    AdvancePalettePool(pool);
    if (!poolKeepOn.load(std::memory_order_relaxed)) return call(pool);
    auto* cap = reinterpret_cast<uint32_t*>(pool + PoolSpareCap);
    PoolSeen* seen = nullptr;
    for (PoolSeen& s : poolsSeen)
        if (!s.pool || s.pool == pool) { seen = &s; break; }
    // A renderer rebuild may reuse a pool address. Never overwrite the
    // replacement pool's cap with the previous allocator's saved value.
    const auto allocator = *reinterpret_cast<const uintptr_t*>(pool + 8);
    const auto pageSize = *reinterpret_cast<const uint32_t*>(pool + PoolPageSize);
    if (!allocator || !pageSize) return call(pool);
    if (seen && (!seen->pool || seen->allocator != allocator || seen->native != *cap || seen->page != pageSize)) {
        *seen = {};
        seen->pool = pool;
        seen->allocator = allocator;
        seen->native = seen->kept = *cap;
        seen->page = pageSize;
    }
    // More pools than slots, or a number that is no cap: the game's own advance, untouched.
    if (!seen || seen->native == 0 || seen->native > 1024) return call(pool);
    // The pages each of the three frames in flight used (the game changes these lists only in this advance and
    // in its allocations, which do not run while the renderer starts a frame).
    uint32_t frame = 0, inFlight = 0;
    for (uint32_t i = 0; i < 3; ++i) {
        const uint32_t n = PoolListLength(pool + PoolInFlight + 16 * i);
        frame = std::max(frame, n);
        inFlight += n;
    }
    const auto* spares = reinterpret_cast<const uint32_t*>(pool + PoolSpareCount);
    const uint32_t before = inFlight + *spares;   // more than after the last advance: the frames since made pages
    if (seen->counted && before > seen->totalAfter) {
        seen->made += before - seen->totalAfter;
        seen->madeMost = std::max(seen->madeMost, before - seen->totalAfter);
    }
    const uint64_t now = GetTickCount64();
    uint32_t peak = gamepatch::PoolPeakNow(seen->peak, frame, now, PoolHoldMs);
    // The pools of one page size keep spares for the busiest of them: which pool a render thread's draws use changes
    // from frame to frame, and a pool that was idle for the hold would otherwise meet the busy one's load with no
    // spares and make them all in one pass (60-100 ms left-eye hitches in the December 3 fights).
    for (const PoolSeen& s : poolsSeen)
        if (s.pool && s.page == seen->page && now - s.peak.at <= PoolHoldMs) peak = std::max(peak, s.peak.pages);
    seen->kept = gamepatch::PoolKeptNext(seen->kept, gamepatch::PoolKeepFor(seen->native, peak), PoolReleaseStep);
    seen->frameMost = std::max(seen->frameMost, frame);
    seen->keptMost = std::max(seen->keptMost, seen->kept);
    seen->inFlightMost = std::max(seen->inFlightMost, inFlight);
    *cap = seen->kept;
    const uintptr_t result = call(pool);
    *cap = seen->native;
    uint32_t after = *spares;
    for (uint32_t i = 0; i < 3; ++i) after += PoolListLength(pool + PoolInFlight + 16 * i);
    if (before > after) seen->letGo += before - after;
    // A pool that draws busy frames makes the pages it keeps before a frame needs them: one an advance, so a fight
    // that grows does not make dozens in one pass.
    if (gamepatch::PoolBusy(frame, peak)) seen->busyAt = now;
    if (poolGetPage && poolAheadOn.load(std::memory_order_relaxed) && seen->busyAt && now - seen->busyAt <= PoolBusyMs &&
        after < seen->kept && PoolMakeSpare(pool)) {
        ++after;
        ++seen->ahead;
    }
    seen->totalAfter = after;
    seen->counted = true;
    SayPools(now);
    return result;
}

bool EnsurePoolAdvance(Patch& patch) {
    if(poolHookIn)return true;
    uint8_t live[sizeof PoolAdvanceSig / 2];
    uint64_t differs=0;
    if(!Holds(PoolAdvanceRva,PoolAdvanceSig,live,differs)){
        NotYet(patch,differs);return false;
    }
    if(!originalPoolAdvance&&!HookIn(PoolAdvanceRva,PoolAdvanceSig,PoolAdvanceHookBytes,&PoolAdvanceHook,&originalPoolAdvance)){
        Refuse(patch,"the hook at RVA "+Hex(PoolAdvanceRva)+" was refused");return false;
    }
    poolHookIn=true;
    return true;
}
void ApplyPoolKeep() {
    if(!EnsurePoolAdvance(poolKeep))return;
    if(!poolGetPage){
        // The page call, for making pages ahead: only once its three stretches are what this mod knows.
        uint8_t get[sizeof PoolGetPageSig / 2], make[sizeof PoolMakeSig / 2], end[sizeof PoolPageEndSig / 2];
        uint64_t pageDiffers = 0;
        if (Holds(PoolGetPageRva, PoolGetPageSig, get, pageDiffers) && Holds(PoolMakeRva, PoolMakeSig, make, pageDiffers) &&
            Holds(PoolPageEndRva, PoolPageEndSig, end, pageDiffers))
            poolGetPage = reinterpret_cast<Fn1>(d2rsig::Addr(PoolGetPageRva));
        else
            Say("upload_pool_ahead off: the bytes of the pool's page call differ at RVA " + Hex(pageDiffers) + "; pages are made as the frames ask");
    }
    poolKeepOn.store(true);
    poolKeep.state = State::Applied;
    Say("upload_pool_keep applied: the renderer's upload pools keep the spare pages their frames used in the last seconds instead of destroying "
        "and re-creating them each frame (a hook at RVA " + Hex(PoolAdvanceRva) + ", " + std::to_string(sizeof PoolAdvanceSig / 2) +
        " bytes of the game's code proven first); a pool whose frames need no more than it keeps runs as the game has it" +
        std::string(poolGetPage ? "; a pool that draws busy frames makes the pages it keeps ahead, one an advance (upload_pool_ahead; "
                                  "the game's page call at RVA " + Hex(PoolGetPageRva) + " proven first)"
                                : ""));
}

void RemovePoolKeep() {
    poolKeepOn.store(false);
    poolKeep.state = State::Off;
    Say("upload_pool_keep off: its hook stays in the game's code and passes every call through; the pools keep what the game keeps");
}

// --- palette_once ----------------------------------------------------------------------------------------------
// The second eye pass of a pair draws the same game frame as the first, so a skinned draw's 24 KiB bone block for an
// object and bone set the first pass already filled is taken from the first pass (game_patch_signatures.h): the
// allocation's call returns the first pass's block, and its fill is not made again (the GPU may still read the block
// for the first eye; the bytes would be the same).
// A second pass can outlive the native retirement point for the first pass.
// Track borrowed slots through the last consumer even with deferred GPU waits.
Patch paletteOnce{"palette_once"};
using PaletteAllocFn = uintptr_t (*)(uintptr_t, uintptr_t, uint32_t, uint32_t, uint32_t);
using PaletteFillFn = void (*)(uintptr_t, uint32_t, uintptr_t, uintptr_t, uint32_t);
std::atomic<bool> paletteOn{false};
PaletteAllocFn paletteAllocate = nullptr;
PaletteFillFn paletteFill = nullptr;
uint8_t* paletteCave = nullptr;
uint8_t paletteAllocWas[gamepatch::CallBytes] = {}, paletteAllocNow[gamepatch::CallBytes] = {};
uint8_t paletteFillWas[gamepatch::CallBytes] = {}, paletteFillNow[gamepatch::CallBytes] = {};
// Workers publish only after the native fill returns. Pool advances and pass
// boundaries are draw-thread operations outside the worker batch.
constexpr size_t PaletteSlots = size_t(1) << 14, PaletteProbe = 32, PaletteDesc = 24;
struct PaletteBlock {
    uint64_t key=0, advance=0;
    PalettePool* pool=nullptr;
    uint32_t extra=0, slot=0;
    uint8_t desc[PaletteDesc]={};
};
struct alignas(64) PaletteEntry {
    PaletteBlock block;
    std::atomic<uint32_t> state{0};
};
PaletteEntry paletteTable[PaletteSlots];
std::atomic<uint32_t> palettePair{0};
struct PendingPalette {
    PaletteBlock block;
    uintptr_t address=0;
    uint32_t pair=0;
    bool reused=false;
};
thread_local PendingPalette pendingPalette;
// Counts: each thread adds to its own and hands them on 64 at a time, not one shared counter per block.
enum PaletteCount { PaletteReused, PaletteOwn, PaletteKept, PaletteFull, PaletteCounts };
std::atomic<uint32_t> paletteCounts[PaletteCounts] = {};
thread_local uint32_t paletteLocal[PaletteCounts] = {};
void PaletteAdd(PaletteCount which) noexcept {
    if (++paletteLocal[which] < 64) return;
    paletteCounts[which].fetch_add(paletteLocal[which], std::memory_order_relaxed);
    paletteLocal[which] = 0;
}
uint64_t paletteSaidAt = 0;

size_t PaletteHash(uintptr_t object, uint32_t index) noexcept {
    uint64_t h = (uint64_t(object) >> 4) * 0x9E3779B97F4A7C15ull ^ (uint64_t(index) + 1) * 0xC2B2AE3D27D4EB4Full;
    return size_t(h ^ (h >> 29)) & (PaletteSlots - 1);
}

uintptr_t PaletteAllocHook(uintptr_t pool, uintptr_t out, uintptr_t object, uintptr_t bones, uint32_t extra) {
    const uint32_t index = uint32_t(bones);
    pendingPalette.address=0;
    const auto pass=gamepatch::Pass(passNow.load(std::memory_order_acquire));
    const auto allocate=[&]{return paletteAllocate(pool,out,PaletteBytes,PaletteAlign,extra);};
    const uint64_t key=gamepatch::PaletteKey(object,index);
    if(!paletteOn.load(std::memory_order_relaxed)||pass==gamepatch::Pass::Alone||!key||!pool||!out)return allocate();
    const uint32_t pair=palettePair.load(std::memory_order_relaxed)&~gamepatch::PaletteBusy;
    if(!pair)return allocate();
    const size_t home=PaletteHash(object,index);
    if(pass==gamepatch::Pass::Second){
        for(size_t i=0;i<PaletteProbe;++i){
            const auto& e=paletteTable[(home+i)&(PaletteSlots-1)];
            if(e.state.load(std::memory_order_acquire)!=pair)break;
            const auto& b=e.block;
            if(b.key!=key||b.extra!=extra||b.pool->owner!=pool||b.pool->advance-b.advance>1)continue;
            std::memcpy(reinterpret_cast<void*>(out),b.desc,PaletteDesc);
            pendingPalette.block.key=key;
            std::memcpy(&pendingPalette.address,b.desc+8,sizeof(uintptr_t));
            pendingPalette.reused=true;
            const uint32_t bit=1u<<(unsigned(b.pool-palettePools)*3+b.slot);
            if(!(borrowedSlots.load(std::memory_order_relaxed)&bit))borrowedSlots.fetch_or(bit);
            PaletteAdd(PaletteReused);
            return out;
        }
        PaletteAdd(PaletteOwn);
        return allocate();
    }
    PalettePool* owner=nullptr;
    for(auto& p:palettePools)if(p.owner==pool){owner=&p;break;}
    if(!owner)return allocate();
    __builtin_prefetch(&paletteTable[home],1,3);
    const auto made=allocate();
    if(!made)return made;
    auto& b=pendingPalette.block;
    std::memcpy(b.desc,reinterpret_cast<const void*>(made),PaletteDesc);
    uint32_t size=0;
    std::memcpy(&size,b.desc+20,4);
    if(size!=PaletteBytes)return made;
    b.key=key;b.pool=owner;b.advance=owner->advance;b.slot=owner->slot;b.extra=extra;
    pendingPalette.pair=pair;pendingPalette.reused=false;
    std::memcpy(&pendingPalette.address,b.desc+8,sizeof(uintptr_t));
    return made;
}

void PaletteFillHook(uintptr_t object,uint32_t index,uintptr_t block,uintptr_t previous,uint32_t most) {
    const auto pending=pendingPalette;
    pendingPalette.address=0;
    const auto& b=pending.block;
    const bool match=block&&block==pending.address&&b.key==gamepatch::PaletteKey(object,index);
    if(match&&pending.reused)return;
    paletteFill(object,index,block,previous,most);
    if(!match||pending.reused||previous!=block+PaletteBytes/2||most!=256||
       passNow.load(std::memory_order_acquire)!=uint8_t(gamepatch::Pass::First)||
       pending.pair!=(palettePair.load()&~gamepatch::PaletteBusy)||b.pool->advance!=b.advance)return;
    const auto home=PaletteHash(object,index);
    for(size_t i=0;i<PaletteProbe;++i){
        auto& e=paletteTable[(home+i)&(PaletteSlots-1)];
        uint32_t was=e.state.load(std::memory_order_relaxed);
        if((was&gamepatch::PaletteBusy)||!gamepatch::PaletteClaimable(was,pending.pair)||
           !e.state.compare_exchange_strong(was,pending.pair|gamepatch::PaletteBusy))continue;
        e.block=b;
        e.state.store(pending.pair,std::memory_order_release);
        PaletteAdd(PaletteKept);
        return;
    }
    PaletteAdd(PaletteFull);
}

void SayPalettes(uint64_t now) {
    if (now - paletteSaidAt < 10000) return;
    paletteSaidAt = now;
    const uint32_t reused = paletteCounts[PaletteReused].exchange(0), own = paletteCounts[PaletteOwn].exchange(0),
                   kept = paletteCounts[PaletteKept].exchange(0), full = paletteCounts[PaletteFull].exchange(0);
    if (!reused && !own && !full) return;
    char text[300];
    snprintf(text, sizeof text, "palette_once 10 s: %u bone blocks the second eye took from the first (%.0f MiB of upload not taken again), %u made "
             "anew (no first-eye block for that object), %u kept by first passes, %u not kept (table full)", reused,
             reused * double(PaletteBytes) / 1048576.0, own, kept, full);
    Say(text);
}

void ApplyPaletteOnce() {
    if(!EnsurePoolAdvance(paletteOnce))return;
    uint8_t live[sizeof PaletteStretchSig / 2];
    uint64_t differs = 0;
    if (!Holds(PaletteStretchRva, PaletteStretchSig, live, differs)) return NotYet(paletteOnce, differs);
    const uintptr_t function = d2rsig::Addr(PaletteFunctionRva), allocSite = d2rsig::Addr(PaletteStretchRva + PaletteAllocAt),
                    fillSite = d2rsig::Addr(PaletteStretchRva + PaletteFillAt);
    std::vector<uint8_t> body(size_t(PaletteFunctionEnd - PaletteFunctionRva));
    if (!function || !allocSite || !fillSite || !framevr::ReadMemory(body.data(), reinterpret_cast<const void*>(function), body.size()))
        return NotYet(paletteOnce, PaletteFunctionRva);
    const size_t allocOwn = size_t(PaletteStretchRva + PaletteAllocAt - PaletteFunctionRva), fillOwn = size_t(PaletteStretchRva + PaletteFillAt - PaletteFunctionRva);
    if (gamepatch::BranchesIntoInstruction(body.data(), body.size(), function, allocOwn, gamepatch::CallBytes) ||
        gamepatch::BranchesIntoInstruction(body.data(), body.size(), function, fillOwn, gamepatch::CallBytes))
        return Refuse(paletteOnce, "a jump in the game's function at RVA " + Hex(PaletteFunctionRva) + " may land inside one of the two calls");
    if (!paletteCave) {
        paletteAllocate = reinterpret_cast<PaletteAllocFn>(d2rsig::Addr(PaletteAllocRva));
        paletteFill = reinterpret_cast<PaletteFillFn>(d2rsig::Addr(PaletteFillRva));
        if (!paletteAllocate || !paletteFill) return NotYet(paletteOnce, PaletteAllocRva);
        auto* page = static_cast<uint8_t*>(PageNear(allocSite));
        if (!page) return Refuse(paletteOnce, "no free memory within a relative jump of the game's code for the few bytes of new code");
        const gamepatch::PalettePlan plan = gamepatch::PlanPalette(allocSite, fillSite, reinterpret_cast<uintptr_t>(page),
                                                                   reinterpret_cast<uintptr_t>(&PaletteAllocHook), reinterpret_cast<uintptr_t>(&PaletteFillHook));
        DWORD old = 0;
        if (!plan.ok) { VirtualFree(page, 0, MEM_RELEASE); return Refuse(paletteOnce, "the new code would be out of a relative jump's reach"); }
        std::memset(page, 0xCC, 0x1000);
        std::memcpy(page, plan.cave, sizeof plan.cave);
        if (!VirtualProtect(page, 0x1000, PAGE_EXECUTE_READ, &old)) { VirtualFree(page, 0, MEM_RELEASE); return Refuse(paletteOnce, "the new code's page could not be made runnable"); }
        FlushInstructionCache(GetCurrentProcess(), page, 0x1000);
        std::memcpy(paletteAllocWas, live + PaletteAllocAt, gamepatch::CallBytes);
        std::memcpy(paletteFillWas, live + PaletteFillAt, gamepatch::CallBytes);
        std::memcpy(paletteAllocNow, plan.allocCall, gamepatch::CallBytes);
        std::memcpy(paletteFillNow, plan.fillCall, gamepatch::CallBytes);
        paletteCave = page;
    }
    // The fill first: alone it passes every call through. Then the allocation.
    if (!d2rsig::Patch(PaletteStretchRva + PaletteFillAt, paletteFillWas, gamepatch::CallBytes, paletteFillNow, gamepatch::CallBytes))
        return Refuse(paletteOnce, "the loader refused the write at RVA " + Hex(PaletteStretchRva + PaletteFillAt));
    if (!d2rsig::Patch(PaletteStretchRva + PaletteAllocAt, paletteAllocWas, gamepatch::CallBytes, paletteAllocNow, gamepatch::CallBytes)) {
        d2rsig::Patch(PaletteStretchRva + PaletteFillAt, paletteFillNow, gamepatch::CallBytes, paletteFillWas, gamepatch::CallBytes);
        return Refuse(paletteOnce, "the loader refused the write at RVA " + Hex(PaletteStretchRva + PaletteAllocAt));
    }
    paletteOn.store(true);
    paletteOnce.state = State::Applied;
    Say("palette_once applied: the second eye pass of a pair takes the first's 24 KiB bone block for an object it drew already, instead of a new "
        "block filled again (the calls at RVA " + Hex(PaletteStretchRva + PaletteAllocAt) + " and " + Hex(PaletteStretchRva + PaletteFillAt) +
        " go through new code; " + std::to_string(sizeof live) + " bytes of the game's code proven first)");
}

void RemovePaletteOnce() {
    paletteOn.store(false);
    const bool alloc = d2rsig::Patch(PaletteStretchRva + PaletteAllocAt, paletteAllocNow, gamepatch::CallBytes, paletteAllocWas, gamepatch::CallBytes);
    const bool fill = alloc && d2rsig::Patch(PaletteStretchRva + PaletteFillAt, paletteFillNow, gamepatch::CallBytes, paletteFillWas, gamepatch::CallBytes);
    paletteOnce.state = fill ? State::Off : State::Refused;
    Say(fill ? "palette_once taken out: the game's own calls are back"
             : "palette_once could NOT be taken out fully: the loader refused a write; its new code passes every call through until the game is closed");
}

// --- particle_mesh_guard -----------------------------------------------------------------------------------------
// The particle system's mesh draw loops over a draw's instances, and reads each one's model entry from a list that
// can be shorter than the instance count (game_patch_signatures.h). Where the game's bounds check fails, it asserts
// and reads past the list's end (two crashes in busy fights, December 3). With the guard, that branch jumps to a
// few bytes of new code. They count the cut and leave the loop the way it ends anyway. The instances drawn
// before are kept; this view leaves out the rest of that one draw for one frame. The count is said every 10 s.
Patch meshGuard{"particle_mesh_guard"};
std::atomic<bool> meshGuardOn{false};
std::atomic<uint32_t> meshCut{0};             // the cave adds to it (lock inc), on whichever thread builds the draw
uint64_t meshCutAll = 0;                       // draw thread only
uint8_t* meshCave = nullptr;
uint8_t meshWas[gamepatch::CallBytes] = {}, meshNow[gamepatch::CallBytes] = {};
static_assert(sizeof(std::atomic<uint32_t>) == 4 && std::atomic<uint32_t>::is_always_lock_free);

void ApplyMeshGuard() {
    uint8_t head[sizeof MeshLoopSig / 2], latch[sizeof MeshLatchSig / 2];
    uint64_t differs = 0;
    if (!Holds(MeshLoopRva, MeshLoopSig, head, differs) || !Holds(MeshLatchRva, MeshLatchSig, latch, differs)) return NotYet(meshGuard, differs);
    const uintptr_t function = d2rsig::Addr(PaletteFunctionRva), site = d2rsig::Addr(MeshLoopRva + MeshGuardFailAt),
                    exit = d2rsig::Addr(MeshLatchRva + MeshExitAt);
    std::vector<uint8_t> body(size_t(PaletteFunctionEnd - PaletteFunctionRva));
    if (!function || !site || !exit || !framevr::ReadMemory(body.data(), reinterpret_cast<const void*>(function), body.size()))
        return NotYet(meshGuard, PaletteFunctionRva);
    if (gamepatch::BranchesIntoInstruction(body.data(), body.size(), function, site - function, MeshGuardFailBytes))
        return Refuse(meshGuard, "a jump in the game's function at RVA " + Hex(PaletteFunctionRva) + " may land inside the instruction at RVA " +
                                     Hex(MeshLoopRva + MeshGuardFailAt));
    if (!meshCave) {
        auto* page = static_cast<uint8_t*>(PageNear(site));
        if (!page) return Refuse(meshGuard, "no free memory within a relative jump of the game's code for the few bytes of new code");
        const gamepatch::MeshGuardPlan plan = gamepatch::PlanMeshGuard(site, exit, reinterpret_cast<uintptr_t>(page), reinterpret_cast<uintptr_t>(&meshCut));
        DWORD old = 0;
        if (!plan.ok) { VirtualFree(page, 0, MEM_RELEASE); return Refuse(meshGuard, "the new code would be out of a relative jump's reach"); }
        std::memset(page, 0xCC, 0x1000);
        std::memcpy(page, plan.cave, sizeof plan.cave);
        if (!VirtualProtect(page, 0x1000, PAGE_EXECUTE_READ, &old)) { VirtualFree(page, 0, MEM_RELEASE); return Refuse(meshGuard, "the new code's page could not be made runnable"); }
        FlushInstructionCache(GetCurrentProcess(), page, 0x1000);
        std::memcpy(meshWas, head + MeshGuardFailAt, sizeof meshWas);
        std::memcpy(meshNow, plan.site, sizeof meshNow);
        meshCave = page;
    }
    if (!d2rsig::Patch(MeshLoopRva + MeshGuardFailAt, meshWas, sizeof meshWas, meshNow, sizeof meshNow))
        return Refuse(meshGuard, "the loader refused the write at RVA " + Hex(MeshLoopRva + MeshGuardFailAt));
    meshGuardOn.store(true);
    meshGuard.state = State::Applied;
    Say("particle_mesh_guard applied: where the particle system's mesh draw would read an instance's model entry past the end of its list "
        "(the game's bounds check fails and only asserts), the draw's loop ends there instead (a jump at RVA " + Hex(MeshLoopRva + MeshGuardFailAt) +
        " to a few bytes of new code; " + std::to_string(sizeof head + sizeof latch) + " bytes of the game's code proven first). Each cut is counted here every 10 s");
}

void RemoveMeshGuard() {
    meshGuardOn.store(false);
    if (d2rsig::Patch(MeshLoopRva + MeshGuardFailAt, meshNow, sizeof meshNow, meshWas, sizeof meshWas)) {
        meshGuard.state = State::Off;
        Say("particle_mesh_guard taken out: the game's own bytes are back at RVA " + Hex(MeshLoopRva + MeshGuardFailAt));
    } else {
        meshGuard.state = State::Refused;
        Say("particle_mesh_guard could NOT be taken out: the loader refused the write at RVA " + Hex(MeshLoopRva + MeshGuardFailAt) + "; it stays in until the game is closed");
    }
}

void SayMeshGuard(uint64_t now) {
    static uint64_t saidAt = 0;
    if (now - saidAt < 10000) return;
    saidAt = now;
    const uint32_t cut = meshCut.exchange(0);
    if (!cut) return;   // most sessions never have one
    meshCutAll += cut;
    char text[300];
    snprintf(text, sizeof text, "particle_mesh_guard 10 s: %u particle mesh draws ended at the end of their instance list instead of reading past it "
             "(each one a read the game would make out of bounds - a crash when that memory holds no model entry; %llu this session)", cut,
             static_cast<unsigned long long>(meshCutAll));
    Say(text);
}

// --- popcorn_sim_once / popcorn_update_once -----------------------------------------------------------------------
// The particle system's simulation and its update from the game's entities (game_patch_signatures.h) run once a
// pair: in the second pass they return at once. The first pass of the pair simulated the same game frame; the second
// would advance the particles 0.01 ms (the held frame time) and sync the same entities again. The draw thread, in
// the system update (0xe39390), before the pass's render tasks start. A pass that stands alone runs both as the game
// does. Each is its own key, so one can be taken out by hand to tell which a fault is.
Patch popcornSim{"popcorn_sim_once"}, popcornUpdate{"popcorn_update_once"};
using PopcornSimFn = void (*)(uintptr_t, float, uint32_t);
using PopcornUpdateFn = void (*)(uintptr_t, uintptr_t, uintptr_t, float, float);
std::atomic<bool> popcornSimOn{false}, popcornUpdateOn{false};
PopcornSimFn originalPopcornSim = nullptr;
PopcornUpdateFn originalPopcornUpdate = nullptr;
std::atomic<uint32_t> popcornSimSkipped{0}, popcornUpdateSkipped{0};

// Pass::Second alone does not establish that the matching system ran.
// Only consume a completed first-eye call once, on its own thread and frame.
std::atomic<uint64_t> particlePair{0};
struct ParticleWork {
    uint64_t pair = 0;
    uintptr_t owner = 0, renderer = 0, registry = 0;
    bool matches(const ParticleWork& other) const {
        return owner && pair == other.pair && owner == other.owner &&
               renderer == other.renderer && registry == other.registry;
    }
};
thread_local ParticleWork simWork, updateWork;

void PopcornSimHook(uintptr_t popcorn, float step, uint32_t inPlace) {
    const PopcornSimFn call = Original(originalPopcornSim);
    const auto pass = gamepatch::Pass(passNow.load(std::memory_order_acquire));
    const ParticleWork work{particlePair.load(), popcorn, uintptr_t(uint8_t(inPlace))};
    const bool reuse = pass == gamepatch::Pass::Second && simWork.matches(work);
    simWork = {};
    if (reuse && popcornSimOn.load(std::memory_order_relaxed)) {
        popcornSimSkipped.fetch_add(1, std::memory_order_relaxed);
        return;
    }
    call(popcorn, step, inPlace);
    if (pass == gamepatch::Pass::First) simWork = work;
}

void PopcornUpdateHook(uintptr_t popcorn, uintptr_t renderer, uintptr_t registry, float rawFrameTime, float frameTime) {
    const PopcornUpdateFn call = Original(originalPopcornUpdate);
    const auto pass = gamepatch::Pass(passNow.load(std::memory_order_acquire));
    const ParticleWork work{particlePair.load(), popcorn, renderer, registry};
    const bool reuse = pass == gamepatch::Pass::Second && updateWork.matches(work);
    updateWork = {};
    if (reuse && popcornUpdateOn.load(std::memory_order_relaxed)) {
        popcornUpdateSkipped.fetch_add(1, std::memory_order_relaxed);
        return;
    }
    call(popcorn, renderer, registry, rawFrameTime, frameTime);
    if (pass == gamepatch::Pass::First) updateWork = work;
}

// One of the two: its function and its one call proven, then a hook over the function's first instructions.
template <size_t N, size_t C, class Fn>
void ApplyPopcorn(Patch& patch, std::atomic<bool>& on, uint64_t rva, const uint16_t (&sig)[N], uint32_t hookBytes, uint64_t callRva,
                  const uint16_t (&callSig)[C], Fn detour, Fn* original, const char* what) {
    if (!*original) {
        uint8_t live[N > C ? N : C];
        uint64_t differs = 0;
        if (!Holds(rva, sig, live, differs) || !Holds(callRva, callSig, live, differs)) return NotYet(patch, differs);
        if (!HookIn(rva, sig, hookBytes, detour, original)) return Refuse(patch, "the hook at RVA " + Hex(rva) + " was refused");
    }
    on.store(true);
    patch.state = State::Applied;
    Say(std::string(patch.key) + " applied: " + what + " runs in the first eye pass of a pair only - the second draws what it left (a hook at RVA " +
        Hex(rva) + "; " + std::to_string(sizeof sig / 2 + sizeof callSig / 2) + " bytes of the game's code proven first)");
}
void ApplyPopcornSim() {
    ApplyPopcorn(popcornSim, popcornSimOn, PopcornSimRva, PopcornSimSig, PopcornSimHookBytes, PopcornSimCallRva, PopcornSimCallSig,
                 &PopcornSimHook, &originalPopcornSim, "the particle simulation");
}
void ApplyPopcornUpdate() {
    ApplyPopcorn(popcornUpdate, popcornUpdateOn, PopcornUpdateRva, PopcornUpdateSig, PopcornUpdateHookBytes, PopcornUpdateCallRva,
                 PopcornUpdateCallSig, &PopcornUpdateHook, &originalPopcornUpdate, "the particle system's update from the game's entities");
}
void RemovePopcornSim() {
    popcornSimOn.store(false);
    popcornSim.state = State::Off;
    Say("popcorn_sim_once off: its hook stays in the game's code and passes every call through");
}
void RemovePopcornUpdate() {
    popcornUpdateOn.store(false);
    popcornUpdate.state = State::Off;
    Say("popcorn_update_once off: its hook stays in the game's code and passes every call through");
}
void SayPopcorn(uint64_t now) {
    static uint64_t saidAt = 0;
    if (now - saidAt < 10000) return;
    saidAt = now;
    const uint32_t sim = popcornSimSkipped.exchange(0), update = popcornUpdateSkipped.exchange(0);
    if (!sim && !update) return;
    char text[200];
    snprintf(text, sizeof text, "popcorn_once 10 s: %u second passes left the particle simulation out, %u its update from the game's entities",
             sim, update);
    Say(text);
}

// --- all of them ----------------------------------------------------------------------------------------------
struct Entry { Patch* patch; void (*apply)(); void (*remove)(); };
const Entry entries[] = {
    {&filter, &ApplyFilter, &RemoveFilter},
    {&account, &ApplyAccount, &RemoveAccount},
    {&names, &ApplyNames, &RemoveNames},
    {&selection, &ApplySelection, &RemoveSelection},
    {&shadows, &ApplyShadows, &RemoveShadows},
    {&cullOnce, &ApplyCull, &RemoveCull},
    {&shadowView, &ApplyShadowView, &RemoveShadowView},   // after the two whose hooks it is in
    {&presentOnce, &ApplyPresent, &RemovePresent},
    {&ended, &ApplyEnded, &RemoveEnded},
    {&poolKeep, &ApplyPoolKeep, &RemovePoolKeep},
    {&paletteOnce, &ApplyPaletteOnce, &RemovePaletteOnce},
    {&meshGuard, &ApplyMeshGuard, &RemoveMeshGuard},
    {&popcornSim, &ApplyPopcornSim, &RemovePopcornSim},
    {&popcornUpdate, &ApplyPopcornUpdate, &RemovePopcornUpdate},
};

std::atomic<bool> dirty{false};       // the settings changed, or something still waits for the game's code
std::atomic<bool> configured{false};
bool firstFrame = true;
uint32_t frames = 0;

std::string Summary() {
    std::string all;
    for (const Entry& e : entries) {
        if (!all.empty()) all += ", ";
        all += std::string(e.patch->key) + " " + Name(e.patch->state);
    }
    return all;
}
}  // namespace

void Configure(const Wanted& wanted) {
    if(lensBoxes.exchange(wanted.lensBoxes)!=wanted.lensBoxes)dirty.store(true);
    lensCounts.store(wanted.lensCounts);
    quickChecks.store(wanted.cullingChecks);
    if(smallShare.exchange(wanted.smallShare)!=wanted.smallShare)dirty.store(true);
    const bool want[] = {wanted.transparentFilter, wanted.profilerAccounting, wanted.drawDebugNames,
                         wanted.selectionWalk, wanted.shadowsOnce, wanted.cullOnce, wanted.shadowView, wanted.presentOnce, wanted.effectListenerGuard,
                         wanted.uploadPoolKeep, wanted.paletteOnce, wanted.particleMeshGuard, wanted.popcornSimOnce,
                         wanted.popcornUpdateOnce};
    static_assert(std::size(want) == std::size(entries), "one wish per patch, in the entries' order");
    if (poolAheadOn.exchange(wanted.uploadPoolAhead) != wanted.uploadPoolAhead || !configured.load())
        Say(std::string("[game_patches] upload_pool_ahead=") + (wanted.uploadPoolAhead ? "1: busy upload pools make the pages they keep ahead"
                                                                                       : "0: upload pools make pages only as the frames ask"));
    bool changed = false;
    for (size_t i = 0; i < std::size(entries); ++i)
        if (entries[i].patch->wanted.exchange(want[i]) != want[i]) changed = true;
    if (!configured.exchange(true)) {
        std::string all;
        for (size_t i = 0; i < std::size(entries); ++i) all += std::string(i ? ", " : "") + entries[i].patch->key + "=" + (want[i] ? "1" : "0");
        Say("[game_patches] " + all + " - what is 1 goes in between frames, from the first frame drawn in the world; each says so here");
        changed = true;
    }
    if (changed) dirty.store(true);
}

void QuietShadowTurn(uint64_t session) {
    if(!session||!shadowsOn.load()||!shadowHooksIn)return;
    std::lock_guard lock(sunHistory.lock);
    sunHistory.current={};
    sunHistory.current.serial=sunHistory.serial.load();
    sunHistory.current.session=session;
    sunHistory.kicked=false;
    sunHistory.frame=0;
    sunHistory.watching.store(true,std::memory_order_release);
}

void EyePass(Pass pass, bool betweenEyes) {
    sunHistory.watching.store(false,std::memory_order_release);
    ++sunHistory.serial;
    // The idle boundary after the left eye is not another game frame.
    // A real standalone draw still invalidates both caches.
    if (pass != Pass::Second && !betweenEyes) {
        particlePair.fetch_add(1, std::memory_order_relaxed);
        palettePair.fetch_add(1, std::memory_order_relaxed);
    }
    const auto prior=passNow.exchange(uint8_t(pass),std::memory_order_acq_rel);
    if(prior==uint8_t(Pass::Second)){
        if(const auto slots=borrowedSlots.exchange(0))framevr::SealPaletteReads(slots);
    }
    shadowsKept.store(false, std::memory_order_release);   // each pass decides anew, in its shadow update
    // What a first pass left is for the second of the same pair only. A draw that stands alone in between (it
    // runs the game's own update and cull) clears it in the hooks themselves.
    if (pass == Pass::First) {
        shadowPair = {};
        cullPair = {};
        shadowViewPass = {};
        if (paletteOn.load(std::memory_order_relaxed)) SayPalettes(GetTickCount64());
    }
    presentThread.store(GetCurrentThreadId(), std::memory_order_relaxed);
    gamepatch::PresentPass(presentOn.load(std::memory_order_relaxed), gamepatch::Pass(pass), presentPair);
}

void KeepPresent() { presentPair.hold = false; }

void BetweenFrames() {
    // The camera hook has two independent users. Only cull_once may skip the second pass.
    static bool lastEdges = false;
    const bool edges = framevr::foveation::EdgeCulling();
    if (lastEdges != edges) { lastEdges = edges; dirty.store(true); }
    const bool tiny = smallShare.load(std::memory_order_relaxed) > 0;
    if (presentOn.load(std::memory_order_relaxed)) PresentWatch();
    if (edges || tiny || shadowsOn.load(std::memory_order_relaxed) || cullOn.load(std::memory_order_relaxed) || presentOn.load(std::memory_order_relaxed) ||
        endedOn.load(std::memory_order_relaxed)) Tally();
    if (meshGuardOn.load(std::memory_order_relaxed)) SayMeshGuard(GetTickCount64());
    if (popcornSimOn.load(std::memory_order_relaxed) || popcornUpdateOn.load(std::memory_order_relaxed)) SayPopcorn(GetTickCount64());
    if (!dirty.load(std::memory_order_relaxed)) return;
    if (!configured.load()) return;
    const bool look = firstFrame || frames++ % LookEvery == 0;   // what waits for the game's code: not every frame
    bool waiting = false;
    dirty.store(false);   // before the settings are read: a change after this point is seen on the next frame
    for (const Entry& e : entries) {
        Patch& p = *e.patch;
        const bool requested = p.wanted.load();
        const bool want = requested || (&p == &cullOnce && (edges || tiny));
        if (&p == &cullOnce && p.state == State::Applied && cullOn.exchange(requested) != requested) {
            cullPair = {};
            cullRelationOk = false;
            Say(requested ? "Camera culling: share between eyes" : "Camera culling: separate eyes");
        }
        if (want && p.state == State::Off) { p.looks = 0; p.state = State::Waiting; }
        if (want && p.state == State::Waiting && look) e.apply();
        else if (!want && p.state == State::Applied) e.remove();
        else if (!want && p.state == State::Waiting) p.state = State::Off;
        if (firstFrame && !want) Say(std::string(p.key) + " off ([game_patches] " + p.key + "=0)");
        if (p.state == State::Waiting) waiting = true;
    }
    // Apply can enable this long after the camera hook was installed. Install
    // once at the same safe boundary. PublishLens gates subsequent eye passes.
    static bool boxAttempted=false;
    if(cullHookIn && ((edges && lensBoxes.load()) || tiny) && !boxAttempted){
        boxAttempted=true;
        boxCaller=d2rsig::Addr(CullJobTestRva)+std::size(CullJobTestSig);
        // First four complete instructions (3+7+3+4). Refusal keeps the rectangle.
        Say(HookIn(CullBoxRva,CullBoxSig,17,&LensBoxHook,&originalBox)
            ?"Edge culling: corner box test installed":"Edge culling: box hook refused, using rectangle");
    }
    if (firstFrame) {
        firstFrame = false;
        Say("first frame: " + Summary());
    }
    if (waiting) dirty.store(true);
}

std::string UploadPoolsLine() {
    AcquireSRWLockShared(&poolLineLock);
    std::string line = poolLine;
    ReleaseSRWLockShared(&poolLineLock);
    return line.empty() ? std::string("Upload pools: no 10 s report yet (upload_pool_keep is off, or not in this game build)") : line;
}

}  // namespace gamepatches
