// skeletons.cpp - SkeletonInstance::ComputeSelfWorldPose, hooked.
//
// Found 2026-10-02 in the D2RLoader-layout snapshot (docs/arms_recon.md):
//   ComputeSelfWorldPose(SkeletonInstance* this, float, float, bool) @ RVA 0xF78740
//   this+0x08  granny_model_instance*   -> +0x08 granny_skeleton* (GrannyGetSourceSkeleton)
//   this+0x18  granny_local_pose*
//   this+0x20  granny_world_pose*        (m_grannyWorldPose, built with Offset = NULL:
//   this+0x28  granny_world_pose*         model space, not world)  (previous frame)
//   granny_world_pose: +0 int32 BoneCount, +4 float (*)[16] matrices (Granny packs to 4)
//   granny_skeleton:   +0 char* Name, +8 int32 BoneCount, +0xC granny_bone* Bones
//   granny_bone:       +0 char* Name, +8 int32 ParentIndex, stride 0xA4
//
// After the game poses the hero, this turns the body to where the camera looks,
// drives the arms (and the hands' turn) from the controllers and hides the head.
// On F10 (Dump) every distinct skeleton updated in the next second goes to
// d2r_vr_skeletons.txt with its bones, parents and model-space translations.

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <share.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "skeletons.h"
#include "../steamvr/weapon_surface.h"
#include <filesystem>
#include <fstream>
#include "upper_body_skin.h"
#include "upper_body_render.h"
#include "offline_difficulty.h"
#include "../steamvr/body_tracking.h"
#include "../steamvr/dual_wield.h"
#include "../steamvr/crossbow_pose.h"
#include "../steamvr/profile.h"
#include "../steamvr/guarded_text.h"
#include "../steamvr/shapeshift_form.h"
#include "../steamvr/head_shadow.h"
#include "../steamvr/aged_cache.h"
#include "../steamvr/ecs_storage.h"
#include "../steamvr/flail_chain.h"
#include "sigscan.h"
#include <chrono>
#include <memory>
#include <unordered_map>
#ifdef D2RVR_NATIVE_OPENXR
#include "memory.h"
#include "logging.h"
#include "hero_selection.h"
#include "bow_pose.h"
#include "warlock_bow.h"
#include "shield_pose.h"
#include "hand_swap_pose.h"
#include "held_pose.h"
#include "hand_reach.h"
#include "shield_steady.h"
#include "dev_scenarios.h"
#include "../steamvr/shield_surface.h"
#include "../steamvr/limb_board.h"
#include "../steamvr/look_at.h"
#include "../steamvr/corpse_bodies.h"
#include "wall_cells.h"
namespace gamestate {uint32_t ShieldVariant();uint32_t ShieldCode();uint32_t SurfaceCode(int);framevr::dualwield::Equipment MeleeEquipment();uint64_t LocalPlayer();uint32_t HandsKey();uint32_t WeaponSet();uint32_t Flails();}
namespace gamedraw {bool Now(uint32_t* serial);}   // vrcam: the game draw being posed for (a stereo pair's two passes are one), false outside one
#endif

namespace skel {
std::atomic<unsigned> g_interactionHidden{0};
void SetInteractionHidden(unsigned mask){g_interactionHidden=mask&3;}

namespace {

thread_local uint64_t t_guardedReads = 0;   // this thread's guarded reads, for the hook's ten-second line

SRWLOCK g_remoteLock = SRWLOCK_INIT;
std::vector<RemoteUpperBody> g_remoteBodies;
ULONGLONG g_remoteAt=0;
#ifdef D2RVR_NATIVE_OPENXR
SRWLOCK g_resolvedLock=SRWLOCK_INIT;
upperbody::Resolved g_resolved{};
uint64_t g_resolvedSession=0,g_resolvedAt=0;
uint32_t g_resolvedEpoch=0,g_resolvedHands=0,g_resolvedGeneration=0;
int g_resolvedClass=-1;
#endif

#pragma optimize("", off)
bool SafeCopy(void* dst, const void* src, size_t n) noexcept {
#ifdef D2RVR_NATIVE_OPENXR
    ++t_guardedReads;
    return framevr::ReadMemory(dst,src,n);
#else
    __try { memcpy(dst, src, n); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
#endif
}
#pragma optimize("", on)

template <class T> bool Get(uintptr_t a, T* v) { return a > 0x10000 && SafeCopy(v, (const void*)a, sizeof(T)); }
bool SafeWrite(void* dst, const void* src, size_t n) {
#ifdef D2RVR_NATIVE_OPENXR
    return (uintptr_t)dst>0x10000&&framevr::WriteMemory(dst,src,n);
#else
    return (uintptr_t)dst>0x10000&&SafeCopy(dst,src,n);
#endif
}

// One guarded copy per page, not per character (natively each is a system call).
std::string Str(uintptr_t p) {
    char buf[96];
    const int n = framevr::ReadText(p, buf, int(sizeof buf), SafeCopy);
    return n < 0 ? std::string() : std::string(buf, n);
}

SRWLOCK g_lock = SRWLOCK_INIT;
std::atomic<ULONGLONG> g_dumpUntil{0};
std::set<std::string> g_seen;
FILE* g_out = nullptr;
std::atomic<uint64_t> g_calls{0};

// What is remembered of each skeleton instance met (steamvr/aged_cache.h): at most Remembered
// entries a cache, one not looked up for RememberedFor forgotten at a sweep (a freed instance is
// not posed again), and at the limit the half looked up longest ago - never everything at once.
// The hero's rigs are kept longer: learning one checks its bind pose against the pose of that
// moment, and a druid's own rig is not posed while he is in a form.
constexpr size_t Remembered = 4096;
constexpr uint64_t RememberedFor = 30000, HeroRigsFor = 600000, SweepEvery = 2000;
namespace hookstats {
enum Cache { HeroRigs, HeroEntities, BowRigs, CrossbowRigs, FlailRigs, BodyKinds, CacheCount };
}

#ifdef D2RVR_NATIVE_OPENXR
// ---- The hook's own cost, for a headset log (no profiler) ----
// Every pose call's time and guarded reads (natively each read is a system call), summed per
// thread and handed to the shared totals now and then: one "Frame skeleton hook:" line every ten
// seconds. An identity look-up is what a skeleton costs when it is not remembered, or is checked
// again: its model's path read, its rig learned, its entity searched for in the registry.
namespace hookstats {
constexpr ULONGLONG ReportEvery = 10000;
constexpr uint64_t FlushNanos = 50'000'000;   // a thread hands its sums over this often
std::atomic<uint64_t> g_posed{0}, g_nanos{0}, g_reads{0}, g_longest{0};
std::atomic<uint64_t> g_identified{0}, g_identifyNanos{0};   // never reset: Report and Tell take differences
std::atomic<uint64_t> g_identifiedTold{0}, g_identifyNanosTold{0};
std::atomic<ULONGLONG> g_reported{0};
struct Local { uint64_t calls = 0, nanos = 0, reads = 0, longest = 0, flushed = 0; };
thread_local Local t_local;

void Longest(std::atomic<uint64_t>& most, uint64_t nanos) {
    for (uint64_t was = most.load(std::memory_order_relaxed); nanos > was && !most.compare_exchange_weak(was, nanos, std::memory_order_relaxed);) {}
}
struct Identifying {
    uint64_t started = framevr::hookmetrics::Nanos();
    ~Identifying() {
        g_identified.fetch_add(1, std::memory_order_relaxed);
        g_identifyNanos.fetch_add(framevr::hookmetrics::Nanos() - started, std::memory_order_relaxed);
    }
};
void Report(ULONGLONG now) {
    ULONGLONG last = g_reported.load(std::memory_order_relaxed);
    if (now - last < ReportEvery || !g_reported.compare_exchange_strong(last, now)) return;
    const uint64_t posed = g_posed.exchange(0), nanos = g_nanos.exchange(0), reads = g_reads.exchange(0), longest = g_longest.exchange(0);
    const uint64_t identifiedNow = g_identified.load(), identifyNanosNow = g_identifyNanos.load();
    const uint64_t identified = identifiedNow - g_identifiedTold.exchange(identifiedNow), identifyNanos = identifyNanosNow - g_identifyNanosTold.exchange(identifyNanosNow);
    if (!last || !posed) return;   // the first window has no start
    const double seconds = double(now - last) / 1000.0;
    char line[320];
    std::snprintf(line, sizeof line, "Frame skeleton hook: ten seconds: %.0f poses a second, %.2f ms a second, %.0f guarded reads a second "
        "(%.1f a pose), longest pose %.2f ms; identity look-ups %llu in %.2f ms", double(posed) / seconds, double(nanos) / 1e6 / seconds,
        double(reads) / seconds, double(reads) / double(posed), double(longest) / 1e6, static_cast<unsigned long long>(identified),
        double(identifyNanos) / 1e6);
    framevr::logging::Write(line);
}
// A cache forgot many entries at once (a sweep's aged ones, or its older half to make room): a
// line then, and one a second later with what identifying skeletons again cost meanwhile - to
// set beside vrcam's "a pair ... longest" hitch lines. Called under the cache's lock: no logging
// here, Tell writes from a pose call's end.
constexpr size_t ForgotAtOnce = 256;
constexpr ULONGLONG ForgotWatch = 1000;
constexpr const char* CacheNames[CacheCount] = {"hero rigs", "hero entities", "bow rigs", "crossbow rigs", "flail rigs", "bodies and heads"};
struct Forgotten { ULONGLONG at = 0; size_t dropped[CacheCount] = {}, held = 0, crowded = 0; uint64_t identified = 0, identifyNanos = 0; };
SRWLOCK g_forgotLock = SRWLOCK_INIT;
Forgotten g_forgotten;                 // g_forgotLock
std::atomic<int> g_forgotStage{0};     // 0 nothing; 1 to be told; 2 told, the second after being measured
std::atomic<uint64_t> g_longestAfter{0};
void Forgot(Cache cache, const framevr::CacheSweep& swept, ULONGLONG now) {
    if (swept.Dropped() < ForgotAtOnce && !swept.crowded) return;
    AcquireSRWLockExclusive(&g_forgotLock);
    if (!g_forgotStage.load(std::memory_order_relaxed)) {
        g_forgotten = {};
        g_forgotten.at = now;
        g_forgotten.identified = g_identified.load(); g_forgotten.identifyNanos = g_identifyNanos.load();
        g_longestAfter.store(0, std::memory_order_relaxed);
        g_forgotStage.store(1, std::memory_order_relaxed);
    }
    g_forgotten.dropped[cache] += swept.Dropped(); g_forgotten.held += swept.held; g_forgotten.crowded += swept.crowded;
    ReleaseSRWLockExclusive(&g_forgotLock);
}
void Tell(ULONGLONG now) {
    if (!g_forgotStage.load(std::memory_order_relaxed)) return;
    char line[400]; bool write = false;
    AcquireSRWLockExclusive(&g_forgotLock);
    const Forgotten& f = g_forgotten;
    size_t all = 0; for (const size_t n : f.dropped) all += n;
    if (const int stage = g_forgotStage.load(std::memory_order_relaxed); stage == 1) {
        int k = std::snprintf(line, sizeof line, "Frame skeleton hook: forgot %zu of %zu remembered skeletons at once (%zu to make room, the rest not posed lately):",
                              all, f.held, f.crowded);
        for (int i = 0; i < CacheCount && k < int(sizeof line) - 40; ++i)
            if (f.dropped[i]) k += std::snprintf(line + k, sizeof line - size_t(k), " %s %zu", CacheNames[i], f.dropped[i]);
        g_forgotStage.store(2, std::memory_order_relaxed);
        write = true;
    } else if (stage == 2 && now - f.at >= ForgotWatch) {
        std::snprintf(line, sizeof line, "Frame skeleton hook: in the %.1f s after forgetting %zu skeletons: identity look-ups %llu in %.2f ms, longest pose %.2f ms",
                      double(now - f.at) / 1000.0, all, static_cast<unsigned long long>(g_identified.load() - f.identified),
                      double(g_identifyNanos.load() - f.identifyNanos) / 1e6, double(g_longestAfter.load()) / 1e6);
        g_forgotStage.store(0, std::memory_order_relaxed);
        write = true;
    }
    ReleaseSRWLockExclusive(&g_forgotLock);
    if (write) framevr::logging::Write(line);
}
// One pose call, from the game's own pose to the hook's return.
struct Call {
    uint64_t started = framevr::hookmetrics::Nanos(), reads = t_guardedReads;
    ~Call() {
        const uint64_t ended = framevr::hookmetrics::Nanos(), took = ended - started;
        auto& l = t_local;
        ++l.calls; l.nanos += took; l.reads += t_guardedReads - reads;
        if (took > l.longest) l.longest = took;
        if (ended - l.flushed < FlushNanos) return;
        g_calls.fetch_add(l.calls, std::memory_order_relaxed);
        g_posed.fetch_add(l.calls, std::memory_order_relaxed);
        g_nanos.fetch_add(l.nanos, std::memory_order_relaxed);
        g_reads.fetch_add(l.reads, std::memory_order_relaxed);
        Longest(g_longest, l.longest);
        if (g_forgotStage.load(std::memory_order_relaxed)) Longest(g_longestAfter, l.longest);
        l = {}; l.flushed = ended;
        const ULONGLONG now = GetTickCount64();
        Tell(now);
        Report(now);
    }
};
}  // namespace hookstats
#define SKELETON_IDENTIFYING hookstats::Identifying identifying
#else
#define SKELETON_IDENTIFYING
namespace hookstats { inline void Forgot(Cache, const framevr::CacheSweep&, ULONGLONG) {} }
#endif

// ---- One pose call: what its helpers read of the skeleton instance, read once ----
// An instance's first 0x28 bytes hold its name object (+0), its model (+8) and its world pose
// (+0x20): one guarded read, and the model's skeleton (model +8) a second. Each helper read
// these field by field for itself before.
struct Noted;
#ifdef D2RVR_NATIVE_OPENXR
// What a skeleton instance is, for look-at and bodies both (the "known" namespace below): its
// kind (players, items and props are Kind::None), its entity, and its model's path as a key
// (every monster of a kind shares its head and limbs).
//   pathKind: what the path alone says; kind is None too while no entity holds the instance.
//   at: when the instance was last checked to be this.
//   farUntil: found beyond reach, not looked at again before then - look-at's reach, and bodies'.
//   nameObject, modelObject, skeleton: the instance's own pointers when its path was read. While
//   they are these the path is not read again.
enum KnownUse { ForHeads, ForBodies, KnownUses };
struct KnownBody {
    framevr::limbs::Kind kind = framevr::limbs::Kind::None, pathKind = framevr::limbs::Kind::None;
    uint32_t entity = 0; uint64_t model = 0; ULONGLONG at = 0; ULONGLONG farUntil[KnownUses] = {}; bool form = false;
    uintptr_t nameObject = 0, modelObject = 0, skeleton = 0;
};
#endif
struct Posed {
    uintptr_t self = 0;
    Noted* note = nullptr;   // this thread's note of the instance (below); none for an instance that is not being posed
    int identity = 0;   // 0 not read yet, 1 read, -1 does not read
    uintptr_t nameObject = 0, model = 0, worldPose = 0, skeleton = 0;
    // The skeleton's bone count and bones (skeleton +8, +0xC, packed): one read (Boned).
    int boned = 0;
    int boneCount = 0; uintptr_t bones = 0;
    // The pose buffer (world pose: the bone count, then its matrices, packed): one read, for
    // look-at and bodies both.
    int buffer = 0;
    uintptr_t matrices = 0; int count = 0;
    // The entity's placement, for look-at and bodies both (ecs::Placement).
    int placed = 0;
    uint32_t placedEntity = 0; float placement[16] = {};
#ifdef D2RVR_NATIVE_OPENXR
    // What look-at and bodies are set to, and what the instance is known as: one look under one
    // shared lock a pose call (known::Shared).
    int shared = 0;
    bool headsOn = false, bodiesOn = false, known = false;
    float eye[3] = {}, headsUpm = 0, centre[3] = {}, bodiesUpm = 0, radius = 0;
    KnownBody body;
    // The pose itself, once look-at has read it: what the buffer holds - or, while `owed`, what it
    // is to hold: the head turned, not yet written (looks::Turn, bodies::Limbs, looks::Finish).
    // Bodies bends from this and its write is then the only one; else Finish writes it.
    const float* held = nullptr;
    bool owed = false;
    // The hero's transform, when Arms took this pose for the hero's (HeroOf): what HeroTransform
    // gave each of its callers in this pose, from the look-up Arms had already made.
    int heroPlaced = 0;
    HeroXform hero; float heroLocal[16] = {};
#endif
    explicit Posed(uintptr_t instance);
    Posed(uintptr_t instance, Noted* noted) : self(instance), note(noted) {}
};
// A skeleton's bone count and its bones, in one guarded read of the two packed fields.
bool Boned(Posed& p) {
    if (!p.boned) {
        p.boned = -1;
        unsigned char raw[12];
        if (p.skeleton > 0x10000 && SafeCopy(raw, (const void*)(p.skeleton + 8), sizeof raw)) {
            memcpy(&p.boneCount, raw, 4); memcpy(&p.bones, raw + 4, 8);
            p.boned = 1;
        }
    }
    return p.boned > 0;
}
bool Identify(Posed& p) {
    if (!p.identity) {
        p.identity = -1;
        uint64_t head[5];
        if (p.self > 0x10000 && SafeCopy(head, (const void*)p.self, sizeof head)) {
            p.nameObject = uintptr_t(head[0]); p.model = uintptr_t(head[1]); p.worldPose = uintptr_t(head[4]);
            if (Get(p.model + 8, &p.skeleton)) p.identity = 1;
        }
    }
    return p.identity > 0;
}
// What this thread last found of a skeleton instance, by its address: one look-up a pose, no
// lock. A note is only as good as what it was taken from, so each carries what it is checked
// against (below), and a slot is simply overwritten by another instance with the same hash.
struct Noted {
    uintptr_t self = 0;
    // Not the hero's rig (Arms): for this skeleton, while no hero rig was forgotten since
    // (g_heroesForgot), and for NotedFor - then the shared entry is looked up, and stamped, again.
    uintptr_t skeleton = 0; uint32_t forgot = 0; ULONGLONG notHeroAt = 0;
    // Look-at and bodies leave this instance alone until then: what their shared entries said
    // when last looked up (not a body, re-checked after OtherRecheck; or beyond reach, farUntil).
    // Those entries do not change before then, so the look-up would say the same.
    ULONGLONG headsUntil = 0, bodiesUntil = 0;
    ULONGLONG corpseUntil = 0;   // and the search for monsters' corpses (corpses::Offer)
    bool bodiesFar = false;   // bodies counts a far body's pose in its ten-second line
    // Where its entity's transform was found last time (ecs::Placement): checked against the
    // storage's packed list before it is used, so one read where the walk took three.
    framevr::ecsstorage::DenseHint placedAt;
    // Not the held bow, not a crossbow (PoseMotionBow, CaptureCrossbow): what the shared entry
    // for this skeleton and these bones said, for NotedFor - then it is looked up, and stamped, again.
    uintptr_t bowSkeleton = 0, bowBones = 0, crossbowSkeleton = 0, crossbowBones = 0;
    ULONGLONG notBowAt = 0, notCrossbowAt = 0;
    // Not a flail's chain (PoseFlailChain): the same, for NotedFor.
    uintptr_t flailSkeleton = 0, flailBones = 0;
    ULONGLONG notFlailAt = 0;
};
constexpr ULONGLONG NotedFor = 1000;
thread_local std::array<Noted, 1024> t_noted{};
Noted& NoteOf(uintptr_t self) {
    Noted& note = t_noted[size_t(((uint64_t(self) >> 4) * 0x9E3779B97F4A7C15ull) >> 54)];
    if (note.self != self) { note = {}; note.self = self; }
    return note;
}
Posed::Posed(uintptr_t instance) : self(instance), note(&NoteOf(instance)) {}

float g_heroPos[3] = {};   // the world camera's look-at, from vrcam
float g_eyeGround[2] = {};bool g_eyeGroundOk = false;   // under the eyes (SetEyeGround), same lock

// The hero's world placement is applied at draw time, not in the pose. Look for
// it near the SkeletonInstance: in it, in what it points at, and one more hop -
// any spot whose floats read as the hero's x and z, with the floats around it.
void FindHeroTransform(uintptr_t self) {
    fprintf(g_out, "   looking for the hero position %.2f %.2f %.2f near the instance\n", g_heroPos[0], g_heroPos[1], g_heroPos[2]);
    std::set<uintptr_t> scanned;
    int hits = 0;
    auto scan = [&](uintptr_t base, const char* how, uintptr_t via) {
        if (base < 0x10000 || !scanned.insert(base).second || hits > 40) return;
        float f[0x600 / 4];
        if (!SafeCopy(f, (const void*)base, sizeof f)) return;
        for (int i = 0; i + 2 < (int)(sizeof f / 4) && hits <= 40; ++i) {
            if (fabsf(f[i] - g_heroPos[0]) > 3.0f) continue;
            const int zi = fabsf(f[i + 1] - g_heroPos[2]) < 3.0f ? i + 1 : fabsf(f[i + 2] - g_heroPos[2]) < 3.0f ? i + 2 : -1;
            if (zi < 0) continue;
            ++hits;
            fprintf(g_out, "   HIT %s %p +0x%X (via %p): x %.3f, z at +%d\n", how, (void*)base, i * 4, (void*)via, f[i], (zi - i) * 4);
            const int s = std::max(0, i - 14);
            for (int k = s; k < s + 20 && k < (int)(sizeof f / 4); k += 4)
                fprintf(g_out, "      +0x%03X: %10.4f %10.4f %10.4f %10.4f\n", k * 4, f[k], f[k + 1], f[k + 2], f[k + 3]);
        }
    };
    scan(self, "self", 0);
    uint64_t q1[0x400 / 8];
    if (!SafeCopy(q1, (const void*)self, sizeof q1)) return;
    for (int a = 0; a < (int)(sizeof q1 / 8); ++a) {
        if (q1[a] < 0x10000 || q1[a] > 0x7FFFFFFFFFFFull) continue;
        scan((uintptr_t)q1[a], "self->", self + a * 8);
        uint64_t q2[0x200 / 8];
        if (!SafeCopy(q2, (const void*)q1[a], sizeof q2)) continue;
        for (int b = 0; b < (int)(sizeof q2 / 8); ++b)
            if (q2[b] > 0x10000 && q2[b] < 0x7FFFFFFFFFFFull) scan((uintptr_t)q2[b], "self->->", (uintptr_t)q1[a] + b * 8);
    }
    fprintf(g_out, "   %d hits\n", hits);
}

// The bone's bind-pose (rest) translation, model space, from its InverseWorld4x4
// at +0x50 (stride 0xA4). Defined with the matrix helpers below.
bool BindTranslation(uintptr_t bone, float out[3]);

void DumpOne(uintptr_t self) {
    uintptr_t modelInst = 0, skel = 0, world = 0, nameObj = 0;
    if (!Get(self + 0x08, &modelInst) || !Get(modelInst + 0x08, &skel) || !Get(self + 0x20, &world)) return;
    Get(self, &nameObj);
    uintptr_t nameP = 0; Get(nameObj + 8, &nameP);
    const std::string model = Str(nameP);
    uintptr_t skelNameP = 0, bones = 0; int32_t count = 0;
    Get(skel, &skelNameP); Get(skel + 8, &count); Get(skel + 0xC, &bones);
    const std::string skelName = Str(skelNameP);
    const std::string key = skelName + "|" + std::to_string(count);
    if (count <= 0 || count > 1024 || !g_seen.insert(key).second || !g_out) return;

    int32_t wpCount = 0; uintptr_t mats = 0;
    Get(world, &wpCount); Get(world + 4, &mats);
    fprintf(g_out, "\n== instance %p  model '%s'  skeleton '%s' @%p  bones %d @%p  world pose %p (%d bones, matrices %p)\n",
            (void*)self, model.c_str(), skelName.c_str(), (void*)skel, count, (void*)bones, (void*)world, wpCount, (void*)mats);
    // stride: 0xA4 expected; confirm with the hierarchy, else try the neighbours
    size_t stride = 0;
    for (size_t s : {0xA4, 0xA8, 0xA0, 0xAC, 0xB0, 0x9C, 0xB4, 0xB8, 0xC0}) {
        bool ok = true;
        for (int i = 0; i < count && ok; ++i) {
            int32_t parent = -2; uintptr_t nm = 0;
            ok = Get(bones + i * s + 8, &parent) && Get(bones + i * s, &nm) && !Str(nm).empty() &&
                 (i == 0 ? parent == -1 : (parent >= -1 && parent < i));
        }
        if (ok) { stride = s; break; }
    }
    fprintf(g_out, "   bone stride 0x%zX%s\n", stride, stride ? "" : " (NOT FOUND - raw first bytes below)");
    if (!stride) {
        uint8_t raw[0x180] = {};
        if (SafeCopy(raw, (const void*)bones, sizeof raw))
            for (int i = 0; i < (int)sizeof raw; i += 16) {
                fprintf(g_out, "   +%03X:", i);
                for (int k = 0; k < 16; k += 4) { uint32_t v; memcpy(&v, raw + i + k, 4); fprintf(g_out, " %08X", v); }
                fprintf(g_out, "\n");
            }
        return;
    }
    if (model.find("/character/player/") != std::string::npos) FindHeroTransform(self);
    for (int i = 0; i < count; ++i) {
        uintptr_t nm = 0; int32_t parent = 0; float m[16] = {};
        Get(bones + i * stride, &nm); Get(bones + i * stride + 8, &parent);
        const bool haveM = i < wpCount && SafeCopy(m, (const void*)(mats + i * 64), 64);
        fprintf(g_out, "   [%3d] parent %3d  %-40s", i, parent, Str(nm).c_str());
        if (haveM) fprintf(g_out, "  t %8.3f %8.3f %8.3f  x %6.3f %6.3f %6.3f", m[12], m[13], m[14], m[0], m[1], m[2]);
        float b[3];   // the rest pose: a shapeshift form's posture comes from it
        if (stride == 0xA4 && BindTranslation(bones + i * stride, b)) fprintf(g_out, "  b %8.3f %8.3f %8.3f", b[0], b[1], b[2]);
        fprintf(g_out, "\n");
    }
    fflush(g_out);
}

// ---------------------------------------------------------------------------
// Arms. The world pose is in model space (y up, the model faces +z, its left
// is +x), one row-major 4x4 per bone, row-vector convention: W = Local * W(parent),
// translation in [12..14]. Bones come parents first, so one pass in index order
// re-derives every descendant of a bone we turned.

struct Mat { float m[16]; };

// a * b: each row of a, as a row vector, taken through b.
Mat Mul(const Mat& a, const Mat& b) {
    Mat r{};
    for (int row = 0; row < 4; ++row)
        for (int k = 0; k < 4; ++k) {
            const float x = a.m[row * 4 + k];
            for (int col = 0; col < 4; ++col) r.m[row * 4 + col] += x * b.m[k * 4 + col];
        }
    return r;
}

// Inverse of an affine row-vector matrix (rotation+scale part by full 3x3 inverse).
Mat InvAffine(const Mat& a) {
    const float* m = a.m;
    const float c00 = m[5]*m[10] - m[6]*m[9], c01 = m[6]*m[8] - m[4]*m[10], c02 = m[4]*m[9] - m[5]*m[8];
    const float det = m[0]*c00 + m[1]*c01 + m[2]*c02;
    const float id = fabsf(det) > 1e-12f ? 1.0f / det : 0.0f;
    Mat r{};
    r.m[0] = c00*id;                       r.m[1] = (m[2]*m[9] - m[1]*m[10])*id; r.m[2] = (m[1]*m[6] - m[2]*m[5])*id;
    r.m[4] = c01*id;                       r.m[5] = (m[0]*m[10] - m[2]*m[8])*id; r.m[6] = (m[2]*m[4] - m[0]*m[6])*id;
    r.m[8] = c02*id;                       r.m[9] = (m[1]*m[8] - m[0]*m[9])*id;  r.m[10] = (m[0]*m[5] - m[1]*m[4])*id;
    for (int j = 0; j < 3; ++j) r.m[12+j] = -(m[12]*r.m[j] + m[13]*r.m[4+j] + m[14]*r.m[8+j]);
    r.m[15] = 1.0f;
    return r;
}

bool BindTranslation(uintptr_t bone, float out[3]) {
    Mat inv{};
    if (!SafeCopy(inv.m, (const void*)(bone + 0x50), sizeof inv.m)) return false;
    for (float f : inv.m) if (!std::isfinite(f)) return false;
    const Mat w = InvAffine(inv);
    out[0] = w.m[12]; out[1] = w.m[13]; out[2] = w.m[14];
    return std::isfinite(out[0] + out[1] + out[2]);
}

struct V3 { float x, y, z; };
V3 Pos(const Mat& a) { return {a.m[12], a.m[13], a.m[14]}; }
V3 Sub(V3 a, V3 b) { return {a.x-b.x, a.y-b.y, a.z-b.z}; }
float Dot(V3 a, V3 b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
V3 Cross(V3 a, V3 b) { return {a.y*b.z - a.z*b.y, a.z*b.x - a.x*b.z, a.x*b.y - a.y*b.x}; }
float Len(V3 a) { return sqrtf(Dot(a, a)); }
V3 Norm(V3 a) { const float l = Len(a); return l > 1e-6f ? V3{a.x/l, a.y/l, a.z/l} : V3{0, 0, 1}; }

// The row-vector rotation (v' = v * R, as a 4x4 with no translation) taking direction a onto b.
Mat RotBetween(V3 a, V3 b) {
    a = Norm(a); b = Norm(b);
    const V3 axis = Cross(a, b);
    const float s = Len(axis), c = Dot(a, b);
    Mat r{}; r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1.0f;
    if (s < 1e-6f) {
        if (c > 0) return r;
        // opposite: half turn about any axis perpendicular to a
        V3 p = fabsf(a.x) < 0.9f ? Norm(Cross(a, {1, 0, 0})) : Norm(Cross(a, {0, 1, 0}));
        const float x = p.x, y = p.y, z = p.z;
        const float R[9] = {2*x*x-1, 2*x*y, 2*x*z, 2*x*y, 2*y*y-1, 2*y*z, 2*x*z, 2*y*z, 2*z*z-1};
        for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) r.m[i*4+j] = R[i*3+j];
        return r;
    }
    const V3 k = {axis.x/s, axis.y/s, axis.z/s};
    const float t = 1 - c;
    // column-convention Rodrigues, transposed for row vectors
    const float Rc[9] = {c + k.x*k.x*t,     k.x*k.y*t - k.z*s, k.x*k.z*t + k.y*s,
                         k.y*k.x*t + k.z*s, c + k.y*k.y*t,     k.y*k.z*t - k.x*s,
                         k.z*k.x*t - k.y*s, k.z*k.y*t + k.x*s, c + k.z*k.z*t};
    for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) r.m[i*4+j] = Rc[j*3+i];
    return r;
}

// Turn bone b about its own position so its rotation part is followed by R.
void TurnAboutSelf(Mat& w, const Mat& R) {
    const V3 p = Pos(w);
    w.m[12] = w.m[13] = w.m[14] = 0;
    w = Mul(w, R);
    w.m[12] = p.x; w.m[13] = p.y; w.m[14] = p.z;
}

struct Hero {
    uintptr_t skel = 0; int count = 0;
    std::vector<int> parent;
    std::vector<char> inHead;   // head_bind_jnt and everything under it (hair, helmet)
    std::vector<char> inNeck;   // the neck's lowest bone and everything under it (neck, head)
    int neck = -1;              // that bone: the neck's base on the chest
    // R_weapon_attach / L_weapon_attach, under each wrist: where the game hangs
    // what the hand holds (the sorceress's staff hangs on the left one).
    int weapon[2] = {-1, -1};
    // two_hand_weapon_attach (the barbarian's rig, under the body, not a wrist): the game hangs a
    // two-handed weapon on it in some animations - walking with a great axe (2026-10-06).
    int twoHand = -1;
    // shield_attach, under the left FOREARM (not the wrist): where the game
    // actually hangs a shield. Posed from the tracked hand so it bends with the wrist.
    int shieldAttach = -1;
    std::vector<char> upper;    // spine_01 and everything under it: the body above the pelvis
    int upr[2] = {-1, -1}, lwr[2] = {-1, -1}, hand[2] = {-1, -1};   // [0] right, [1] left
    // first knuckles: index, middle, pinky - they give the hand's own axes
    int ind[2] = {-1, -1}, mid[2] = {-1, -1}, pnk[2] = {-1, -1};
    // the middle finger's knuckle itself (hand_reach.h Knuckle): mid where the finger starts there, the next
    // joint where it starts at its metacarpal (amazon, paladin, druid). The palm's middle is half way to it.
    int knuckle[2] = {-1, -1};
    int head = -1, spine = -1, pelvis = -1;
    int eyes[2] = {-1, -1};     // eyeball bones, where the rig has them
    // Where this hero's eyes are, standing (model space y): the camera's height
    // per class. And the pelvis standing: how far above it the animation lifts
    // the hips is a jump (the barbarian's Leap), the camera goes up with it.
    float eyeY = 0.0f, pelvisY = 0.0f;
    V3 eyeBind{};
    int leg[2][3] = {{-1,-1,-1},{-1,-1,-1}}; // hip, knee, ankle
    // The bind pose (model space, from granny_bone::InverseWorld4x4 at +0x50),
    // what the body above the pelvis is held in instead of the animation.
    std::vector<Mat> bind;
    std::vector<char> inHand;   // under a hand (fingers, weapon): keeps the animation's grip
    // Left-handed play's mirror world (hand_swap_pose.h): each bone's twin across the body and how it
    // is carried there. ok only with a bind pose that read as one.
    handswap::MirrorRig mirror;
    // The fingers of each hand, for the fist: chains of bones from the wrist
    // out (a metacarpal first where the rig has one - it is not bent).
    struct Finger { std::vector<int> bones; int firstBend = 0; bool thumb = false; };
    std::vector<Finger> fingers[2];
    bool bindOk = false;
    int cls = -1;   // kHeroClasses, from the model's folder
    // A druid shapeshift form's rig (framevr::shapeshift: 1 werewolf, 2 werebear; enemy
    // models, 2026-10-21): held with its torso tipped upright about the spine root
    // (upright, a rotation) and grafted under the player by its shoulders, at the
    // shoulders' height then (shoulderUp). eyeY is then the rig's eye for those shoulders.
    int form = 0;
    Mat upright{{1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1}};
    float shoulderUp = 0.0f;
};

std::atomic<int> g_lockState{0};
std::atomic<int> g_heroClass{-1};
SRWLOCK g_namesLock = SRWLOCK_INIT;
std::map<uintptr_t, std::vector<std::string>> g_boneNames;   // per skeleton, for [debug] shrink_bone
std::atomic<float> g_attachSize[2];   // this pose's R/L_weapon_attach size relative to its wrist, as the game animates it
// [diag] a two-handed weapon while it is held (vrcam logs it): in the game's own pose, each attach
// bone against its own wrist compared with the grip (cm, deg), the two bones' skin origins apart
// (invBind x world: where each would draw the weapon) and each one's from the right wrist.
std::atomic<float> g_diag[14];
// The game's animation holds the weapon in the hand as the grip has it (its attach bone within 2 cm
// and 4 deg of the grip - standing; walking moves it 14 cm): HoldWeaponItem lets the weapon's own
// skeleton animate and remembers it then, and holds it in that pose otherwise.
std::atomic<bool> g_weaponCalm{true};
SRWLOCK g_rAttachLock = SRWLOCK_INIT;
Mat g_rAttach{};   // the hero's R_weapon_attach as we left it (model space), for WeaponEntityDiag
// and the whole pose, the game's and ours, with the bone names: which bone does the weapon follow?
std::vector<Mat> g_diagOld, g_diagNew;
int g_diagWrist = -1, g_diagAttach = -1;
uintptr_t g_diagSkel = 0;
std::atomic<float> g_eyeY{0.0f}, g_lift{0.0f}, g_rawLift{0.0f};
#if D2RVR_FIRST_PERSON
std::atomic<int> g_gunAxis{0};   // GunAxis
// Left-handed play: the L_weapon_attach axis across the held bow's plane, read off the bow's own rig
// (PoseMotionBow): (hero generation << 2) | axis + 1, 0 = not known. The bow's bone is turned over it.
std::atomic<uint32_t> g_bowPlaneAxis{0};
// The held bow's own up and forward on that bone, read there too: a Warlock's bow is laid in his hand by them
// (warlock_bow.h). For that hero generation only.
SRWLOCK g_bowHoldLock = SRWLOCK_INIT;
warlockbow::Hold g_bowHold{};
uint32_t g_bowHoldGeneration = 0;
struct GunBoneOut { float o[3], ax[3][3]; ULONGLONG at; Mat leftToHead; uintptr_t hero;
#ifdef D2RVR_NATIVE_OPENXR
    MeleeWeaponPose melee{};bool haveMelee=false;
    Mat bloodGrip[2]{};uint32_t bloodCode[2]{};int bloodClass=-1;
    uint32_t poseStamp=0;bool havePoseStamp=false;
    bow::Vec handOffset{};
    bool crossbow=false;Mat crossbowWorld{};uint32_t weaponKey=0,heroGeneration=0;
    uint64_t session=0;uint32_t equipment=0,worldEpoch=0;float crossbowUpm=0;
#endif
};
SRWLOCK g_gunBoneLock = SRWLOCK_INIT;
GunBoneOut g_gunBone{};
#ifdef D2RVR_NATIVE_OPENXR
MeleeWeaponPose g_shieldPose{},g_offhandPose{};ULONGLONG g_shieldAt=0,g_offhandAt=0;
framevr::guard::Pose g_shieldGuardPose{};
// Two claws as a guard (guard::Crossed), under g_gunBoneLock.
struct ClawGuard {framevr::guard::Pose pose{};bool crossed=false;float apart=0;uint32_t generation=0;} g_clawGuard;
struct ShieldContext {
    framevr::guard::Pose pose{};V3 player{};uintptr_t hero=0;
    uint32_t generation=0,equipment=0;uint64_t session=0;
    Mat attach{};   // the shield's attach bone in the world as posed (held items collide: the mesh's box in its frame)
};
ShieldContext g_shieldContext{},g_renderedShieldContext{};
// Held items collide (steamvr/held_collision.h): the shield's rendered mesh as a box in its attach bone's frame
// (ShieldRendered), for as long as the same hero holds the same things. Under g_gunBoneLock.
struct HeldPlate {bool ok=false;uint32_t generation=0,equipment=0;framevr::held::Plate plate{};} g_heldPlate;
// Each item as the controller holding it held it in the last pose (that controller's frame, metres): PoseBody
// writes it, HeldCollide carries it by this pose's controllers to where it would be drawn with no push.
struct HeldItems {
    ULONGLONG at=0;uint32_t generation=0;
    bool blade[2]{};framevr::math::Vec grip[2]{},along[2]{};   // per arm (0 right, 1 left): a weapon's grip and blade
    int shield=0,shieldArm=-1;framevr::held::Plate plate{};    // shield: 0 none, 1 drawn but its mesh not measured, 2 the box
};
// The solver and what it gave this pose stamp (each stamp is posed more than once: once per eye).
struct HeldStep {bool primed=false,stamped=false;uint32_t stamp=0;double time=0,clock=0;float push[2][3]{};};
// arms: bit 0 the right controller, bit 1 the left (both for two items meeting; one for an item meeting the world).
// sound: the game's metal sound too (two items: a hard knock, held::KnockSoundSpeed; the world: held::SoundSpeed).
struct HeldClank {bool waiting=false;float strength=0;unsigned arms=0;bool sound=false;ULONGLONG at=0;};
SRWLOCK g_heldLock=SRWLOCK_INIT;
HeldItems g_heldItems;HeldStep g_heldStep;HeldClank g_heldClank;
// A flail's chain swings (steamvr/flail_chain.h; [hands] flail_chain): the world as the hero's last pose placed him -
// its units a metre, the ground's height (his model's origin), his eyes (the chain keeps out of his head) and the turn
// count (a snap turn) - for the chain's own pose (PoseFlailChain). Under g_flailWorldLock.
struct FlailWorld {float unitsPerMetre=0,floor=0;float eyes[3]={NAN,NAN,NAN};uint32_t turn=0,generation=0;ULONGLONG at=0;};
SRWLOCK g_flailWorldLock=SRWLOCK_INIT;FlailWorld g_flailWorld;
std::atomic<bool> g_flailLive{false};   // Input::flailChain, read without a lock: every skeleton's pose asks
// What the skeleton hook met while a flail is in hand, for the line that says why no chain swings (WatchFlails): when a
// posed skeleton was last the hero's held flail, how many skeletons had chain bones but no chain (and the last reason),
// how many flail rigs were someone else's, and how many poses found no fresh world. Reset as a flail is taken up.
std::atomic<ULONGLONG> g_flailHeldAt{0};
std::atomic<unsigned> g_flailBroken{0},g_flailOthers{0},g_flailNoWorld{0};
std::atomic<uint8_t> g_flailBrokenWhy{0};
framevr::held::Solver g_heldSolver;
// Held items meet the world (steamvr/held_world.h; VR Settings > Physics > Weapons hit walls): its solver, the walls
// and floor gathered for its last step, and how long HeldCollide took (for the ten-second report). Under g_heldLock.
framevr::held::WorldSolver g_heldWorld;
framevr::held::Surroundings g_heldSurroundings;
struct HeldCost {uint64_t ticks=0,worst=0;unsigned steps=0;uint64_t patchAge=0;bool patch=false;} g_heldCost;
struct ShieldBound {int bone=-1;framevr::math::Vec low{},high{};};
struct ShieldRenderSource {
    uintptr_t self=0,model=0,skeleton=0,bones=0,hero=0;
    uint32_t entity=UINT32_MAX,parent=0,generation=0,equipment=0;
    uint64_t session=0;int count=0,boundCount=0;
    std::array<ShieldBound,16> bounds{};
};
ShieldRenderSource g_shieldRenderSource;
std::atomic<uint32_t> g_shieldEntity{UINT32_MAX};
// Cumulative milestones collected while the developer overlay is enabled.
std::atomic<unsigned> g_shieldStages{0};
std::atomic<unsigned> g_shieldStagesSeen{0};   // the same, always, for the held-collision report (taken every ten seconds)
void ShieldStage(unsigned bit){g_shieldStagesSeen.fetch_or(bit,std::memory_order_relaxed);if(devscenarios::DebugDraws())g_shieldStages.fetch_or(bit,std::memory_order_relaxed);}
struct CrossbowGeometry {Mat boltToAttach{};uintptr_t hero=0;uint32_t generation=0,key=0;ULONGLONG at=0;};
CrossbowGeometry g_crossbowGeometry;
framevr::crossbow::Pose g_crossbowPose;
std::atomic<unsigned> g_crossbowStages{0};
// When the hero's last weapon pose held a crossbow, else 0. Only within 100 ms
// of one, as the capture itself requires, is every posed rig searched for its
// helper bones; a static crossbow posed outside that is found by
// RefreshCrossbow's scan of the skeleton storage.
std::atomic<ULONGLONG> g_crossbowHeldAt{0};
struct CrossbowRenderSource {
    uintptr_t self=0,hero=0;uint32_t parent=0,generation=0,equipment=0;
    int count=0,cog=-1;Mat relative{};ULONGLONG seen=0;
};
CrossbowRenderSource g_crossbowRenderSource; // g_gunBoneLock
std::atomic<uint32_t> g_crossbowEntity{UINT32_MAX};
#endif
// [debug] the line the left hand takes the weapon by (staff, spear, sword), the same frame
struct GrabLineOut { float a[3], b[3]; ULONGLONG at; };
GrabLineOut g_grabLine{};
#endif
std::atomic<ULONGLONG> g_eyeAt{0};
std::atomic<float> g_eyeSettled{0.0f};   // the eye height the ease is heading for (HeroEye)
// The world's scale (HeroEye): a person's eye height, kept through a druid's form - the
// eyes stand at the form's height, the world stays the druid's size (Cal, 2026-10-21: a
// world scaled with the form looked awkward). g_personEye: the hero's own rig, last posed.
std::atomic<float> g_scaleEye{0.0f}, g_personEye{0.0f}, g_personWorldScale{0.0f};
std::atomic<float> g_poseYaw[3];
// The camera's eye height eases when the hero's rig changes (a shapeshift), and the
// form's hips, legs and tail are held while it stands (shapeshift_form.h).
SRWLOCK g_formLock = SRWLOCK_INIT;
framevr::shapeshift::EyeEase g_eyeEase;   // g_formLock
framevr::shapeshift::LegHold g_legHold;   // g_formLock
// Both eyes of a pair share one input stamp: the ease and the hold step once per pair,
// so the two eyes never draw different heights. (g_formLock)
uint32_t g_eyeStamp = 0, g_legStamp = 0; float g_eyeTarget = 0, g_eyeShown = 0, g_legWeight = 1; bool g_eyeStamped = false, g_legStamped = false;
// The form rig taken as the hero: kept while the game still draws it (RigGoneMs) unless
// another is clearly nearer the player (a summon can share the rig). (g_formLock)
uintptr_t g_formSelf = 0; ULONGLONG g_formSelfAt = 0; float g_formApart = 0;
std::atomic<ULONGLONG> g_formPosedAt{0};   // a form rig was the hero then: the druid's own model is not
// When each rig was last posed as the hero: [0] a person's (the druid's own), [1] the
// werewolf's, [2] the werebear's - the one the state sample names, while the game swaps them.
std::atomic<ULONGLONG> g_rigPosedAt[3] = {};
// The skeleton file a SkeletonInstance was made from (its file name only), for the log.
void SkeletonFile(uintptr_t self,char* out,size_t size) {
    uintptr_t nameObject=0,namePointer=0;
    std::string s=Get(self,&nameObject)&&nameObject&&Get(nameObject+8,&namePointer)&&namePointer?Str(namePointer):std::string();
    const auto slash=s.find_last_of('/');if(slash!=std::string::npos)s=s.substr(slash+1);
    std::snprintf(out,size,"%s",s.empty()?"?":s.c_str());
}
// Room-scale (2026-11-08): the body moved under the tracked neck (first person), for the log - players
// reported their legs left behind when they stepped. Per pose: asked for, done, refused as too far.
std::atomic<unsigned> g_neckPoses{0},g_neckApplied{0},g_neckFar{0};
std::atomic<float> g_neckFarthest{0};   // the largest move this window, in eye heights
// Why the hero's pose had no body under the neck, by the hook's exits (Arms), per pose.
enum NeckWhy {WhyNoPosition,WhyNotStanding,WhyInactive,WhyNotAsked,WhyNoFacing,WhyNoEye,WhyNoHands,WhyNoFrame,WhyNoBind,WhyCount};
std::atomic<unsigned> g_neckWhy[WhyCount]{};
std::atomic<float> g_neckApart{1e9f};
// Room-scale, 2026-11-08 (legs "stretched and still attached to the center"): where the posed body's lowest bone
// and pelvis end up against the ground under the eyes (eye heights, the window's largest), the hero bodies posed
// (distinct skeleton instances), and skeletons standing at the hero that are not posed as a body (the legs' own
// model piece?) - sampled for a moment every 5 s, in developer builds only: for that moment every skeleton the
// game poses has its entity looked up (ecs::CandidatePosition, ten guarded reads each), and every 5 s a player
// stood away from the room's centre that was a burst of them on the pose workers.
std::atomic<float> g_feetFromEye{-1},g_pelvisFromEye{-1};
SRWLOCK g_partsLock=SRWLOCK_INIT;
struct PartSeen {uintptr_t self=0;int bones=0;float atHero=0,atEye=0;char name[56]{};};
std::array<PartSeen,8> g_parts{};int g_partCount=0;
std::array<PartSeen,8> g_bodies{};int g_bodyCount=0;
#ifdef D2RVR_DEVELOPER
std::atomic<uint64_t> g_partsUntil{0};
#endif
void NotePart(std::array<PartSeen,8>& list,int& count,const PartSeen& p) {
    for(int i=0;i<count;++i)if(list[i].self==p.self)return;
    if(count<int(list.size()))list[count++]=p;
}   // the nearest a refused rig stood to the hero point (the hero's own, stepped away), world units
void ReportNeckFollow() {
    static std::atomic<uint64_t> nextAt{0};
    auto before=nextAt.load();const auto now=GetTickCount64();
    if(now<before||!nextAt.compare_exchange_strong(before,now+5000))return;
    const unsigned poses=g_neckPoses.exchange(0),applied=g_neckApplied.exchange(0),tooFar=g_neckFar.exchange(0);
    const float farthest=g_neckFarthest.exchange(0),apart=g_neckApart.exchange(1e9f);
    unsigned why[WhyCount],missed=0;for(int i=0;i<WhyCount;++i)missed+=why[i]=g_neckWhy[i].exchange(0);
    missed-=why[WhyNotStanding]+why[WhyNoPosition];   // other rigs (not the local hero) leave by these too: shown, not counted as the hero's
    if(!missed&&apart>12.f&&(!poses||(!tooFar&&farthest<.1f&&applied==poses)))return;   // standing at the room's centre: nothing to say
    char line[420];std::snprintf(line,sizeof line,"Frame room body: last 5 s the body stood under your neck in %u of %u poses "
        "(farthest %.2f eye heights from where the game poses it), %u refused as over 3 eye heights; hero poses without it: "
        "inactive %u, not asked %u, no facing %u, no eye %u, no hands %u, no frame %u, no bind %u; rigs not standing at the hero's spot %u "
        "(the nearest %.2f units from the hero point)",
        applied,poses,farthest,tooFar,why[WhyInactive],why[WhyNotAsked],why[WhyNoFacing],why[WhyNoEye],why[WhyNoHands],why[WhyNoFrame],
        why[WhyNoBind],why[WhyNotStanding]+why[WhyNoPosition],apart<1e8f?apart:-1.f);
    framevr::logging::Write(line);
    {   // the parts: where the posed body's feet went, and what else stands at the hero
        const float feet=g_feetFromEye.exchange(-1),pelvis=g_pelvisFromEye.exchange(-1);
        char parts[1400];int k=std::snprintf(parts,sizeof parts,"Frame room parts: lowest bone %.2f and pelvis %.2f eye heights from under your eyes; ",feet,pelvis);
        AcquireSRWLockExclusive(&g_partsLock);
        k+=std::snprintf(parts+k,sizeof parts-k,"hero bodies posed %d:",g_bodyCount);
        for(int i=0;i<g_bodyCount&&k<int(sizeof parts)-80;++i)k+=std::snprintf(parts+k,sizeof parts-k," [%s]",g_bodies[i].name);
#ifdef D2RVR_DEVELOPER
        k+=std::snprintf(parts+k,sizeof parts-k,"; not posed, standing at the hero:");
        for(int i=0;i<g_partCount&&k<int(sizeof parts)-100;++i)
            k+=std::snprintf(parts+k,sizeof parts-k," [%s, %d bones, %.2f units from the hero's spot, %.2f from under your eyes]",
                             g_parts[i].name,g_parts[i].bones,g_parts[i].atHero,g_parts[i].atEye);
        if(!g_partCount&&k<int(sizeof parts)-8)std::snprintf(parts+k,sizeof parts-k," none");
#else
        if(k<int(sizeof parts)-80)std::snprintf(parts+k,sizeof parts-k,"; what else stands at the hero is sampled in developer builds only");
#endif
        g_partCount=g_bodyCount=0;
        ReleaseSRWLockExclusive(&g_partsLock);
#ifdef D2RVR_DEVELOPER
        g_partsUntil.store(GetTickCount64()+300);   // the next sample: a moment of every skeleton the game poses
#endif
        framevr::logging::Write(parts);
    }
}
#ifdef D2RVR_DEVELOPER
// Form rig frames, for the log: taken before the state sample caught up with the swap;
// left to the game (not standing, another rig taken); grafted without the neck anchor.
std::atomic<unsigned> g_formAhead{0}, g_formUnstanding{0}, g_formOther{0}, g_formLoose{0};
void ReportFormFrames() {
    static std::atomic<uint64_t> nextAt{0};
    static unsigned told = 0;   // the sum last written: only a change is worth a line
    auto before = nextAt.load(); const auto now = GetTickCount64();
    if (now < before || !nextAt.compare_exchange_strong(before, now + 5000)) return;
    const unsigned a = g_formAhead.load(), u = g_formUnstanding.load(), o = g_formOther.load(), l = g_formLoose.load();
    if (a + u + o + l == told) return;
    told = a + u + o + l;
    char line[220];
    std::snprintf(line, sizeof line, "Frame shapeshift body: form rig frames - posed ahead of the state sample %u; left to the game: "
                  "not standing %u, another rig taken %u; grafted without the neck anchor %u", a, u, o, l);
    framevr::logging::Write(line);
}
#endif

SRWLOCK g_heroLock = SRWLOCK_INIT;
// Per SkeletonInstance, keyed with its skeleton too: an instance address the
// game frees and reuses for another model must not keep the old verdict.
// A hero's rig is handed out by pointer and never changed once learned: every pose of his took
// a copy of its eight vectors (the bind matrices among them) before. Null: not the hero.
framevr::AgedCache<std::pair<uintptr_t, uintptr_t>, std::shared_ptr<const Hero>, framevr::PairHash> g_heroes{Remembered, HeroRigsFor, SweepEvery};
std::atomic<uint32_t> g_heroesForgot{0};   // bumped under g_heroLock whenever entries were forgotten: the threads' notes are void then

#if D2RVR_FIRST_PERSON
// The grip: what the hands hold, relative to the hands, taken from the game's
// animation once - while the hero does not attack - and kept for that weapon.
// Taken live, the walk slid the right hand along a staff and turned it, and a
// blow twisted every weapon in the fist.
struct Grip {
    int type = -1;
    bool ok = false;
    uint32_t generation=0;
    Mat attach[2];       // R/L_weapon_attach relative to its wrist, as held (a Warlock's off his fingers: reach::FloatPoint)
    Mat game[2];         // the same as the game's animation had it
    Mat inStaff[2];      // each wrist relative to the staff (the attach bone that holds it)
    // Each palm's middle (wrist to middle knuckle, halfway) in the staff's
    // frame: the shaft runs through both fists, so through these two points.
    float palm[2][3] = {};
    // staffHandAuto: the wrist the weapon hangs on, read from the attach bones' sizes
    // (the game shrinks one that holds nothing - as it does what leaves the hand);
    // -1 when they did not tell.
    int hand = -1;
    float scale[2] = {};
    bool floats = false;    // the main weapon hovers off the fingers, no fist round it: a Warlock's (reach::FloatPoint)
    bool tipDown = false;   // the main weapon's point is on its bone's -Y: a Warlock's dagger (reach::TurnInFist)
};
SRWLOCK g_gripLock = SRWLOCK_INIT;
Grip g_grip;
#endif

SRWLOCK g_inLock = SRWLOCK_INIT;
Input g_in;
// Whether anything is done to the hero's pose at all (Arms), kept beside g_in by Set: every
// skeleton's pose asks, and copied the whole Input under the lock to find out.
bool InputActive(const Input& in) { return !(in.mode == 0 && !in.hideHead && !in.lockUpper && !(in.bodyTurn > 0 && in.haveYaw)); }
std::atomic<bool> g_inActive{InputActive(Input{})};
std::atomic<FreshFn> g_fresh{nullptr};
std::atomic<FreshHandsFn> g_freshHands{nullptr};

// ---- The hero's transform in the renderer's ECS (docs/doll_binding.md, 2026-10-06) ----
// The renderer keeps its world in an entt registry, a global (D2RLoader layout 0x2677170 -
// Renderer's getter 0x9124E0 returns it). Every model is an entity; its SkeletonComponent is
// a shared_ptr to the SkeletonInstance we hook (the pose job 0xEFAA3A reads it, then calls
// ComputeSelfWorldPose), and its TransformComponent (0xD0 bytes) holds three matrices:
//   +0x00 local - what the game sets for the unit before the frame's poses: this frame's
//   +0x40 world - Renderer::UpdateSystems "UpdateTransform" (0xE3A8C0), AFTER WaitForPoseUpdate:
//                 at the left pass's pose still the last frame's
//   +0x80 the world before that,  +0xC0 the parent entity (0xFFFFF in its low 20 bits = none,
//                 then world = local)
// UpdateModelInstanceBounds (0xE38010) copies +0x40 into the model object's +0x260 - the
// "late" copy 0xF3F970 writes. The whole-memory search found these same matrices among its
// 25-40 (the stride-0x40 "early" group = one TransformComponent; 0x650 apart = model objects).
// The registry's pools: a vector at +0 / +8 of 0x28-byte entries, the storage at entry +0x20.
// A storage (0x98 bytes): vtable, sparse pages +0x08/+0x10 (u32[256] each, page = (e >> 8) &
// 0xFFF, slot = e & 0xFF, dense index in the low 20 bits), packed entities +0x20/+0x28 (u32),
// components +0x38 (contiguous - the array moves when it grows, so it is re-read every time).
// A pool sits at its type's sequence number, which entt's type_seq<T>::value() gives - the
// game's own function (0x20B8F0 for TransformComponent, its storage made in 0x2035B0, vtable
// 0x1CE0958; 0x67DE50 for SkeletonComponent, made in 0x66D4F0, vtable 0x1D4A000). The storages
// are taken from there and told afterwards by the vtables they had then. The vtables were the
// key until 2026-10-06, but another build cannot find them by a pattern (every storage<T> is
// made by the same code); type_seq<T> is found next to T's name hash (cleanroom/sigscan).
constexpr uint64_t RVA_ECS_REGISTRY = 0x2677170;
constexpr uint64_t RVA_TYPE_SEQ_TRANSFORM = 0x20B8F0, RVA_TYPE_SEQ_SKELETON = 0x67DE50;
constexpr uint32_t kTransformSize = 0xD0, kSkeletonCompSize = 0x10;

std::atomic<uintptr_t> g_gameBase{0};
std::atomic<bool> g_trackHero{false};      // vrcam wants the hero known even while no pose is changed
std::atomic<uintptr_t> g_heroSelf{0};      // the hero's SkeletonInstance, last posed
std::atomic<uint32_t> g_heroGen{0};        // bumped when it changes (a weapon swap rebuilds his model)
std::atomic<ULONGLONG> g_heroSeen{0};
std::atomic<ULONGLONG> g_heroStoodAt{0};   // when he last stood at the player's own spot (hero_selection.h TrailingHero)

void NoteHero(uintptr_t self) {
    g_heroSeen.store(GetTickCount64());
    if (g_heroSelf.exchange(self) != self) g_heroGen.fetch_add(1);
}

namespace ecs {
SRWLOCK g_lock = SRWLOCK_INIT;
uintptr_t g_xs = 0, g_ss = 0;               // the two storages, found by type index
uintptr_t g_vtX = 0, g_vtS = 0;             // and their vtables then
uintptr_t g_cachedSelf = 0;
uint32_t g_cachedEntity = 0;
ULONGLONG g_lastStorageLook = 0;
std::atomic<const char*> g_why{""};         // why the chain does not read (for vrcam's log)
// g_lock, shared or exclusive. Shared is enough to read the storages and the entities kept
// (g_xs .. g_cachedEntity, g_candidateEntities.Find): only what replaces them needs it exclusive.
struct Locked {
    const bool exclusive;
    explicit Locked(bool exclusively) : exclusive(exclusively) { if (exclusive) AcquireSRWLockExclusive(&g_lock); else AcquireSRWLockShared(&g_lock); }
    ~Locked() { if (exclusive) ReleaseSRWLockExclusive(&g_lock); else ReleaseSRWLockShared(&g_lock); }
    Locked(const Locked&) = delete; Locked& operator=(const Locked&) = delete;
};
#ifdef D2RVR_NATIVE_OPENXR
framevr::AgedCache<uintptr_t,uint32_t> g_candidateEntities{Remembered,RememberedFor,SweepEvery};
#endif

bool IsStorage(uintptr_t st, uintptr_t vtWas) {
    uintptr_t vt = 0;
    return st && vtWas && Get(st, &vt) && vt == vtWas;
}
// A storage's header in one guarded read (steamvr/ecs_storage.h), not a read a field.
using Header = framevr::ecsstorage::Header;
bool Read(void* out, uint64_t at, size_t size) { return at > 0x10000 && SafeCopy(out, (const void*)uintptr_t(at), size); }
bool HeaderOf(uintptr_t st, Header* h) { return framevr::ecsstorage::ReadHeader(st, Read, h); }
bool HeaderOf(uintptr_t st, uintptr_t vtWas, Header* h) { return st && vtWas && HeaderOf(st, h) && h->vtable == vtWas; }   // IsStorage, with the header

bool FindStorages() {
    const uintptr_t reg = d2rsig::Addr(RVA_ECS_REGISTRY);
    const uintptr_t seqX = d2rsig::Addr(RVA_TYPE_SEQ_TRANSFORM), seqS = d2rsig::Addr(RVA_TYPE_SEQ_SKELETON);
    if (!reg || !seqX || !seqS) { g_why = "the renderer's registry is not known in this game build"; return false; }
    uintptr_t b = 0, e = 0;
    if (!Get(reg, &b) || !Get(reg + 8, &e) || e <= b || (e - b) % 0x28 || (e - b) / 0x28 > 4096) { g_why = "the registry's pools do not read"; return false; }
    const size_t n = (e - b) / 0x28;
    // Both types are in use once the hero has been posed, so their numbers are given already.
    const uint32_t ix = (uint32_t)((int (*)())seqX)(), is = (uint32_t)((int (*)())seqS)();
    uintptr_t xs = 0, ss = 0;
    if (ix >= n || is >= n || ix == is || !Get(b + ix * 0x28 + 0x20, &xs) || !Get(b + is * 0x28 + 0x20, &ss) || !xs || !ss) {
        g_why = "no TransformComponent / SkeletonComponent storage in the registry";
        return false;
    }
    uintptr_t vx = 0, vs = 0;
    if (!Get(xs, &vx) || !Get(ss, &vs) || !vx || !vs || vx == vs) { g_why = "the registry's storages do not read"; return false; }
    g_xs = xs; g_ss = ss; g_vtX = vx; g_vtS = vs;
#ifdef D2RVR_NATIVE_OPENXR
    g_candidateEntities.Clear();
#endif
    return true;
}

// The dense index of entity e in storage st, checked against the packed list.
bool Dense(const Header& h, uint32_t e, uint32_t* idx) { return framevr::ecsstorage::DenseIndex(h, e, Read, idx); }
bool Dense(uintptr_t st, uint32_t e, uint32_t* idx) {
    Header h;
    return HeaderOf(st, &h) && Dense(h, e, idx);
}

bool SkeletonOf(const Header& s, uint32_t e, uintptr_t* self) {
    uint32_t i = 0;
    return Dense(s, e, &i) && s.components && Get(uintptr_t(s.components) + (uintptr_t)i * kSkeletonCompSize, self);
}
bool SkeletonOf(uint32_t e, uintptr_t* self) {
    Header s;
    return HeaderOf(g_ss, &s) && SkeletonOf(s, e, self);
}

// The entity whose SkeletonComponent holds `self`: one pass over the storage (only for a new instance).
bool EntityOf(uintptr_t self, uint32_t* e) {
    uintptr_t pb = 0, pe = 0, cb = 0;
    if (!Get(g_ss + 0x20, &pb) || !Get(g_ss + 0x28, &pe) || pe <= pb || !Get(g_ss + 0x38, &cb) || !cb) return false;
    const size_t n = (pe - pb) / 4;
    if (n > 200000) return false;
    std::vector<uint64_t> comps(n * (kSkeletonCompSize / 8));
    std::vector<uint32_t> packed(n);
    if (!SafeCopy(comps.data(), (const void*)cb, n * kSkeletonCompSize) || !SafeCopy(packed.data(), (const void*)pb, n * 4)) return false;
    for (size_t i = 0; i < n; ++i)
        if (comps[i * (kSkeletonCompSize / 8)] == self) { *e = packed[i]; return true; }
    return false;
}
#ifdef D2RVR_NATIVE_OPENXR

// Where a skeleton instance's entity stands. place, local: its transform as HeroTransform gives
// the hero's (the component, the entity, its parent) and the component's local matrix - all in
// the one block read here, for a pose Arms then takes as the hero's (HeroOf).
// Under the shared lock while the storages are the ones known and the instance's entity is
// remembered - every pose of the hero after his first; exclusively only to find them again.
bool CandidatePosition(uintptr_t self,float position[3],HeroXform* place=nullptr,float* local=nullptr) {
    for(const bool exclusively:{false,true}) {
        Locked locked(exclusively);
        Header x,s;
        if(!HeaderOf(g_xs,g_vtX,&x)||!HeaderOf(g_ss,g_vtS,&s)) {
            if(!exclusively)continue;
            const auto now=GetTickCount64();
            if(now-g_lastStorageLook<500)return false;
            g_lastStorageLook=now;if(!FindStorages()||!HeaderOf(g_xs,&x)||!HeaderOf(g_ss,&s))return false;
        }
        const auto met=GetTickCount64();
        const uint32_t* kept=std::as_const(g_candidateEntities).Find(self,met);uintptr_t held=0;uint32_t entity=0;
        if(kept&&SkeletonOf(s,*kept,&held)&&held==self)entity=*kept;
        else {
            if(!exclusively)continue;
            SKELETON_IDENTIFYING;
            if(!EntityOf(self,&entity))return false;
            framevr::CacheSweep swept;
            g_candidateEntities.Put(self,entity,met,&swept);
            hookstats::Forgot(hookstats::HeroEntities,swept,met);
        }
        uint32_t index=0;float t[kTransformSize/4];
        if(!Dense(x,entity,&index)||!x.components)return false;
        const auto at=uintptr_t(x.components)+uintptr_t(index)*kTransformSize;
        if(!Read(t,at,sizeof t))return false;   // the whole component: its parent (+0xC0) and both matrices
        uint32_t parentEntity=0xFFFFFFFFu;memcpy(&parentEntity,t+48,4);
        // Child transforms have their composed placement in +0x40.
        memcpy(position,t+((parentEntity&0xFFFFF)==0xFFFFF?0:16)+12,3*sizeof(float));
        if(place){place->self=self;place->entity=entity;place->comp=at;place->parent=parentEntity;}
        if(local)memcpy(local,t,16*sizeof(float));
        return true;
    }
    return false;

}
// A model's placement this frame (model to world): its TransformComponent's
// local matrix, or the composed one under a parent. No search; another
// thread looks the storages up again when they move.
// hint: where the entity was found last time. Three guarded reads while it is still there (the
// header, the packed list's entry, the component), five when it is looked up afresh.
bool Placement(uint32_t entity,float out[16],framevr::ecsstorage::DenseHint& hint) {
    AcquireSRWLockShared(&g_lock);
    struct Unlock {~Unlock(){ReleaseSRWLockShared(&g_lock);}} unlock;
    uint32_t index=0;float t[kTransformSize/4];Header x;
    if(!HeaderOf(g_xs,g_vtX,&x)||!framevr::ecsstorage::DenseIndex(x,entity,Read,&index,hint)||!x.components||
       !SafeCopy(t,reinterpret_cast<const void*>(uintptr_t(x.components)+uintptr_t(index)*kTransformSize),sizeof t))return false;
    uint32_t parent=0;memcpy(&parent,t+48,4);
    memcpy(out,t+((parent&0xFFFFF)==0xFFFFF?0:16),16*sizeof(float));
    for(int i=0;i<16;++i)if(!std::isfinite(out[i]))return false;
    return true;
}
// The entity whose SkeletonComponent holds self: kept while it still does,
// else looked up (one pass over the storage). Shared lock only.
bool Owner(uintptr_t self,uint32_t known,uint32_t* entity) {
    AcquireSRWLockShared(&g_lock);
    struct Unlock {~Unlock(){ReleaseSRWLockShared(&g_lock);}} unlock;
    Header s;
    if(!IsStorage(g_xs,g_vtX)||!HeaderOf(g_ss,g_vtS,&s))return false;
    uintptr_t held=0;
    if(known&&SkeletonOf(s,known,&held)&&held==self){*entity=known;return true;}
    return EntityOf(self,entity);
}
#endif
}  // namespace ecs
#ifdef D2RVR_NATIVE_OPENXR
// The entity's placement, read once a pose call. Look-at and bodies each read it before, some
// microseconds apart; the hook writes no transform, so the second read gave what the first did.
bool PlacementOf(Posed& p,uint32_t entity,float out[16]) {
    if(!p.placed||p.placedEntity!=entity) {
        framevr::ecsstorage::DenseHint none;   // an instance with no note is looked up afresh
        p.placedEntity=entity;p.placed=ecs::Placement(entity,p.placement,p.note?p.note->placedAt:none)?1:-1;
    }
    if(p.placed<0)return false;
    memcpy(out,p.placement,sizeof p.placement);
    return true;
}

// ---- What each skeleton instance is, and what look-at and bodies are set to ----
// Both ask the same of every pose (a monster or a townsperson? which entity? which model?). Each
// kept its own answer under its own lock and read the model's path for itself, every 500 and
// every 250 ms. One entry an instance now, under one lock with the two features' settings: a
// pose call takes all of it in one shared look (Shared), and the path is read once for both -
// and not again while the instance's name object, model and skeleton are the ones it was read
// with (Recheck). The entity is still checked as often as before.
namespace known {
namespace limbs = framevr::limbs;
constexpr ULONGLONG OtherRecheck = 2000;   // ms between checks of an instance that is no body
constexpr size_t MaxKnown = 4096;
SRWLOCK g_lock = SRWLOCK_INIT;
bool g_headsOn = false, g_bodiesOn = false;          // SetLookAt, SetLimbs
float g_eye[3] = {}, g_headsUpm = 0, g_centre[3] = {}, g_bodiesUpm = 0, g_radius = 3.0f;
framevr::AgedCache<uintptr_t, KnownBody> g_known{MaxKnown, RememberedFor, SweepEvery};

uint64_t PathKey(const std::string& path) {
    uint64_t h = 1469598103934665603ull;
    for (const unsigned char c : path) { h ^= c; h *= 1099511628211ull; }
    return h;
}
// The settings, and the instance's entry if it has one: once a pose call, for look-at and bodies both.
void Shared(Posed& p, ULONGLONG now) {
    if (p.shared) return;
    p.shared = 1;
    AcquireSRWLockShared(&g_lock);
    p.headsOn = g_headsOn; p.bodiesOn = g_bodiesOn;
    memcpy(p.eye, g_eye, sizeof p.eye); p.headsUpm = g_headsUpm;
    memcpy(p.centre, g_centre, sizeof p.centre); p.bodiesUpm = g_bodiesUpm; p.radius = g_radius;
    if (p.headsOn || p.bodiesOn || framevr::corpsebodies::Shared().Wanted()) if (const KnownBody* found = std::as_const(g_known).Find(p.self, now)) { p.body = *found; p.known = true; }
    ReleaseSRWLockShared(&g_lock);
}
// Found beyond `use`'s reach: not looked at again by it for `wait` ms.
void Far(const Posed& p, KnownUse use, ULONGLONG now, ULONGLONG wait) {
    AcquireSRWLockExclusive(&g_lock);
    if (KnownBody* found = g_known.Find(p.self, now); found && found->entity == p.body.entity) found->farUntil[use] = now + wait;
    ReleaseSRWLockExclusive(&g_lock);
}
// What the instance is, checked when it is not known or was last checked `every` ms ago (a
// body; OtherRecheck for what is none): the entity that holds it, and its model's path - read
// only when the instance's name object, model or skeleton is not the one the path was read
// with (an instance's memory can be another model's later, and that changes them). An instance
// whose identity does not read is checked by its path every time, as before.
// True when its entity is another than before: a placement read for that one is void.
bool Recheck(Posed& p, ULONGLONG now, ULONGLONG every) {
    const KnownBody& k = p.body;   // all zero when not known
    if (p.known && now - k.at < (k.kind == limbs::Kind::None ? OtherRecheck : every)) return false;
    SKELETON_IDENTIFYING;
    KnownBody next; next.at = now;
    const bool read = Identify(p);
    if (read && p.known && k.nameObject && k.nameObject == p.nameObject && k.modelObject == p.model && k.skeleton == p.skeleton) {
        next.pathKind = k.pathKind; next.form = k.form; next.model = k.model;
        next.nameObject = k.nameObject; next.modelObject = k.modelObject; next.skeleton = k.skeleton;
    } else {
        uintptr_t nameObject = read ? p.nameObject : 0, namePointer = 0;
        if ((read || Get(p.self, &nameObject)) && Get(nameObject + 8, &namePointer)) {
            const std::string path = Str(namePointer);
            next.pathKind = limbs::KindOf(path);
            next.form = framevr::shapeshift::FromModel(path) != 0;
            next.model = PathKey(path);
            if (read) { next.nameObject = p.nameObject; next.modelObject = p.model; next.skeleton = p.skeleton; }
        }
    }
    next.kind = next.pathKind;
    if (next.kind != limbs::Kind::None && !ecs::Owner(p.self, p.known ? k.entity : 0, &next.entity)) next.kind = limbs::Kind::None;
    const bool moved = next.entity != k.entity;
    // Each use's "far until" outlives the other's check, as it did in a cache of its own.
    if (p.known) for (int use = 0; use < KnownUses; ++use) next.farUntil[use] = k.farUntil[use];
    p.body = next; p.known = true;
    framevr::CacheSweep swept;
    AcquireSRWLockExclusive(&g_lock);
    g_known.Put(p.self, next, now, &swept);
    ReleaseSRWLockExclusive(&g_lock);
    hookstats::Forgot(hookstats::BodyKinds, swept, now);
    return moved;
}
}  // namespace known

// The hero's transform for a pose's helpers: what HeroTransform gives them - the instance the
// hook last took for the hero, when that is this pose's - without its look-up (thirteen guarded
// reads under the registry's lock, four to six times a hero pose before). Arms resolved it for
// this very instance before it took the pose for the hero's (ecs::CandidatePosition: the same
// entity, component and parent, checked the same way, in a look-up Arms makes anyway).
// local: the component's local matrix, which each helper read for itself: the game sets it before
// the frame's poses and the hook writes no transform, so each read of it in one pose call gave
// the same sixteen floats.
// A pose Arms did not take for the hero's this call asks HeroTransform, as before.
bool HeroOf(Posed& p, HeroXform* hx, Mat* local = nullptr) {
    if (p.heroPlaced > 0) {
        if (g_heroSelf.load() != p.self) return false;   // another instance was taken for the hero meanwhile
        *hx = p.hero;
        if (local) memcpy(local->m, p.heroLocal, sizeof local->m);
        return true;
    }
    if (p.heroPlaced < 0 || !HeroTransform(hx) || hx->self != p.self) return false;
    return !local || SafeCopy(local->m, reinterpret_cast<const void*>(hx->comp), sizeof local->m);
}
#endif

bool Learn(uintptr_t self, Hero* h) {
    uintptr_t modelInst = 0, skel = 0, nameObj = 0, nameP = 0;
    if (!Get(self + 0x08, &modelInst) || !Get(modelInst + 0x08, &skel)) return false;
    Get(self, &nameObj); Get(nameObj + 8, &nameP);
    const std::string model = Str(nameP);
    const size_t at = model.find("/character/player/");
    // A druid's shapeshift form is drawn with an enemy model (F10, 2026-10-21). Its rig is
    // learned here; Arms takes it as the hero only while the player is in that form.
    const int form = framevr::shapeshift::FromModel(model);
    if (at == std::string::npos && !form) return false;
    h->form = form;
    h->cls = form ? 5 : -1;
    if (!form)
        for (int c = 0; c < 8; ++c)
            if (model.compare(at + 18, strlen(kHeroClasses[c]) + 1, std::string(kHeroClasses[c]) + "/") == 0) h->cls = c;
    int32_t count = 0; uintptr_t bones = 0;
    if (!Get(skel + 8, &count) || !Get(skel + 0xC, &bones) || count <= 0 || count > 1024) return false;
    h->skel = skel; h->count = count; h->parent.assign(count, -1); h->inHead.assign(count, 0); h->upper.assign(count, 0);
    std::vector<char> neckNamed(count, 0);
    std::vector<std::string> names(count);
    struct KeepNames { uintptr_t skel; std::vector<std::string>* v; ~KeepNames() {
        AcquireSRWLockExclusive(&g_namesLock); if (g_boneNames.size() > 256) g_boneNames.clear(); g_boneNames[skel] = *v; ReleaseSRWLockExclusive(&g_namesLock); } } keep{skel, &names};
    for (int i = 0; i < count; ++i) {
        uintptr_t nm = 0; int32_t p = -1;
        Get(bones + i * 0xA4, &nm); Get(bones + i * 0xA4 + 8, &p);
        h->parent[i] = p;
        const std::string n = Str(nm);
        names[i] = n;
        // Three rigs among the heroes (F10 dumps, 2026-10-03):
        //   paladin, amazon     R_upr_arm_bind_jnt ... head_bind_jnt, spine_01_bind_jnt,
        //                       fingers R_ind/mid/pnk_finger_01_bind_jnt
        //   sorceress           R_UpperArm, R_ForeArm, R_Wrist, head, spine_01,
        //                       fingers R_finger_A..D_A: A the index (nearest the
        //                       thumb, the knuckles run A-B-C-D), B middle, D little
        //   assassin            shoulder_R_JNT, elbow_R_JNT, wrist_R_JNT, head_M_JNT,
        //                       spine_01_M_JNT, hand_index/middle/pinky_01_R_JNT
        // The first bone with a matching name wins: the assassin also has a leaf
        // called "head" under head_M_JNT, and taking that one would hide nothing.
        // A hero whose rig matches none is skipped - no hidden head, no held body.
        struct Alias { int* slot; const char* names[3]; };
        const Alias kAliases[] = {
            {&h->upr[0], {"R_upr_arm_bind_jnt", "R_UpperArm", "shoulder_R_JNT"}},
            {&h->upr[1], {"L_upr_arm_bind_jnt", "L_UpperArm", "shoulder_L_JNT"}},
            {&h->lwr[0], {"R_lwr_arm_bind_jnt", "R_ForeArm", "elbow_R_JNT"}},
            {&h->lwr[1], {"L_lwr_arm_bind_jnt", "L_ForeArm", "elbow_L_JNT"}},
            {&h->hand[0], {"R_hand_bind_jnt", "R_Wrist", "wrist_R_JNT"}},
            {&h->hand[1], {"L_hand_bind_jnt", "L_Wrist", "wrist_L_JNT"}},
            {&h->ind[0], {"R_ind_finger_01_bind_jnt", "R_finger_A_A", "hand_index_01_R_JNT"}},
            {&h->ind[1], {"L_ind_finger_01_bind_jnt", "L_finger_A_A", "hand_index_01_L_JNT"}},
            {&h->mid[0], {"R_mid_finger_01_bind_jnt", "R_finger_B_A", "hand_middle_01_R_JNT"}},
            {&h->mid[1], {"L_mid_finger_01_bind_jnt", "L_finger_B_A", "hand_middle_01_L_JNT"}},
            {&h->pnk[0], {"R_pnk_finger_01_bind_jnt", "R_finger_D_A", "hand_pinky_01_R_JNT"}},
            {&h->pnk[1], {"L_pnk_finger_01_bind_jnt", "L_finger_D_A", "hand_pinky_01_L_JNT"}},
            {&h->head, {"head_bind_jnt", "head_M_JNT", "head"}},
            {&h->spine, {"spine_01_bind_jnt", "spine_01", "spine_01_M_JNT"}},
            {&h->weapon[0], {"R_weapon_attach", "R_weapon_attach", "R_weapon_attach"}},
            {&h->weapon[1], {"L_weapon_attach", "L_weapon_attach", "L_weapon_attach"}},
            {&h->twoHand, {"two_hand_weapon_attach", "two_hand_weapon_attach", "two_hand_weapon_attach"}},
            {&h->shieldAttach, {"shield_attach", "shield_attach", "shield_attach"}},
        };
        // The shapeshift forms (F10, 2026-10-21): werewolf, werebear. Sorceress-style names, the
        // bear's with an R_Arm_ prefix; their own spine and head names; no weapon or shield bones.
        const Alias kFormAliases[] = {
            {&h->upr[0], {"R_UpperArm", "R_Arm_UpperArm", "R_Arm_UpperArm"}},
            {&h->upr[1], {"L_UpperArm", "L_Arm_UpperArm", "L_Arm_UpperArm"}},
            {&h->lwr[0], {"R_ForeArm", "R_Arm_ForeArm", "R_Arm_ForeArm"}},
            {&h->lwr[1], {"L_ForeArm", "L_Arm_ForeArm", "L_Arm_ForeArm"}},
            {&h->hand[0], {"R_Wrist", "R_Arm_Wrist", "R_Arm_Wrist"}},
            {&h->hand[1], {"L_Wrist", "L_Arm_Wrist", "L_Arm_Wrist"}},
            {&h->ind[0], {"R_finger_A_A", "R_Arm_finger_A_A", "R_Arm_finger_A_A"}},
            {&h->ind[1], {"L_finger_A_A", "L_Arm_finger_A_A", "L_Arm_finger_A_A"}},
            {&h->mid[0], {"R_finger_B_A", "R_Arm_finger_B_A", "R_Arm_finger_B_A"}},
            {&h->mid[1], {"L_finger_B_A", "L_Arm_finger_B_A", "L_Arm_finger_B_A"}},
            {&h->pnk[0], {"R_finger_D_A", "R_Arm_finger_D_A", "R_Arm_finger_D_A"}},
            {&h->pnk[1], {"L_finger_D_A", "L_Arm_finger_D_A", "L_Arm_finger_D_A"}},
            {&h->head, {"C_NeckHead_head", "head", "head"}},
            {&h->spine, {"C_spine1", "C_Spine_spine1", "C_Spine_spine1"}},
        };
        const Alias* table = form ? kFormAliases : kAliases;
        const size_t tableSize = form ? std::size(kFormAliases) : std::size(kAliases);
        for (size_t t = 0; t < tableSize; ++t) {
            const Alias& a = table[t];
            if (*a.slot >= 0) continue;
            if (n == a.names[0] || n == a.names[1] || n == a.names[2]) { *a.slot = i; break; }
        }
        {   // the eyeballs: R_eye_bind_jnt, R_eye, eye_L_JNT... - not lids, brows or lashes
            std::string lo = n;
            for (char& ch : lo) ch = (char)tolower((unsigned char)ch);
            neckNamed[i] = lo.find("neck") != std::string::npos && lo.find("necklace") == std::string::npos;
            if (lo.find("eye") != std::string::npos && lo.find("lid") == std::string::npos &&
                lo.find("brow") == std::string::npos && lo.find("lash") == std::string::npos) {
                if (h->eyes[0] < 0) h->eyes[0] = i; else if (h->eyes[1] < 0) h->eyes[1] = i;
            }
        }
        if (h->head >= 0 && (i == h->head || (p >= 0 && h->inHead[p]))) h->inHead[i] = 1;
        if (h->spine >= 0 && (i == h->spine || (p >= 0 && h->upper[p]))) h->upper[i] = 1;
    }
    const bool arms = h->upr[0] > 0 && h->lwr[0] > 0 && h->hand[0] > 0 && h->upr[1] > 0 && h->lwr[1] > 0 && h->hand[1] > 0;
    if (!arms) return false;

    // The neck: from the head down through the bones named neck (neck_bind_jnt,
    // C_Neck_neck1..3, neck_main_00_M_JNT) to the lowest one. Hidden with the
    // head: a camera right at the eyes otherwise looks down onto its stump.
    h->inNeck.assign(count, 0);
    if (h->head >= 0) {
        for (int b = h->parent[h->head]; b >= 0 && neckNamed[b]; b = h->parent[b]) h->neck = b;
        const int root = h->neck >= 0 ? h->neck : h->head;
        for (int i = 0; i < count; ++i) {
            const int p = h->parent[i];
            if (i == root || (p >= 0 && h->inNeck[p])) h->inNeck[i] = 1;
        }
    }

    // Fingers: each child of a wrist except the weapon attach and the _END
    // marker, followed out while a bone has exactly one child. Thumbs are
    // tmb (paladin rig) or thumb (the other two).
    for (int side = 0; side < 2; ++side) {
        auto lower = [&](int b) { std::string lo = names[b]; for (char& ch : lo) ch = (char)tolower((unsigned char)ch); return lo; };
        auto children = [&](int b) { std::vector<int> k; for (int i = 0; i < count; ++i) if (h->parent[i] == b) k.push_back(i); return k; };
        for (const int root : children(h->hand[side])) {
            const std::string lo = lower(root);
            if (lo.find("weapon") != std::string::npos || lo.find("_end") != std::string::npos) continue;
            Hero::Finger f;
            f.thumb = lo.find("tmb") != std::string::npos || lo.find("thumb") != std::string::npos;
            f.firstBend = lo.find("metacarpal") != std::string::npos ? 1 : 0;
            for (int b = root;;) {
                f.bones.push_back(b);
                const std::vector<int> k = children(b);
                if (k.size() != 1) break;
                b = k[0];
            }
            if ((int)f.bones.size() > f.firstBend + 1) h->fingers[side].push_back(f);
            if (root == h->mid[side]) h->knuckle[side] = f.bones[size_t(skel::reach::Knuckle(int(f.bones.size())))];
        }
    }

    h->inHand.assign(count, 0);
    for (int i = 0; i < count; ++i) {
        const int p = h->parent[i];
        if (p >= 0 && (p == h->hand[0] || p == h->hand[1] || h->inHand[p])) h->inHand[i] = 1;
    }
    // Bind pose, checked against the posed head: same height give or take a
    // crouch, every matrix finite with unit-ish axes. Anything else and the
    // lock stays off rather than throwing the body somewhere.
    h->bind.resize(count);
    bool ok = h->head >= 0 && h->spine >= 0;
    for (int i = 0; i < count && ok; ++i) {
        Mat inv{};
        ok = SafeCopy(inv.m, (const void*)(bones + i * 0xA4 + 0x50), 64);
        for (float f : inv.m) ok = ok && std::isfinite(f);
        if (!ok) break;
        h->bind[i] = InvAffine(inv);
        for (int r = 0; r < 3 && ok; ++r) {
            const float l = Len({h->bind[i].m[r*4], h->bind[i].m[r*4+1], h->bind[i].m[r*4+2]});
            ok = l > 0.5f && l < 2.0f;
        }
    }
    uintptr_t world = 0, mats = 0; float headNow[16] = {};
    // A form's idle hunches far from its rest pose (the werewolf's head 5.25 up as drawn).
    if (ok && Get(self + 0x20, &world) && Get(world + 4, &mats) && SafeCopy(headNow, (const void*)(mats + h->head * 64), 64))
        ok = fabsf(h->bind[h->head].m[13] - headNow[13]) < (form ? 4.0f : 1.5f) && h->bind[h->head].m[13] > 2.0f;
    else ok = false;
    h->bindOk = ok;
    if (!form) g_lockState.store(ok ? 1 : -1);   // a monster on a form's rig must not touch the hero's state
    if (ok && !form) h->mirror = handswap::LearnMirror(names, h->parent, h->bind, h->inHand, h->upr, h->lwr, h->hand, h->weapon);

    // Standing heights from the bind pose (the animation's would bob with the
    // stride). Eyes 5.65 (sorceress) .. 7.04 (druid) in the F10 dumps; a rig
    // without eyeballs gets them a quarter unit above the head joint, which is
    // how far they sit in the rigs that have both.
    h->pelvis = h->spine >= 0 ? h->parent[h->spine] : -1;
    if (ok) {
        float sum = 0.0f; int k = 0;
        for (int e : h->eyes) if (e >= 0) { sum += h->bind[e].m[13]; ++k; }
        h->eyeY = k ? sum / k : h->bind[h->head].m[13] + 0.25f;
        h->eyeBind = Pos(h->bind[h->head]); h->eyeBind.y = h->eyeY;
        if(k) {
            h->eyeBind = {};
            for(int e:h->eyes)if(e>=0) {
                const V3 p=Pos(h->bind[e]);
                h->eyeBind.x+=p.x/k;h->eyeBind.y+=p.y/k;h->eyeBind.z+=p.z/k;
            }
        }
        if (h->pelvis >= 0) h->pelvisY = h->bind[h->pelvis].m[13];
        // A form: its torso tipped upright about the spine root (the lateral axis only), and
        // its eye height taken as a person's for where its shoulders then stand.
        if (form) {
            const V3 p = Pos(h->bind[h->spine]);
            const V3 a = Pos(h->bind[h->upr[0]]), b = Pos(h->bind[h->upr[1]]);
            const V3 mid = {(a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f, (a.z + b.z) * 0.5f};
            // about the model's lateral (x) axis only, v' = v * upright: (0, y, z) onto (0, |yz|, 0)
            const float tilt = std::hypot(mid.y - p.y, mid.z - p.z) > 0.1f ? atan2f(-(mid.z - p.z), mid.y - p.y) : 0.0f;
            h->upright = Mat{{1,0,0,0, 0,cosf(tilt),sinf(tilt),0, 0,-sinf(tilt),cosf(tilt),0, 0,0,0,1}};
            h->shoulderUp = framevr::shapeshift::UprightShoulders(p.y, p.z, mid.y, mid.z);
            h->eyeY = framevr::shapeshift::RigEye(h->shoulderUp);
        }
        if (!(h->eyeY > 3.0f && h->eyeY < 12.0f)) h->eyeY = 0.0f;   // not a standing body: no height from it
        // Resolve by the rig's hierarchy/geometry, not the hero class. Ignore
        // toe/end/helper bones and require a descending, plausible leg chain.
        for(int foot=0;foot<count;++foot) {
            std::string name=names[foot];for(char& c:name)c=(char)tolower((unsigned char)c);
            if((name.find("foot")==std::string::npos&&name.find("ankle")==std::string::npos)||
                name.find("end")!=std::string::npos||name.find("toe")!=std::string::npos||h->upper[foot])continue;
            const int knee=h->parent[foot],hip=knee>=0?h->parent[knee]:-1;
            if(hip<0||hip==h->pelvis||h->pelvis<0)continue;
            int ancestor=hip;while(ancestor>=0&&ancestor!=h->pelvis)ancestor=h->parent[ancestor];
            if(ancestor!=h->pelvis)continue;
            const V3 a=Pos(h->bind[hip]),b=Pos(h->bind[knee]),c=Pos(h->bind[foot]);
            if(a.y-b.y<.1f||b.y-c.y<.1f||c.y>h->pelvisY*.5f)continue;
            const int side=c.x<0?0:1;
            if(h->leg[side][2]<0){h->leg[side][0]=hip;h->leg[side][1]=knee;h->leg[side][2]=foot;}
        }
    }
#ifdef D2RVR_NATIVE_OPENXR
    if (form) {   // once per form skeleton: what the graft is built from
        static std::atomic<uintptr_t> told[2];
        if (told[form - 1].exchange(skel) != skel) {
            const float leanDeg = h->bindOk ? acosf(std::clamp(h->upright.m[5], -1.0f, 1.0f)) * 57.2958f : 0.0f;
            char line[300];
            snprintf(line, sizeof line, "Frame shapeshift body: %s rig bones=%d bind=%d head bind=%.2f drawn=%.2f spine lean=%.0f deg "
                     "upright shoulders=%.2f rig eye=%.2f legs=%d,%d fingers=%d,%d",
                     framevr::shapeshift::Name(form), count, int(h->bindOk), h->head >= 0 ? h->bind[h->head].m[13] : 0.0f, headNow[13],
                     leanDeg, h->shoulderUp, h->eyeY, h->leg[0][2], h->leg[1][2], int(h->fingers[0].size()), int(h->fingers[1].size()));
            framevr::logging::Write(line);
        }
    }
#endif
    return true;
}

// Re-derive every bone after `from` that descends from a bone in `turned`
// (flags per bone), keeping each local transform from the animation's pose.
void Propagate(const Hero& h, const std::vector<Mat>& oldW, std::vector<Mat>& newW, std::vector<char>& turned, int from) {
    for (int i = from + 1; i < h.count; ++i) {
        const int p = h.parent[i];
        if (p < 0 || !turned[p]) continue;
        newW[i] = Mul(Mul(oldW[i], InvAffine(oldW[p])), newW[p]);
        turned[i] = 1;
    }
}

V3 Add(V3 a, V3 b) { return {a.x+b.x, a.y+b.y, a.z+b.z}; }
V3 Scale(V3 a, float k) { return {a.x*k, a.y*k, a.z*k}; }
// A point through a row-vector matrix.
V3 Through(const Mat& m, V3 v) {
    return {v.x * m.m[0] + v.y * m.m[4] + v.z * m.m[8] + m.m[12],
            v.x * m.m[1] + v.y * m.m[5] + v.z * m.m[9] + m.m[13],
            v.x * m.m[2] + v.y * m.m[6] + v.z * m.m[10] + m.m[14]};
}

// Two-bone IK: shoulder S, lengths L1 L2, target T (pulled into reach), pole hint.
#if D2RVR_FIRST_PERSON
V3 Elbow(V3 S, float L1, float L2, V3& T, V3 pole) {
    V3 st = Sub(T, S);
    float d = Len(st);
    const float maxD = (L1 + L2) * 0.999f, minD = fabsf(L1 - L2) * 1.001f + 1e-4f;
    if (d > maxD) { T = Add(S, Scale(st, maxD / d)); st = Sub(T, S); d = maxD; }
    if (d < minD) { T = Add(S, Scale(Norm(st), minD)); st = Sub(T, S); d = minD; }
    const V3 dir = Scale(st, 1.0f / d);
    const float a = (L1 * L1 - L2 * L2 + d * d) / (2 * d);
    const float hgt = sqrtf(std::max(0.0f, L1 * L1 - a * a));
    const V3 p = Norm(Sub(pole, Scale(dir, Dot(pole, dir))));
    return Add(Add(S, Scale(dir, a)), Scale(p, hgt));
}

// Aims bone u at elbow E and bone l at target T, re-deriving both subtrees.
void AimChain(const Hero& h, int u, int l, int k, V3 E, V3 T, const std::vector<Mat>& oldW, std::vector<Mat>& newW) {
    const int n = h.count;
    TurnAboutSelf(newW[u], RotBetween(Sub(Pos(newW[l]), Pos(newW[u])), Sub(E, Pos(newW[u]))));
    std::vector<char> fromU(n, 0); fromU[u] = 1;
    Propagate(h, oldW, newW, fromU, u);
    TurnAboutSelf(newW[l], RotBetween(Sub(Pos(newW[k]), Pos(newW[l])), Sub(T, Pos(newW[l]))));
    std::vector<char> fromL(n, 0); fromL[l] = 1;
    Propagate(h, oldW, newW, fromL, l);
}

// Quaternions, x y z w (the wrist's own maths, with the turns it is made of, is in held_pose.h).
struct Q4 { float x, y, z, w; };
// Remote players' head pose (PoseRemoteUpper, #519) still composes its pitch and roll with these. main dropped
// them with the left-handed grips' rework (30b10542); they are restored here exactly as they were in v0.3.33.
Q4 QMul(Q4 a, Q4 b) {
    return {a.w*b.x + a.x*b.w + a.y*b.z - a.z*b.y,
            a.w*b.y - a.x*b.z + a.y*b.w + a.z*b.x,
            a.w*b.z + a.x*b.y - a.y*b.x + a.z*b.w,
            a.w*b.w - a.x*b.x - a.y*b.y - a.z*b.z};
}
Q4 QAxis(float ax, float ay, float az, float deg) {
    const float h = deg * 0.00872664626f, s = sinf(h);
    return {ax * s, ay * s, az * s, cosf(h)};
}
V3 QRot(Q4 q, V3 v) {   // q v q*
    const V3 u = {q.x, q.y, q.z};
    const V3 t = Scale(Cross(u, v), 2.0f);
    return Add(Add(v, Scale(t, q.w)), Cross(u, t));
}

// A direction in the head's turn-only frame (x right, y up, z back) -> model
// space (its right is -x, ahead is +z), turned so "ahead of me" is where the
// camera looks: by the camera's yaw in model space (yaw = atan2(x, z)).
V3 ToModel(const float* v, float c, float s) {
    const V3 m = {-v[0], v[1], -v[2]};
    return {m.x * c + m.z * s, m.y, -m.x * s + m.z * c};
}

// v' = v * R for the 3x3 part only.
V3 RotOnly(V3 v, const Mat& R) {
    return {v.x*R.m[0] + v.y*R.m[4] + v.z*R.m[8], v.x*R.m[1] + v.y*R.m[5] + v.z*R.m[9], v.x*R.m[2] + v.y*R.m[6] + v.z*R.m[10]};
}

// The hand turned like the controller. The bone's own axes are unknown (and
// mirrored on one side), so they are read off the knuckles: wrist -> middle
// knuckle is where the hand points, pinky -> index knuckle runs along the fist.
// Held in a fist, that line is the grip's -Z (pinky to thumb side). The grip's
// +X goes into the right palm / out of the left one, both to the right in a
// natural hold, so Y = Z x X makes the pointing -Y: a vertical fist punching
// forward has -Z up, X right, Y back. (+Y turned the hand round the hilt by
// 180 degrees, knuckles at the face.) Children keep their local offsets, so the two
// directions are fixed in the hand bone's frame whatever the animation does.
// palm: wrist -> the palm's middle (half way to the middle knuckle, hand_reach.h) once the hand is turned, model units:
// the controller's grip point is there, the wrist bone that far behind it.
struct Wrist { bool ok = false; V3 pLocal, kLocal; float det = 1.0f; V3 point, along; float reach = 0.0f; V3 palm{}; };

Wrist PlanWrist(const Hero& h, int side, const std::vector<Mat>& w, const Input& in, float c, float s) {
    Wrist r;
    const int k = h.hand[side], i = h.ind[side], m = h.mid[side], p = h.pnk[side];
    if (!in.wrist || i < 0 || m < 0 || p < 0) return r;
    const Mat inv = InvAffine(w[k]);
    const V3 point = Sub(Pos(w[m]), Pos(w[k])), along = Sub(Pos(w[i]), Pos(w[p]));
    if (Len(point) < 1e-4f || Len(along) < 1e-4f) return r;
    r.pLocal = Norm(RotOnly(point, inv));
    r.kLocal = Norm(RotOnly(along, inv));
    r.reach = Len(point);
    const float* q = w[k].m;
    r.det = q[0]*(q[5]*q[10] - q[6]*q[9]) - q[1]*(q[4]*q[10] - q[6]*q[8]) + q[2]*(q[4]*q[9] - q[5]*q[8]) < 0 ? -1.0f : 1.0f;
    // the controller, plus the ini offsets in its own axes (yaw and roll mirror on the left): held_pose.h
    held::V aimPoint, aimAlong;
    if (!held::Aim(in.rot[side], in.wristDeg, side, c, s, aimPoint, aimAlong)) return r;
    r.point = {aimPoint.x, aimPoint.y, aimPoint.z};
    r.along = {aimAlong.x, aimAlong.y, aimAlong.z};
    {   // the palm's middle, in the bone's frame at unit axes, carried as Turn will turn the hand
        const int kn = h.knuckle[side] >= 0 ? h.knuckle[side] : m;
        const float axes = (Len({q[0], q[1], q[2]}) + Len({q[4], q[5], q[6]}) + Len({q[8], q[9], q[10]})) / 3.0f;
        const V3 palmLocal = Scale(RotOnly(Scale(Sub(Pos(w[kn]), Pos(w[k])), 0.5f), inv), axes);
        const held::V palm = skel::reach::Palm({r.pLocal.x, r.pLocal.y, r.pLocal.z}, {r.kLocal.x, r.kLocal.y, r.kLocal.z}, r.det,
                                         {palmLocal.x, palmLocal.y, palmLocal.z}, aimPoint, aimAlong);
        r.palm = {palm.x, palm.y, palm.z};
    }
    r.ok = true;
    return r;
}

// Rotation part of the hand: pLocal -> point, kLocal -> along (made square to it); held_pose.h.
void ApplyWrist(Mat& hand, const Wrist& r) {
    held::Turn(hand.m, {r.pLocal.x, r.pLocal.y, r.pLocal.z}, {r.kLocal.x, r.kLocal.y, r.kLocal.z}, r.det,
               {r.point.x, r.point.y, r.point.z}, {r.along.x, r.along.y, r.along.z});
}

#ifdef D2RVR_NATIVE_OPENXR
// The shield wrist's stop. The hand bending back (back of the hand up) swings
// the shield's elbow edge into the arm: that bend eases into where the shield
// sat rigid on the forearm before it followed the hand. Bending the other way,
// twisting and side to side stay free.
// Always the back of the hand, from the knuckles (the fingers curl and the thumb
// sits the other way on every hero rig). It was chosen by which side of the
// forearm shield_attach sat on: the necromancer's animation holds it past the
// palm side, the stop turned round and pushed his hand up as it bent down,
// with a steel shield only (2026-10-20). The barbarian's never turned it.
// Returns how much bend the controller asked that the wrist held back, degrees (0: none);
// sideOut (if given): -1 when the shield's bone puts it on the palm's side, else +1 -
// for the shield's placement, never to turn the stop round.
float StopShieldWrist(const Hero& h,std::vector<Mat>& newW,int* sideOut=nullptr) {
    const int k=h.hand[1],sa=h.shieldAttach,l=h.lwr[1],i=h.ind[1],m=h.mid[1],p=h.pnk[1];
    if(k<0||sa<0||l<0||i<0||m<0||p<0)return 0;
    // the back of the hand in the hand bone's frame (Fist's left palm, reversed)
    const V3 back=RotOnly(Cross(Sub(Pos(h.bind[i]),Pos(h.bind[p])),Sub(Pos(h.bind[m]),Pos(h.bind[k]))),InvAffine(h.bind[k]));
    // the hand as it would be, holding the shield where it sat on the forearm
    const Mat rigid=Mul(Mul(h.bind[k],InvAffine(h.bind[sa])),newW[sa]);
    const V3 f=Norm(Sub(Pos(newW[k]),Pos(newW[l])));   // elbow -> wrist
    const V3 now=Norm(RotOnly(back,newW[k])),stop=Norm(RotOnly(back,rigid));
    // the shield's side of the forearm, for its placement only (the stop above stays
    // the back of the hand's): the back of the hand's, unless its bone says otherwise.
    // 2026-10-20: decided from the bind pose, once per model. Read each frame, an
    // attach bone near the forearm's line flipped the side as the arm moved, and
    // the shield following the hand jumped across the wrist.
    if(sideOut) {
        const V3 fb=Norm(Sub(Pos(h.bind[k]),Pos(h.bind[l]))),ob=Sub(Pos(h.bind[sa]),Pos(h.bind[l]));
        const V3 off=Sub(ob,Scale(fb,Dot(ob,fb)));
        *sideOut=Len(off)>.05f*Len(Sub(Pos(h.bind[k]),Pos(h.bind[l])))&&Dot(off,RotOnly(back,h.bind[k]))<0?-1:1;
    }
    // Bend as the angle off the forearm: easing starts kEase short of the stop
    // and only approaches it, so the shield slows into place and never reaches the arm.
    constexpr float kEase=15.0f/57.2958f;
    const float asked=acosf(std::clamp(Dot(now,f),-1.f,1.f)),at=acosf(std::clamp(Dot(stop,f),-1.f,1.f));
    const float knee=at-kEase;
    float given=asked;
    if(asked>knee) {   // into the easing
        const V3 w=Sub(now,Scale(f,Dot(now,f)));
        if(Len(w)>=1e-4f) {
            given=knee+kEase*(1-expf(-(asked-knee)/kEase));
            const V3 target=Add(Scale(f,cosf(given)),Scale(Norm(w),sinf(given)));
            const auto before=newW;
            TurnAboutSelf(newW[k],RotBetween(now,target));
            std::vector<char> fromK(h.count,0);fromK[k]=1;Propagate(h,before,newW,fromK,k);   // fingers, L_weapon_attach
        }
    }
#ifdef D2RVR_DEVELOPER
    // [diag] developer builds only. 90 = hand straight, above 90 = bent back (back of the
    // hand up), below = bent toward the palm. old_flip: the side the old rule went by
    // (shield_attach's offset from the forearm, untouched by the turn above); 1 = it
    // would have turned the stop round.
    static ULONGLONG reportAt=0;const auto nowMs=GetTickCount64();
    if(nowMs>=reportAt) {
        const V3 off=Sub(Pos(newW[sa]),Pos(newW[l])),side=Sub(off,Scale(f,Dot(off,f)));
        const int oldFlip=Len(side)>1e-3f&&Dot(side,stop)<0?1:0;
        char line[200];snprintf(line,sizeof line,"Frame shield wrist stop: class=%d asked=%.1f stop=%.1f given=%.1f held=%.1f deg old_flip=%d",
            h.cls,asked*57.2958f,at*57.2958f,given*57.2958f,(asked-given)*57.2958f,oldFlip);
        framevr::logging::Write(line);reportAt=nowMs+1000;
    }
#endif
    return (asked-given)*57.2958f;
}
#endif

// Where a hand has its weapon hovering off its fingers (reach::FloatPoint), from its bones in W.
V3 FloatPoint(const Hero& h, int side, const std::vector<Mat>& W) {
    const V3 w = Pos(W[h.hand[side]]), k = Pos(W[h.mid[side]]), a = Sub(Pos(W[h.ind[side]]), Pos(W[h.pnk[side]]));
    const auto p = reach::FloatPoint({w.x, w.y, w.z}, {k.x, k.y, k.z}, {a.x, a.y, a.z}, side == 1);
    return {p.x, p.y, p.z};
}

// Where the controller puts that hand's grip point (the middle of the palm), in
// model space. The hands hang off the eye we see through, so they land where
// the real ones are; the head bone sits elsewhere (camera height and side are
// set apart from it) and put them low and to one side.
V3 ControllerPoint(const Hero& h, int side, const Input& in, const std::vector<Mat>& newW, float c, float s) {
    const V3 head = in.haveEye ? V3{in.eyeModel[0], in.eyeModel[1], in.eyeModel[2]} : Pos(newW[h.head]);
    // hero units per metre: the eye (or head) height in the model over the user's
    const float upm = framevr::body::UnitsPerMetre(h.eyeY>0?h.eyeY:head.y, in.userHeadM, in.scale);
    float hv[3] = {in.hand[side][0] + in.handOffset[0], in.hand[side][1] + in.handOffset[1], in.hand[side][2] + in.handOffset[2]};
#ifdef D2RVR_NATIVE_OPENXR
    for (int i = 0; i < 3; ++i) hv[i] += in.heldPush[side][i];   // Held items collide (HeldCollide): the hand drawn off its controller
#endif
    return Add(head, Scale(ToModel(hv, c, s), upm));
}

// The right controller held like a gun, in model space: F where it points, U its
// top, R its right. In the pose the bridge sends, held in a fist, the knuckles' -Y
// point ahead (as a bow aims, vrcam HandRay) and -Z is the top: with -Z taken for
// ahead the crossbow's stock stood straight up (seen with its axes drawn, 2026-10-05).
// The raw controller, without the [hands] wrist offsets.
bool GunFrame(const Input& in, float c, float s, V3* F, V3* U, V3* R) {
    const float* cq = in.rot[0];
    Q4 q = {cq[0], cq[1], cq[2], cq[3]};
    const float ql = sqrtf(q.x*q.x + q.y*q.y + q.z*q.z + q.w*q.w);
    if (!(ql > 0.5f)) return false;
    q = {q.x/ql, q.y/ql, q.z/ql, q.w/ql};
    const V3 f = QRot(q, {0, -1, 0}), u = QRot(q, {0, 0, -1}), r = QRot(q, {1, 0, 0});
    const float a[3] = {f.x, f.y, f.z}, b[3] = {u.x, u.y, u.z}, d[3] = {r.x, r.y, r.z};
    *F = Norm(ToModel(a, c, s)); *U = Norm(ToModel(b, c, s)); *R = Norm(ToModel(d, c, s));
    return true;
}

// Row-vector form of the turn by deg about the unit axis k.
Mat TurnAbout(V3 k, float deg) {
    const float t = deg * 0.0174532925f, cs = cosf(t), sn = sinf(t), C = 1.0f - cs;
    Mat r{};
    r.m[0] = cs + k.x * k.x * C;       r.m[1] = k.y * k.x * C + k.z * sn; r.m[2] = k.z * k.x * C - k.y * sn;
    r.m[4] = k.x * k.y * C - k.z * sn; r.m[5] = cs + k.y * k.y * C;       r.m[6] = k.z * k.y * C + k.x * sn;
    r.m[8] = k.x * k.z * C + k.y * sn; r.m[9] = k.y * k.z * C - k.x * sn; r.m[10] = cs + k.z * k.z * C;
    r.m[15] = 1.0f;
    return r;
}

// One arm's two-bone IK, the wrist to T: elbow down, a little out to its own
// side and back - of the body as turned.
// trackedShield / extend: beyond the arm's reach it lengthens (up to twice) so the hand stays on
// the controller - the shield arm, and both arms of a grafted shapeshift form. stretched: how much
// longer StretchArmBones already drew this arm (for the shield's line; it then has the length it needs).
void Reach(const Hero& h, int side, V3 T, bool turn, float c, float s, const std::vector<Mat>& baseW, std::vector<Mat>& newW, bool trackedShield=false, bool extend=false, float stretched=1.0f) {
    const int u = h.upr[side], l = h.lwr[side], k = h.hand[side];
    const V3 S = Pos(newW[u]);
    float L1 = Len(Sub(Pos(newW[l]), S)), L2 = Len(Sub(Pos(newW[k]), Pos(newW[l])));
    const std::vector<Mat>* offsets=&baseW;
    std::vector<Mat> extended;
#ifdef D2RVR_NATIVE_OPENXR
    const V3 requested=T;
    float reachScale=1;
    if(trackedShield||extend) {
        const float scale=shield::ReachScale({S.x,S.y,S.z},{T.x,T.y,T.z},L1,L2);
        reachScale=scale;
        if(scale>1.f) {
            extended=newW;
            std::vector<char> subtree(h.count,0);subtree[u]=1;
            for(int i=u;i<h.count;++i) {
                if(i!=u&&h.parent[i]>=0)subtree[i]=subtree[h.parent[i]];
                if(subtree[i])framevr::body::ScaleArmBone(newW[i].m,{S.x,S.y,S.z},scale);
            }
            // Fit the arm skin, preserving the palm, fingers and equipment.
            for(int row=0;row<3;++row)for(int col=0;col<3;++col)newW[k].m[row*4+col]=extended[k].m[row*4+col];
            std::vector<char> fromHand(h.count,0);fromHand[k]=1;
            Propagate(h,extended,newW,fromHand,k);
            // IK must propagate the extended offsets, otherwise its two
            // rotations would silently restore the original short forearm.
            extended=newW;offsets=&extended;
            L1=Len(Sub(Pos(newW[l]),S));L2=Len(Sub(Pos(newW[k]),Pos(newW[l])));
        }
    }
#endif
    V3 pole = {side == 0 ? -0.5f : 0.5f, -1.0f, -0.3f};
    if (turn) pole = {pole.x * c + pole.z * s, pole.y, -pole.x * s + pole.z * c};
    const V3 E = Elbow(S, L1, L2, T, pole);
    AimChain(h, u, l, k, E, T, *offsets, newW);
#ifdef D2RVR_NATIVE_OPENXR
    if(trackedShield) {
        static ULONGLONG reportAt=0;const auto now=GetTickCount64();
        if(now>=reportAt) {
            char line[180];snprintf(line,sizeof line,"Frame shield reach: extension=%.3f requested=%.3f wrist-error=%.4f model units",
                reachScale*stretched,Len(Sub(requested,S)),Len(Sub(Pos(newW[k]),requested)));
            framevr::logging::Write(line);reportAt=now+5000;
        }
    }
#endif
}

#ifdef D2RVR_NATIVE_OPENXR
// One tracked arm drawn k times longer along itself, before its IK (hand_reach.h StretchArm): newW and the IK's
// offsets (baseW) alike, so every later pass on this arm (Reach, a staff's second hand) keeps the length. The
// hand, its fingers and what it holds keep their size; the arm keeps its thickness.
bool StretchArmBones(const Hero& h, int side, float k, std::vector<Mat>& newW, std::vector<Mat>& baseW) {
    const int u = h.upr[side], l = h.lwr[side], w = h.hand[side], n = h.count;
    if (u < 0 || l < 0 || w < 0 || (int)newW.size() != n || (int)baseW.size() != n) return false;
    // 1 the upper arm, 2 the forearm, 3 carried whole (the wrist; shield_attach on the left forearm), 4 under one of
    // those (left to its own re-derivation). Bones come after their parents in every hero rig.
    std::vector<signed char> segment(n, 0);
    for (int i = 0; i < n; ++i) {
        const int p = h.parent[i];
        if (i == u) segment[i] = 1;
        else if (p >= 0 && p < i && segment[p])
            segment[i] = i == l ? 2 : segment[p] >= 3 ? 4 : i == w || (i == h.shieldAttach && segment[p] == 2) ? 3 : segment[p];
    }
    if (segment[l] != 2 || segment[w] != 3) return false;
    std::vector<signed char> arm(segment);
    for (auto& b : arm) if (b == 4) b = 0;
    const auto before = newW;
    if (!reach::StretchArm(newW[0].m, arm.data(), n, u, l, w, k)) return false;
    std::vector<char> whole(n, 0);
    int first = n;
    for (int i = 0; i < n; ++i) if (segment[i] == 3) { whole[i] = 1; first = std::min(first, i); }
    Propagate(h, before, newW, whole, first);   // fingers, what the hand holds: as they were on it
    for (int i = 0; i < n; ++i) if (segment[i]) baseW[i] = newW[i];
    return true;
}
// The arms' ten-second account (hand_reach.h Tally): merged from each pose, one line while an arm was drawn
// longer or a hand was left short of its controller, nothing otherwise.
SRWLOCK g_reachLock = SRWLOCK_INIT;
reach::Tally g_reachTally[2];
ULONGLONG g_reachSince = 0;
void ReportReach(const reach::Tally (&pose)[2], bool stretchOn) {
    if (!pose[0].poses && !pose[1].poses) return;
    const ULONGLONG now = GetTickCount64();
    reach::Tally done[2];
    bool report = false;
    AcquireSRWLockExclusive(&g_reachLock);
    g_reachTally[0].Merge(pose[0]); g_reachTally[1].Merge(pose[1]);
    if (!g_reachSince) g_reachSince = now;
    if (now - g_reachSince >= 10000) {
        report = g_reachTally[0].Matters() || g_reachTally[1].Matters();
        done[0] = g_reachTally[0]; done[1] = g_reachTally[1];
        g_reachTally[0] = g_reachTally[1] = reach::Tally{};
        g_reachSince = now;
    }
    ReleaseSRWLockExclusive(&g_reachLock);
    if (!report) return;
    auto arm = [&](const reach::Tally& t, char* out, size_t size) {
        if (!t.stretched) { snprintf(out, size, "in reach in all %u poses", t.poses); return; }
        snprintf(out, size, "%s in %u of %u poses (%.2fx on average, %.2fx most; without it the hand stops up to %.1f cm short of the controller)",
                 stretchOn ? "drawn longer" : "too short", t.stretched, t.poses, t.Mean(), t.most, t.wouldMissCm);
    };
    char right[220], left[220];
    arm(done[0], right, sizeof right); arm(done[1], left, sizeof left);
    char line[600];
    snprintf(line, sizeof line, "Frame hand reach: last 10 s: right arm %s; left arm %s; hands left short of their controllers in %u poses (%.1f cm most)%s",
             right, left, done[0].shortPoses + done[1].shortPoses, std::max(done[0].shortCm, done[1].shortCm),
             stretchOn ? "" : " - [arms] stretch=0");
    framevr::logging::Write(line);
}
#endif

// a's rotation part turned toward b's by t (rows blended, made square again,
// each keeping a's length and handedness); a's position.
Mat BlendRot(const Mat& a, const Mat& b, float t) {
    V3 r[3]; float len[3];
    for (int i = 0; i < 3; ++i) {
        const V3 ra = {a.m[i*4], a.m[i*4+1], a.m[i*4+2]}, rb = {b.m[i*4], b.m[i*4+1], b.m[i*4+2]};
        len[i] = Len(ra);
        r[i] = Add(Scale(Norm(ra), 1.0f - t), Scale(Norm(rb), t));
    }
    const float* q = a.m;
    const float det = q[0]*(q[5]*q[10] - q[6]*q[9]) - q[1]*(q[4]*q[10] - q[6]*q[8]) + q[2]*(q[4]*q[9] - q[5]*q[8]);
    r[0] = Norm(r[0]);
    r[1] = Norm(Sub(r[1], Scale(r[0], Dot(r[1], r[0]))));
    r[2] = Scale(Cross(r[0], r[1]), det < 0 ? -1.0f : 1.0f);
    Mat m = a;
    for (int i = 0; i < 3; ++i) { m.m[i*4] = r[i].x * len[i]; m.m[i*4+1] = r[i].y * len[i]; m.m[i*4+2] = r[i].z * len[i]; }
    return m;
}

// staff_free_left: the left hand on the staff or off it. The grip goes on
// above 0.6 and off below 0.4 (no flicker at the threshold), and the hand
// moves between the two poses over kStaffEaseS - no jump either way.
constexpr float kStaffEaseS = 0.1f;
constexpr float kStaffReach = 1.5f;   // the left hand slides up to this many of the game's hand gaps from the right one
struct StaffHold {
    bool pressed = false;   // the grip, as a button (with the two thresholds)
    bool on = false;        // the hand holds the staff: pressed while near it, and not let go since
    float t = 0.0f;
    LONGLONG last = 0;
    double pending = -1;    // soloStaffGrip: when the left grip was pressed at the shaft
    // for vrcam's aim
    float dir[3] = {};
    float gap = 0.0f;
    ULONGLONG at = 0;
#ifdef D2RVR_NATIVE_OPENXR
    framevr::crossbow::SupportGrip crossbow;
#endif
};
SRWLOCK g_staffLock = SRWLOCK_INIT;
StaffHold g_staff;

// The hero's forearms as drawn, for FlatVR (the toolbar lies on one): the
// elbow (forearm bone) and the wrist (hand bone), and the way the palm faces,
// square to the arm - it turns as the forearm twists, not as the wrist bends. In BodyWalk's hand
// frame: metres from the head, x right, y up, z back, head yaw only (the
// frame the controllers came in by), so FlatVR lays them back where they were
// drawn. [0] right, [1] left.
struct ForearmOut { float elbow[3], wrist[3], across[3]; ULONGLONG at;
    // The controller that pose was drawn from (same frame) and the hands' offset, for
    // ForearmOnController (Bone Armor grafts follow the controller, the arm gives the shape).
    float hand[3], rot[4], offset[3]; bool handOk; };

SRWLOCK g_forearmLock = SRWLOCK_INIT;
ForearmOut g_forearm[2] = {};

// ToModel's inverse: a model-space vector to the hand frame.
void FromModel(V3 o, float c, float s, float out[3]) {
    const float mx = o.x * c - o.z * s, mz = o.x * s + o.z * c;
    out[0] = -mx; out[1] = o.y; out[2] = -mz;
}

// inReach: the left hand is close enough to the staff to take it. A grip pressed
// far from it takes nothing until pressed again near it. A crossbow's support
// grip may also engage by entering range while Grip is already held.
float StaffEase(float grip, bool inReach, bool crossbow=false, bool tracked=true, uint32_t weapon=0, uint32_t generation=0,
                float rightGrip=-1.0f, bool solo=false) {
    LARGE_INTEGER f, now;
    QueryPerformanceFrequency(&f); QueryPerformanceCounter(&now);
    AcquireSRWLockExclusive(&g_staffLock);
    const float dt = g_staff.last ? std::clamp((float)((double)(now.QuadPart - g_staff.last) / (double)f.QuadPart), 0.0f, kStaffEaseS) : kStaffEaseS;
    g_staff.last = now.QuadPart;
#ifdef D2RVR_NATIVE_OPENXR
    if(crossbow) {
        if(!g_staff.crossbow.Current(weapon,generation)||!tracked||!std::isfinite(grip)||grip<0)g_staff.t=0;
        g_staff.on=g_staff.crossbow.Step(weapon,generation,tracked,grip,inReach);
        g_staff.pressed=g_staff.crossbow.pressed;
    } else
#endif
    {
        const bool pressed = grip < 0.0f || grip > 0.6f ? true : grip < 0.4f ? false : g_staff.pressed;
        if (grip < 0.0f) g_staff.on = true;   // legacy bridge without grip input
        else if (solo) g_staff.on = framevr::crossbow::SoloSupportLatched(pressed,g_staff.pressed,g_staff.on,inReach,rightGrip > 0.6f,
                                                                         (double)now.QuadPart / (double)f.QuadPart,g_staff.pending);
        else g_staff.on = framevr::crossbow::SupportLatched(pressed,g_staff.pressed,g_staff.on,inReach,crossbow);
        g_staff.pressed = pressed;
    }
    g_staff.t = std::clamp(g_staff.t + (g_staff.on ? dt : -dt) / kStaffEaseS, 0.0f, 1.0f);
    const float t = g_staff.t;
    ReleaseSRWLockExclusive(&g_staffLock);
    return t * t * (3.0f - 2.0f * t);
}

// [hands] fist: a free hand's fingers from the bind pose (an open hand), each
// joint bent toward the palm by the grip - a little with it let go (relaxed),
// a fist with it squeezed. The bone axes are unknown and differ per rig, so
// the bend is worked out from where the knuckles are: wrist -> middle knuckle
// points, pinky -> index knuckle runs across, and the palm faces their cross
// product - away from it on the right hand, toward it on the left (model
// space: x the hero's left, y up, z ahead; a vertical fist thumb up, the
// right palm faces +x). Each finger bends about one axis, square to its first
// segment and the palm, joint after joint from the knuckle out.
constexpr float kFingerFistDeg[3] = {80.0f, 95.0f, 65.0f};   // knuckle, middle, tip
constexpr float kThumbFistDeg[3] = {25.0f, 35.0f, 40.0f};

void Fist(const Hero& h, int side, float grip, float closed, float open, const std::vector<Mat>& oldW, std::vector<Mat>& newW) {
    const int k = h.hand[side], i = h.ind[side], m = h.mid[side], p = h.pnk[side];
    if (k < 0 || i < 0 || m < 0 || p < 0 || h.fingers[side].empty()) return;
    for (const Hero::Finger& f : h.fingers[side])
        for (const int b : f.bones) {
            const int pa = h.parent[b];
            newW[b] = h.bindOk ? Mul(Mul(h.bind[b], InvAffine(h.bind[pa])), newW[pa]) : Mul(Mul(oldW[b], InvAffine(oldW[pa])), newW[pa]);
        }
    const V3 point = Sub(Pos(newW[m]), Pos(newW[k])), across = Sub(Pos(newW[i]), Pos(newW[p]));
    const V3 palm = Norm(Scale(Cross(point, across), side == 0 ? -1.0f : 1.0f));
    const float amount = open + (closed - open) * std::clamp(grip, 0.0f, 1.0f);   // [fist], per class
    for (const Hero::Finger& f : h.fingers[side]) {
        const int nb = (int)f.bones.size();
        const V3 u = Norm(Sub(Pos(newW[f.bones[f.firstBend + 1]]), Pos(newW[f.bones[f.firstBend]])));
        const V3 axis = Norm(Cross(u, palm));
        const V3 toPalm = Norm(Cross(axis, u));
        const float* deg = f.thumb ? kThumbFistDeg : kFingerFistDeg;
        for (int j = f.firstBend, n = 0; j < nb && n < 3; ++j, ++n) {
            const float t = deg[n] * amount * 0.0174532925f;
            const Mat R = RotBetween(u, Add(Scale(u, cosf(t)), Scale(toPalm, sinf(t))));
            const V3 P = Pos(newW[f.bones[j]]);
            for (int q = j; q < nb; ++q) {   // this joint and the rest of the finger, about the joint
                Mat& w = newW[f.bones[q]];
                const V3 off = RotOnly(Sub(Pos(w), P), R);
                TurnAboutSelf(w, R);
                w.m[12] = P.x + off.x; w.m[13] = P.y + off.y; w.m[14] = P.z + off.z;
            }
        }
    }
}

#endif
#if D2RVR_FIRST_PERSON && defined(D2RVR_NATIVE_OPENXR)
// A grafted shapeshift form's claws, from the pose as drawn (after its uniform scale): each
// paw a capsule from the palm's middle to one segment past the middle finger's last joint,
// half the knuckle span thick, published as that hand's melee weapon (right: the main hand,
// left: the off hand). The form draws no weapon; these are what strikes. The paw is measured
// in its rest shape hung on the drawn wrist: a grip curls the fingers into a fist ([hands]
// fist), and measured as drawn the claw folded back into the palm - a stub pointing back,
// so a forward thrust read as a withdrawal. Both hands are written every pass: one not
// measured this pass is cleared, never left to an earlier pass.
void PublishClaws(Posed& posed, const Hero& h, const Input& in, const std::vector<Mat>& w, float c, float s, float drawScale) {
    const uintptr_t self = posed.self;
    HeroXform hx; Mat model;
    MeleeWeaponPose out[2]{}; bool ok[2]{};
    V3 palmAt{}; int axesFrom = -1;
    if (in.havePoseStamp && HeroOf(posed, &hx, &model) && (hx.parent & 0xFFFFFu) == 0xFFFFFu) {
        auto toWorld = [&](V3 p) { Mat t{{1,0,0,0, 0,1,0,0, 0,0,1,0, p.x,p.y,p.z,1}}; return Pos(Mul(t, model)); };
        const V3 player = Pos(model);
        for (int side = 0; side < 2; ++side) {
            if (!(in.handsValid & (1u << side)) || h.hand[side] < 0 || h.mid[side] < 0 || h.ind[side] < 0 || h.pnk[side] < 0) continue;
            const Hero::Finger* middle = nullptr;
            for (const auto& f : h.fingers[side]) if (!f.bones.empty() && f.bones[0] == h.mid[side]) middle = &f;
            if (!middle || middle->bones.size() < 2) continue;
            const Mat& wristDrawn = w[h.hand[side]];
            const Mat fromWrist = InvAffine(h.bind[h.hand[side]]);
            auto rest = [&](int b) { return Pos(Mul(Mul(h.bind[b], fromWrist), wristDrawn)); };
            const V3 wrist = Pos(wristDrawn), knuckle = rest(h.mid[side]);
            const V3 last = rest(middle->bones.back()), before = rest(middle->bones[middle->bones.size() - 2]);
            const V3 palm = Add(wrist, Scale(Sub(knuckle, wrist), 0.5f)), tip = Add(last, Sub(last, before));
            const V3 a = toWorld(palm), b = toWorld(tip);
            const float length = Len(Sub(b, a)), radius = 0.5f * Len(Sub(toWorld(rest(h.ind[side])), toWorld(rest(h.pnk[side]))));
            if (!(length > 0.01f) || !(radius > 0.005f) || !std::isfinite(length + radius + a.x + a.y + a.z + player.x + player.y + player.z)) continue;
            const V3 axis = Scale(Sub(b, a), 1.0f / length);
            const int lane = in.leftHanded ? side ^ 1 : side;   // the lanes are roles: 0 the main hand's paw (hand_role.h)
            auto& p = out[lane];
            p.origin[0] = a.x; p.origin[1] = a.y; p.origin[2] = a.z;
            p.axis[0] = axis.x; p.axis[1] = axis.y; p.axis[2] = axis.z;
            p.castingAxis[0] = axis.x; p.castingAxis[1] = axis.y; p.castingAxis[2] = axis.z;
            p.player[0] = player.x; p.player[1] = player.y; p.player[2] = player.z;
            p.poseStamp = in.poseStamp; p.worldEpoch = in.worldEpoch; p.heroGeneration = HeroGen();
            p.weaponType = D2RVR_TYPE_CLAW; p.length = length; p.radius = radius;
            // the claw's direction in its controller's own frame: a thrust runs along it
            const V3 d = Norm(Sub(tip, palm));
            const V3 headAxis = {-(d.x * c - d.z * s), d.y, -(d.x * s + d.z * c)};
            const framevr::math::Quat grip{in.rot[side][0], in.rot[side][1], in.rot[side][2], in.rot[side][3]};
            const auto g = framevr::math::Rotate(framevr::math::Conjugate(grip), {headAxis.x, headAxis.y, headAxis.z});
            p.gripAxis[0] = g.x; p.gripAxis[1] = g.y; p.gripAxis[2] = g.z;
            ok[lane] = true;
            if (lane == 0) { palmAt = palm; axesFrom = h.hand[side]; }
        }
    }
    const ULONGLONG at = GetTickCount64();
    GunBoneOut g{};
    if (ok[0]) {
        g.melee = out[0]; g.haveMelee = true; g.at = at; g.hero = self; g.poseStamp = in.poseStamp; g.havePoseStamp = true;
        // [debug] bone_axes: the right wrist's axes from the palm, metres from the eyes (as a weapon bone's)
        auto back = [&](V3 d) { const V3 m = {d.x * c - d.z * s, d.y, d.x * s + d.z * c}; return V3{-m.x, m.y, -m.z}; };
        const V3 head = {in.eyeModel[0] * drawScale, in.eyeModel[1] * drawScale, in.eyeModel[2] * drawScale};
        const float upm = framevr::body::UnitsPerMetre(h.eyeY * drawScale, in.userHeadM, in.scale);
        const V3 o = back(Scale(Sub(palmAt, head), 1.0f / upm));
        g.o[0] = o.x; g.o[1] = o.y; g.o[2] = o.z;
        for (int i = 0; i < 3; ++i) {
            const Mat& m = w[axesFrom];
            const V3 d = back(Norm(V3{m.m[i * 4], m.m[i * 4 + 1], m.m[i * 4 + 2]}));
            g.ax[i][0] = d.x; g.ax[i][1] = d.y; g.ax[i][2] = d.z;
        }
    }
    AcquireSRWLockExclusive(&g_gunBoneLock);
    g_gunBone = g;
    g_offhandPose = ok[1] ? out[1] : MeleeWeaponPose{}; g_offhandAt = ok[1] ? at : 0;
    ReleaseSRWLockExclusive(&g_gunBoneLock);
}
#endif
void PoseBody(Posed& posed, const Hero& h, const Input& given, float legHold) {
    const uintptr_t self = posed.self;
    // A shapeshift form's rig is drawn at a uniform scale (drawScale) about the model's origin (the feet stay on the
    // ground). It is posed in the rig's own units - the camera's eye point taken back
    // by drawScale below - and scaled as it is written.
    Input in = given;
#if D2RVR_FIRST_PERSON
    if (h.form) {   // a form's rig draws only claws: nothing is held, both paws are free
        in.staff = in.staffFreeLeft = in.leftHilt = in.gunStock = in.bothAttach = false;
        in.weaponType = 0;
        in.handFree[0] = in.handFree[1] = true;
        in.leftShield = false;
        in.leftHandedMirror = false;   // paws: phase 1's lanes only
    }
    // Left-handed play, phase 3: the mirror world needs the arms on the controllers and every bone's twin.
    // Without them (a bind pose that did not read) the body is drawn right-handed, whole, and says so.
    if (in.leftHandedMirror && !(in.leftHanded && in.mode == 2 && h.bindOk && h.mirror.ok)) {
        if (in.leftHanded && in.mode == 2) {
            std::swap(in.handFree[0], in.handFree[1]);
            in.leftHanded = false;
            static std::atomic<uintptr_t> told{0};
            if (told.exchange(h.skel) != h.skel) {
                char line[220]; snprintf(line, sizeof line, "Frame left-handed: %s DRAWN right-handed - this rig's bind pose gave no twin for every arm bone "
                    "(bind %d, twins %d); the controls stay left-handed (class %d)", in.leftHandedKind, int(h.bindOk), int(h.mirror.ok), h.cls);
                framevr::logging::Write(line);
            }
        }
        in.leftHandedMirror = false;
    }
#endif
    // grafted under the player in their own view only; elsewhere (third person, a flat
    // menu) the form is the game's, unscaled
    const bool graft = h.form && in.firstPerson && in.lockUpper && h.bindOk;
    // Left-handed play: the arm (0 right, 1 left) whose hand holds the main weapon, and the shield's arm.
    const int mainArm = in.leftHanded && in.mode == 2 ? 1 : 0, offArm = mainArm ^ 1;
    const uintptr_t world = posed.worldPose;   // read with the instance's identity (Arms)
    uintptr_t mats = 0; int32_t n = 0;
    if (!Get(world, &n) || !Get(world + 4, &mats) || n != h.count) return;
    std::vector<Mat> oldW(n);
    if (!SafeCopy(oldW.data(), (const void*)mats, sizeof(Mat) * n)) return;
    std::vector<Mat> newW = oldW;
    bool trackedNeckApplied = false;
    {   // diagnostics: does the animation itself turn the hero?
        const int ids[3] = {0, h.spine >= 0 ? h.parent[h.spine] - 1 : 2, h.spine >= 0 ? h.parent[h.spine] : 3};
        for (int i = 0; i < 3; ++i)
            if (ids[i] >= 0 && ids[i] < n) g_poseYaw[i].store(atan2f(oldW[ids[i]].m[8], oldW[ids[i]].m[10]) * 57.2957795f);
    }
    float c = cosf(in.yawInModel), s = sinf(in.yawInModel);   // (s is negated inside left-handed play's mirror world, below)

    // The hips above where they stand: a jump. The stride bobs them a little,
    // so up to jumpFrom nothing follows, and from there to twice that it eases
    // in to the whole lift - no step. Crouches and lunges (lower) are not lifts.
    float lift = 0.0f, drawScale = 1.0f, unitScale = 1.0f;
    if (h.eyeY > 0.0f) {
        const float raw = h.pelvis >= 0 && h.pelvisY > 0.0f ? oldW[h.pelvis].m[13] - h.pelvisY : 0.0f;
        const float a = std::max(in.jumpFrom, 0.01f);
        const float t = std::clamp((raw - a) / a, 0.0f, 1.0f);
        // A form's idle hunches below its rest pose and never jumps: no lift.
        lift = in.followJump && !h.form ? raw * t * t * (3.0f - 2.0f * t) : 0.0f;
        // The eyes stand at the form's own height ([shapeshift] wolf_height / bear_height),
        // easing in over half a second; a person's at their rig's, at once and unscaled.
        // The druid's model is drawn at another world scale than a form's (0.95 / 1.0): her
        // units, taken into this rig's, for the form's height and the world's scale.
        float worldScale = 0.0f;
#ifdef D2RVR_NATIVE_OPENXR
        {HeroXform hx;Mat m;
         if (HeroOf(posed, &hx, &m)) worldScale = Len({m.m[0], m.m[1], m.m[2]});}
#endif
        if (!h.form) { g_personEye.store(h.eyeY); if (worldScale > 0.0f) g_personWorldScale.store(worldScale); }
        const float units = h.form ? framevr::shapeshift::PersonUnits(g_personWorldScale.load(), worldScale) : 1.0f;
        const float target = h.form ? framevr::shapeshift::TargetEye(h.form, in.formHeight[h.form - 1]) * units : h.eyeY;
        AcquireSRWLockExclusive(&g_formLock);
        float shown = g_eyeShown;
        if (!(in.havePoseStamp && g_eyeStamped && in.poseStamp == g_eyeStamp && target == g_eyeTarget)) {
            shown = g_eyeEase.Step(target, GetTickCount64(), h.form != 0);
            g_eyeStamp = in.poseStamp; g_eyeStamped = in.havePoseStamp; g_eyeTarget = target; g_eyeShown = shown;
        }
        ReleaseSRWLockExclusive(&g_formLock);
        if (graft) {
            drawScale = framevr::shapeshift::Scale(shown, h.eyeY);
            shown = drawScale * h.eyeY;   // as drawn, should the scale be bounded
        }
        for (float& e : in.eyeModel) e /= drawScale;
        // A form's hands and arms at the person's scale: units per metre from the druid's
        // eyes, not the form's (in the rig's own units, taken back by drawScale).
        const float person = g_personEye.load();
        const float scaleEye = h.form && person > 0.0f ? person * units : shown;
        if (graft && shown > 0.0f) unitScale = scaleEye / shown;
        in.scale *= unitScale;
        g_eyeY.store(shown);
        g_scaleEye.store(scaleEye);
        g_eyeSettled.store(target);
        g_lift.store(lift * drawScale);
        g_rawLift.store(h.form ? 0.0f : raw * drawScale);
        g_eyeAt.store(GetTickCount64());
    }

#if D2RVR_FIRST_PERSON
    // Nothing above the pelvis from the game: spine, neck, head, shoulders and
    // arms are re-hung in the bind pose (each bone's bind offset from its
    // parent, spine_01 at its bind place), so walking and attacking no longer
    // twist the trunk or shake the arms. Fingers and what the hands hold keep
    // the animation's grip. Pelvis and legs stay the game's.
    if (in.lockUpper && h.bindOk) {
        for (int i = 0; i < n; ++i) {
            if (!h.upper[i]) continue;
            const int p = h.parent[i];
            if (i == h.spine || p < 0) {   // up with the hips in a jump; a form's torso tipped upright
                newW[i] = h.bind[i];
                if (graft && i == h.spine) TurnAboutSelf(newW[i], h.upright);
                newW[i].m[13] += lift;
            }
            else if (h.inHand[i]) newW[i] = Mul(Mul(oldW[i], InvAffine(oldW[p])), newW[p]);
            else newW[i] = Mul(Mul(h.bind[i], InvAffine(h.bind[p])), newW[p]);
        }
        // [body] legs_under_body: the trunk now stands in its bind place, but
        // the hips are still the game's - and a blow lunges them ahead and
        // twists them (the barbarian's legs jumped out in front of him on
        // every swing). Everything below the trunk is moved back so the pelvis
        // stands where the bind pose has it across the floor, and turned so it
        // faces the bind pose's way. Its height stays the animation's (a
        // crouch, a jump), and the legs still step under it.
        if (in.legsUnder && h.pelvis >= 0) {
            const Mat& a = oldW[h.pelvis];
            const Mat& b = h.bind[h.pelvis];
            // The turn taking the bind pelvis to the animation's, in model
            // space (W_anim = W_bind * M), and how far it swings model +z.
            const Mat M = Mul(InvAffine(Mat{b.m[0], b.m[1], b.m[2], 0, b.m[4], b.m[5], b.m[6], 0, b.m[8], b.m[9], b.m[10], 0, 0, 0, 0, 1}),
                              Mat{a.m[0], a.m[1], a.m[2], 0, a.m[4], a.m[5], a.m[6], 0, a.m[8], a.m[9], a.m[10], 0, 0, 0, 0, 1});
            const float yaw = atan2f(M.m[8], M.m[10]);
            const float cy = cosf(-yaw), sy = sinf(-yaw);
            Mat T{}; T.m[0] = cy; T.m[2] = -sy; T.m[5] = 1; T.m[8] = sy; T.m[10] = cy; T.m[15] = 1;
            // About the pelvis's own vertical, then over to the bind spot: p*T + t = (bind x, p.y, bind z).
            const V3 p = Pos(a);
            const V3 pt = {p.x * cy + p.z * sy, p.y, -p.x * sy + p.z * cy};
            T.m[12] = b.m[12] - pt.x; T.m[14] = b.m[14] - pt.z;
            for (int i = 0; i < n; ++i) if (!h.upper[i]) newW[i] = Mul(oldW[i], T);
        }
        // A grafted form: its hips are held at rest under the upright torso - the idle
        // sways and the player moves the body. Standing still (legHold 1) the legs and tail
        // are held at rest too; walking or running (0) they take the game's stride, hung
        // from the held hips, the feet kept at the stride's height by leg IK. Blended.
        if (graft) {
            const float w = std::clamp(legHold, 0.0f, 1.0f);
            const std::vector<Mat> anim = newW;
            std::vector<char> hips(n, 0);
            for (int b = h.spine >= 0 ? h.parent[h.spine] : -1; b >= 0; b = h.parent[b]) hips[b] = 1;
            for (int i = 0; i < n; ++i) if (!h.upper[i] && h.parent[i] >= 0 && h.parent[i] == h.pelvis) hips[i] = 1;
            for (int i = 0; i < n; ++i) {
                if (h.upper[i]) continue;
                const int p = h.parent[i];
                if (hips[i] || p < 0) { newW[i] = h.bind[i]; continue; }
                const Mat la = Mul(anim[i], InvAffine(anim[p])), lb = Mul(h.bind[i], InvAffine(h.bind[p]));
                Mat local = BlendRot(la, lb, w);
                for (int j = 12; j < 15; ++j) local.m[j] = la.m[j] + (lb.m[j] - la.m[j]) * w;
                newW[i] = Mul(local, newW[p]);
            }
            if (w < 0.999f && h.leg[0][2] >= 0 && h.leg[1][2] >= 0)
                for (int side = 0; side < 2; ++side) {
                    const int hip = h.leg[side][0], knee = h.leg[side][1], foot = h.leg[side][2];
                    const V3 a = Pos(newW[hip]), b = Pos(newW[knee]), z = Pos(newW[foot]);
                    framevr::math::Vec end{z.x, anim[foot].m[13] + (h.bind[foot].m[13] - anim[foot].m[13]) * w, z.z}, bend;
                    const V3 pole = Sub(b, a);
                    if (framevr::body::Knee({a.x, a.y, a.z}, Len(Sub(b, a)), Len(Sub(z, b)), end, {pole.x, pole.y, pole.z}, bend)) {
                        const auto base = newW;
                        AimChain(h, hip, knee, foot, {bend.x, bend.y, bend.z}, {end.x, end.y, end.z}, base, newW);
                        const V3 at = Pos(newW[foot]);   // the foot keeps its own turn
                        newW[foot] = base[foot]; newW[foot].m[12] = at.x; newW[foot].m[13] = at.y; newW[foot].m[14] = at.z;
                        std::vector<char> moved(n, 0); moved[foot] = 1; Propagate(h, base, newW, moved, foot);
                    }
                }
        }
    }

#endif
    // The body faces where the camera looks: everything turns about the
    // model's vertical (whole body, so the camera keeps its place by the head),
    // or only spine_01 and up about the spine's own vertical, legs left as walked.
    const bool turn = in.bodyTurn > 0 && in.haveYaw && in.yawInModel != 0.0f && (in.bodyTurn == 2 || h.spine >= 0);
    if (turn) {
        Mat T{}; T.m[0] = c; T.m[2] = -s; T.m[5] = 1; T.m[8] = s; T.m[10] = c; T.m[15] = 1;
        if (in.bodyTurn == 1) {   // pivot p: p - p*R (a grafted form's torso stands at rest)
            const V3 p = Pos(graft ? newW[h.spine] : oldW[h.spine]);
            T.m[12] = p.x - (p.x * c + p.z * s); T.m[14] = p.z - (-p.x * s + p.z * c);
        }
        for (int i = 0; i < n; ++i) if (in.bodyTurn == 2 || h.upper[i]) newW[i] = Mul(newW[i], T);
    }
#if D2RVR_FIRST_PERSON
    if(in.followTrackedNeck)++g_neckPoses;
    if(in.followTrackedNeck&&!(in.haveEye&&in.haveYaw&&h.bindOk&&h.head>=0&&h.eyeY>0))++g_neckWhy[WhyNoBind];
    if(in.followTrackedNeck&&in.haveEye&&in.haveYaw&&h.bindOk&&h.head>=0&&h.eyeY>0) {
        const int neck=h.neck>=0?h.neck:h.head;
        const V3 bindNeck=Pos(h.bind[neck]);
        V3 current=Pos(newW[neck]),toEye{h.eyeBind.x-bindNeck.x,h.eyeBind.y-bindNeck.y,h.eyeBind.z-bindNeck.z};
        if(graft) {   // grafted by the shoulders: a person's neck above them; the form's own is hidden
            const V3 a=Pos(newW[h.upr[0]]),b=Pos(newW[h.upr[1]]);
            current={(a.x+b.x)*.5f,(a.y+b.y)*.5f+framevr::shapeshift::NeckAboveShoulders*h.eyeY,(a.z+b.z)*.5f};
            toEye={0.0f,framevr::shapeshift::EyeAboveNeck*h.eyeY,framevr::shapeshift::EyeAheadOfNeck*h.eyeY};
        }
        const auto target=framevr::body::NeckTarget(
            {in.eyeModel[0],in.eyeModel[1],in.eyeModel[2]},
            {toEye.x,toEye.y,toEye.z},
            in.yawInModel,in.headPitch,in.headRoll);
        const V3 shift{target.x-current.x,target.y-current.y,target.z-current.z};
        if(framevr::body::Finite(target)) {
            const float eyes=Len(shift)/h.eyeY;
            for(float was=g_neckFarthest.load();eyes>was&&!g_neckFarthest.compare_exchange_weak(was,eyes);){}
            if(!(eyes<3.f))++g_neckFar;
        }
        if(framevr::body::Finite(target)&&Len(shift)<h.eyeY*3.f) {
            trackedNeckApplied = true;++g_neckApplied;
            const auto before=newW;
            const bool legs=h.leg[0][2]>=0&&h.leg[1][2]>=0;
            for(int i=0;i<n;++i) {
                newW[i].m[12]+=shift.x;newW[i].m[14]+=shift.z;
                // Unknown leg chains keep the feet's authored height while
                // the upper body still follows the tracked neck.
                if(legs||h.upper[i]||h.inNeck[i])newW[i].m[13]+=shift.y;
            }
            {   // room-scale diagnostics: the lowest bone and the pelvis against the ground under the eyes
                int low=-1;for(int i=0;i<n;++i)if(!h.inNeck[i]&&(low<0||newW[i].m[13]<newW[low].m[13]))low=i;
                const auto from=[&](int b){return b<0?-1.f:std::hypot(newW[b].m[12]-in.eyeModel[0],newW[b].m[14]-in.eyeModel[2])/h.eyeY;};
                const float f=from(low),pl=from(h.pelvis);
                for(float was=g_feetFromEye.load();f>was&&!g_feetFromEye.compare_exchange_weak(was,f);){}
                for(float was=g_pelvisFromEye.load();pl>was&&!g_pelvisFromEye.compare_exchange_weak(was,pl);){}
            }
            if(legs)for(int side=0;side<2;++side) {
                const int hip=h.leg[side][0],knee=h.leg[side][1],foot=h.leg[side][2];
                const V3 a=Pos(before[hip]),b=Pos(before[knee]),z=Pos(before[foot]),now=Pos(newW[hip]);
                framevr::math::Vec end{z.x+shift.x,z.y,z.z+shift.z},bend;
                const V3 pole=Sub(b,a);
                if(framevr::body::Knee({now.x,now.y,now.z},Len(Sub(b,a)),Len(Sub(z,b)),end,{pole.x,pole.y,pole.z},bend)) {
                    const auto base=newW;
                    AimChain(h,hip,knee,foot,{bend.x,bend.y,bend.z},{end.x,end.y,end.z},base,newW);
                    // Keep the animated foot orientation and its children;
                    // crouching changes the knee, not the floor's normal.
                    const V3 at=Pos(newW[foot]);
                    newW[foot]=before[foot];newW[foot].m[12]=at.x;newW[foot].m[13]=at.y;newW[foot].m[14]=at.z;
                    std::vector<char> moved(n,0);moved[foot]=1;Propagate(h,base,newW,moved,foot);
                }
            }
        }
    }
    ReportNeckFollow();
#ifdef D2RVR_DEVELOPER
    if(graft&&!trackedNeckApplied)++g_formLoose;   // drawn at its rest place, not under the eyes
#endif
    // The palm's middle as built: half way from the wrist to the middle knuckle (hand_reach.h), model units.
    auto bindPalm=[&](int side){
        const int kn=h.knuckle[side]>=0?h.knuckle[side]:h.mid[side];
        return kn>=0&&h.hand[side]>=0?.5f*Len(Sub(Pos(h.bind[kn]),Pos(h.bind[h.hand[side]]))):0.f;
    };
    // The T pose's span is a person's shoulders and two arms: the arms reach as far as the player's own from a
    // person's shoulders where the rig's are wider (a grafted form's, the barbarian's 0.27 of his eye height
    // against 0.24): fitted from his own, his arms came out 6% shorter than any other class's.
    const float fitShoulders=h.bindOk&&h.upr[0]>=0&&h.upr[1]>=0?
        framevr::shapeshift::ArmFitShoulders(Len(Sub(Pos(h.bind[h.upr[0]]),Pos(h.bind[h.upr[1]]))),h.eyeY*unitScale):0.f;
    float fitScale[2]={1.f,1.f};
    if(in.mode==2&&in.armSpanM>0&&h.bindOk&&h.upr[0]>=0&&h.upr[1]>=0){
        const float shoulderWidth=fitShoulders;
        for(int side=0;side<2;++side){
            const int u=h.upr[side],l=h.lwr[side],k=h.hand[side];
            if(u<0||l<0||k<0)continue;
            const float length=Len(Sub(Pos(h.bind[l]),Pos(h.bind[u])))+Len(Sub(Pos(h.bind[k]),Pos(h.bind[l])));
            const float palm=bindPalm(side);
            const float scale=framevr::body::ArmScale(h.eyeY,in.userHeadM,in.armSpanM,shoulderWidth,length,palm,graft?.5f:.65f,unitScale);
            fitScale[side]=scale;
            const auto before=newW;const V3 shoulder=Pos(newW[u]);
            std::vector<char> subtree(n,0);subtree[u]=1;
            for(int i=u;i<n;++i){
                if(i!=u&&h.parent[i]>=0)subtree[i]=subtree[h.parent[i]];
                if(subtree[i])framevr::body::ScaleArmBone(newW[i].m,{shoulder.x,shoulder.y,shoulder.z},scale);
            }
            // Preserve palm, fingers and equipment size. Arm skin stretches
            // with the upper/lower bones; only the wrist's position changes.
            for(int row=0;row<3;++row)for(int col=0;col<3;++col)newW[k].m[row*4+col]=before[k].m[row*4+col];
            std::vector<char> handTree(n,0);handTree[k]=1;Propagate(h,before,newW,handTree,k);
        }
    }
    // Hands on the controllers: model units per metre as ControllerPoint hangs them, and whether an arm too short
    // for its controller is drawn longer (hand_reach.h; [arms] stretch) - only with the body under the eyes, where
    // a reach is a reach; a grafted form's arms keep their own extension (Reach).
    const float handsUpm=framevr::body::UnitsPerMetre(h.eyeY>0?h.eyeY:(in.haveEye?in.eyeModel[1]:h.head>=0?Pos(newW[h.head]).y:0.f),
                                                      in.userHeadM,in.scale);
    bool stretchArms=false;
#ifdef D2RVR_NATIVE_OPENXR
    stretchArms=in.armStretch&&in.mode==2&&!graft&&trackedNeckApplied;
    if(in.mode==2&&!h.form&&h.bindOk&&h.upr[0]>=0&&h.lwr[0]>=0&&h.hand[0]>=0&&handsUpm>0) {
        // Once per character, calibration or setting: what the right arm was fitted to (the left is its mirror image).
        static uintptr_t toldSkel=0;static float toldSpan=-1,toldEye=-1,toldAlong=-99;static int toldStretch=-1;
        if(toldSkel!=h.skel||fabsf(toldSpan-in.armSpanM)>1e-4f||fabsf(toldEye-in.userHeadM)>1e-4f||
           fabsf(toldAlong-in.handAlongM)>1e-4f||toldStretch!=int(in.armStretch)) {
            toldSkel=h.skel;toldSpan=in.armSpanM;toldEye=in.userHeadM;toldAlong=in.handAlongM;toldStretch=int(in.armStretch);
            const int u=h.upr[0],l=h.lwr[0],k=h.hand[0];
            const float built=Len(Sub(Pos(h.bind[l]),Pos(h.bind[u])))+Len(Sub(Pos(h.bind[k]),Pos(h.bind[l])));
            int joints=0,at=0;
            for(const auto& f:h.fingers[0])if(!f.bones.empty()&&f.bones[0]==h.mid[0]){
                joints=int(f.bones.size());for(int j=0;j<joints;++j)if(f.bones[size_t(j)]==h.knuckle[0])at=j+1;
            }
            char fitted[160];
            if(in.armSpanM>0)snprintf(fitted,sizeof fitted,"fitted %.3fx to a %.3f m span at %.3f m eyes, shoulder to grip %.3f m measured",
                fitScale[0],in.armSpanM,in.userHeadM,in.armSpanM*.5f-fitShoulders*.5f/handsUpm);
            else snprintf(fitted,sizeof fitted,"as built (no body calibration), eyes %.3f m",in.userHeadM);
            char line[420];snprintf(line,sizeof line,"Frame hand reach: %s rig: arms %s; shoulder to wrist %.3f m drawn (%.3f m as built, shoulders %.3f m apart); "
                "the palm's middle %.1f cm before the wrist (middle knuckle: finger joint %d of %d), on the grip%s%.1f cm; stretch %s",
                h.cls>=0&&h.cls<8?kHeroClasses[h.cls]:"unknown",fitted,built*fitScale[0]/handsUpm,built/handsUpm,fitShoulders/handsUpm,
                bindPalm(0)/handsUpm*100.f,at,joints,in.handAlongM!=0?" moved along the hand ":" ",in.handAlongM*100.f,
                in.armStretch?"on: an arm short of its controller is drawn longer, up to 2x ([arms] stretch=1)":"off: an arm short of its controller leaves the hand short ([arms] stretch=0)");
            framevr::logging::Write(line);
        }
    }
#endif
    // The animation after the turn and proportion fit: the IK's local offsets.
    std::vector<Mat> baseW = newW;   // (the mirror world's while left-handed play is in it, below)
#ifdef D2RVR_NATIVE_OPENXR
    reach::Tally reachTally[2];   // this pose's, for the ten-second line (ReportReach)
#endif

    // Model space: y up, faces +z, its left is +x. The two arms' subtrees are
    // disjoint, and each pass re-derives only its own side.
    for (int side = 0; side < 2; ++side) {
        const int u = h.upr[side], l = h.lwr[side], k = h.hand[side];
        if (in.mode == 1) {
            const V3 S = Pos(newW[u]);
            const float L1 = Len(Sub(Pos(newW[l]), S)), L2 = Len(Sub(Pos(newW[k]), Pos(newW[l])));
            V3 fwd = {0, 0, 1};
            if (turn) fwd = {s, 0, c};
            AimChain(h, u, l, k, Add(S, Scale(fwd, L1)), Add(S, Scale(fwd, L1 + L2)), baseW, newW);
        } else if (in.mode == 2 && (in.handsValid & (1u << side)) && h.head >= 0) {
            V3 T = ControllerPoint(h, side, in, newW, c, s);
            const Wrist wr = PlanWrist(h, side, baseW, in, c, s);
            // The grip point is the middle of the palm; the wrist bone sits that far behind it ([arms] hand_along
            // moves the hand along itself, toward the fingers).
            if (wr.ok) T = Sub(Add(T, Scale(wr.point, in.handAlongM * handsUpm)), wr.palm);
            float stretched = 1.0f;
#ifdef D2RVR_NATIVE_OPENXR
            const V3 S = Pos(newW[u]);
            const float arm = Len(Sub(Pos(newW[l]), S)) + Len(Sub(Pos(newW[k]), Pos(newW[l]))), distance = Len(Sub(T, S));
            if (stretchArms && (stretched = reach::Stretch(distance, arm)) > 1.0f && !StretchArmBones(h, side, stretched, newW, baseW))
                stretched = 1.0f;
#endif
            Reach(h, side, T, turn, c, s, baseW, newW, side==offArm&&in.leftShield, graft, stretched);
#ifdef D2RVR_NATIVE_OPENXR
            if (!graft && trackedNeckApplied) reachTally[side].Add(distance, arm, handsUpm, Len(Sub(Pos(newW[k]), T)) / handsUpm * 100.0f);
#endif
            if (wr.ok) {
                ApplyWrist(newW[k], wr);
                std::vector<char> fromK(n, 0); fromK[k] = 1;
                Propagate(h, baseW, newW, fromK, k);
            }
        } else if (in.lockUpper && h.bindOk) {
            // No controller for it and no animation either: the arm hangs
            // relaxed - down along the side, a little out, elbow a little bent.
            const V3 S = Pos(newW[u]);
            const float L1 = Len(Sub(Pos(newW[l]), S)), L2 = Len(Sub(Pos(newW[k]), Pos(newW[l])));
            V3 out = {side == 0 ? -1.0f : 1.0f, 0, 0}, fwd = {0, 0, 1};
            if (turn) { out = {out.x * c, 0, -out.x * s}; fwd = {s, 0, c}; }
            const V3 E = Add(S, Scale(Norm(Add({0, -1, 0}, Scale(out, 0.12f))), L1));
            const V3 T = Add(E, Scale(Norm(Add(Add({0, -1, 0}, Scale(fwd, 0.35f)), Scale(out, 0.05f))), L2));
            AimChain(h, u, l, k, E, T, baseW, newW);
        }
    }
#ifdef D2RVR_NATIVE_OPENXR
    ReportReach(reachTally, in.armStretch);
#endif

    // Left-handed play, phase 3 (hand_swap_pose.h, MIRROR WORLD): from here to the end of the staff's
    // block the weapon code runs as written - right hand holds, left hand supports - on the reflection
    // of this scene: the arms as just posed carried to their twins, the controllers and the eye with
    // x -> -x and the hands exchanged, the body's turn the other way. The animation (oldW, the grip) is
    // right-handed already and is used as it is. Nothing in between knows; three lines there read
    // mirrorX or itemTurn (what they publish or read is of the real world). Off: none of this runs.
    const bool mirrorWorld = in.leftHandedMirror && in.leftHanded && in.mode == 2;
    Input realIn;
    std::vector<Mat> realW, realBase, enteredW;
    float mirrorX = 1.0f;         // -1 in the mirror world: a head-frame x published from there
    int itemTurn[2] = {-1, -1};   // an attach bone's axis to turn over, when its code knows it (a crossbow's side axis)
    if (mirrorWorld) {
        realIn = in; realW = newW; realBase = baseW;
        handswap::EnterMirror(h.mirror, h.parent, realW, newW);
        handswap::EnterMirror(h.mirror, h.parent, realBase, baseW);
        enteredW = newW;
        std::swap(in.hand[0], in.hand[1]); std::swap(in.rot[0], in.rot[1]); std::swap(in.grip[0], in.grip[1]);
        std::swap(in.handFree[0], in.handFree[1]);
        for (int side = 0; side < 2; ++side) { handswap::MirrorPoint(in.hand[side]); handswap::MirrorQuat(in.rot[side]); }
        in.handsValid = (in.handsValid & ~3u) | ((in.handsValid & 1u) << 1) | ((in.handsValid >> 1) & 1u);
        handswap::MirrorPoint(in.handOffset); handswap::MirrorPoint(in.eyeModel);
        in.yawInModel = -in.yawInModel; s = -s;
        in.leftHanded = false;
        mirrorX = -1.0f;
    }
    // The grip, taken once per weapon while not attacking (see Grip).
    Grip grip;
    AcquireSRWLockShared(&g_gripLock); grip = g_grip; ReleaseSRWLockShared(&g_gripLock);
#ifdef D2RVR_NATIVE_OPENXR
    // A previous weapon's valid cache is not a fallback for this one, even
    // if attacking temporarily prevents learning the new attachment.
    if(grip.type!=in.weaponType||grip.generation!=HeroGen())grip.ok=false;
    if(!in.gunStock||!in.staffFreeLeft||in.mode!=2||!(in.handsValid&1u)) {
        AcquireSRWLockExclusive(&g_staffLock);
        if(g_staff.crossbow.known){g_staff.crossbow.Reset();g_staff.on=g_staff.pressed=false;g_staff.t=0;g_staff.at=0;}
        ReleaseSRWLockExclusive(&g_staffLock);
    }
#endif
    if ((grip.type != in.weaponType || !grip.ok) && !in.attacking && h.weapon[0] >= 0 && h.weapon[1] >= 0 && h.hand[0] >= 0 && h.hand[1] >= 0) {
        // The palms' middles, and each attach bone where it is held: the Warlock's weapon hovers in front of his
        // fingers, turned as the other classes hold theirs (hand_reach.h). Not a shield or a grimoire on the left arm;
        // a bow is brought nearer the palm and keeps its turn. A crossbow has its own way (crossbowHeld, below).
        // Hits, trails and blood read the bone as drawn.
        V3 pw[2];
        for (int side = 0; side < 2; ++side) {
            pw[side] = Pos(oldW[h.hand[side]]);
            if (h.mid[side] >= 0) pw[side] = Scale(Add(pw[side], Pos(oldW[h.mid[side]])), 0.5f);
        }
        const float share = h.form || in.gunStock ? 1.0f : reach::WeaponShare(h.cls);
        const int kind = in.weaponType & 0xFF;   // (the bits above are how and with what it is held)
        // (a staff's or a haft's line through both fists is read from the game's grip where no axis is set for it, or
        // where both hands always hold it: that one keeps its turn)
        const bool shaftKnown = !in.staff || (in.staffFreeLeft && in.shaftAxis != 0);
        const bool turn = share != 1.0f && shaftKnown && kind != D2RVR_TYPE_BOW && kind != D2RVR_TYPE_CROSSBOW && h.mid[0] >= 0 && h.ind[0] >= 0 && h.pnk[0] >= 0;
        grip.floats = turn;
        grip.tipDown = turn && kind == D2RVR_TYPE_DAGGER;
        auto heldAt = [&](int bone, int hand) {
            Mat m = oldW[h.weapon[bone]];
            if (share == 1.0f || (bone == 1 && hand == 1 && (in.leftShield || in.leftNoWeapon))) return m;
            if (turn && hand == 0) {
                const V3 point = Sub(Pos(oldW[h.mid[0]]), Pos(oldW[h.hand[0]])), along = Sub(Pos(oldW[h.ind[0]]), Pos(oldW[h.pnk[0]]));
                reach::TurnInFist(m.m, {point.x, point.y, point.z}, {along.x, along.y, along.z}, grip.tipDown);
                const V3 at = FloatPoint(h, 0, oldW);
                m.m[12] = at.x; m.m[13] = at.y; m.m[14] = at.z;
                return m;
            }
            const V3 p = Pos(m);
            const auto moved = reach::NearPalm({p.x, p.y, p.z}, {pw[hand].x, pw[hand].y, pw[hand].z}, share);
            m.m[12] = moved.x; m.m[13] = moved.y; m.m[14] = moved.z;
            return m;
        };
        // The Warlock's crossbow: drawn on R_weapon_attach, which goes with the right wrist whichever bone the
        // controller's frame below is set on. His animation has it far off that hand; it hovers at the hand instead.
        const bool hoverCrossbow = !h.form && h.cls == reach::WarlockClass && kind == D2RVR_TYPE_CROSSBOW &&
                                   h.mid[0] >= 0 && h.ind[0] >= 0 && h.pnk[0] >= 0;
        auto crossbowHeld = [&] {
            Mat m = oldW[h.weapon[0]];
            auto at = [&](int bone) { const V3 p = Pos(oldW[bone]); return held::V{p.x, p.y, p.z}; };
            reach::HoverCrossbow(m.m, at(h.hand[0]), at(h.mid[0]), at(h.ind[0]), at(h.pnk[0]));
            return m;
        };
        for (int side = 0; side < 2; ++side) {
            grip.game[side] = Mul(oldW[h.weapon[side]], InvAffine(oldW[h.hand[side]]));
            grip.attach[side] = Mul(side == 0 && hoverCrossbow ? crossbowHeld() : heldAt(side, side), InvAffine(oldW[h.hand[side]]));
            grip.scale[side] = Len({grip.attach[side].m[0], grip.attach[side].m[1], grip.attach[side].m[2]});
        }
        grip.hand = grip.scale[0] > 0.7f && grip.scale[1] < 0.3f ? 0 : grip.scale[1] > 0.7f && grip.scale[0] < 0.3f ? 1 : -1;
        const int staffBone = in.staffHandAuto && grip.hand >= 0 ? grip.hand : in.staffHand == 0 ? 0 : 1;
        // held by the right hand alone (freeStaff, below) whichever wrist it hangs on, else by that wrist's
        const Mat staffHeld = heldAt(staffBone, in.staffFreeLeft ? 0 : staffBone);
        for (int side = 0; side < 2; ++side) {
            grip.inStaff[side] = Mul(oldW[h.hand[side]], InvAffine(staffHeld));
            const V3 p = Through(InvAffine(staffHeld), pw[side]);
            grip.palm[side][0] = p.x; grip.palm[side][1] = p.y; grip.palm[side][2] = p.z;
        }
        grip.type = in.weaponType;
        grip.generation=HeroGen();
        grip.ok = true;
        // Legacy placement needed a close animated grip. Native controller
        // placement replaces that position and fixes the stock axis, so the
        // wide idle/swap pose must not prevent learning its attachment. Hidden
        // transitional attachments still wait for a visible pose.
        static Grip goodXbow;
        bool controllerPlaced=false;
#ifdef D2RVR_NATIVE_OPENXR
        controllerPlaced=in.gunFrame&&in.stockAxis!=0&&abs(in.stockAxis)<=3;
#endif
        const float mountScale=grip.scale[in.staffHand==0?0:1];
        if (in.gunStock && !framevr::crossbow::GripCaptureAllowed(Len(Sub(pw[0],pw[1])),controllerPlaced,mountScale)) {
            if (goodXbow.ok && goodXbow.type == in.weaponType&&goodXbow.generation==HeroGen()) grip = goodXbow;
            else grip.ok = false;
        } else if (in.gunStock) {
            goodXbow = grip;
        }
        if (grip.ok) { AcquireSRWLockExclusive(&g_gripLock); g_grip = grip; ReleaseSRWLockExclusive(&g_gripLock); }
    }
    // staff_free_left: the staff goes with the right hand alone, whichever wrist
    // the game hangs it on (the left one, on the sorceress) - held there the way
    // the game's grip has it: the staff relative to the right wrist.
    const int staffSide = in.staffHandAuto && grip.ok && grip.hand >= 0 ? grip.hand : in.staffHand == 0 ? 0 : 1;
    const bool freeStaff = in.staff && in.staffFreeLeft && in.mode == 2 && in.holdGrip && grip.ok && (in.handsValid & 1u) &&
                           h.head >= 0 && h.weapon[staffSide] >= 0;
    // Held weapons sit in that grip, not in this frame's animation (a bow keeps the animation: it draws).
    // Left-handed (in.leftHanded): each attach bone goes to the OTHER wrist, in the mirror image of its own
    // grip (handswap::MirrorGrip). That matrix has the wrong handedness to be drawn; it is put right below,
    // after Weapon Adjust has moved and turned it (the adjustment is then mirrored with it).
    bool swapped[2] = {false, false};
    int swapAxis[2] = {0, 0};
    // An attach bone's own axis that was turned over (-1 none), phase 1's below or phase 3's on the way
    // out of the mirror world: what reads the bone's axes as directions (a blade's line, a staff's
    // casting end, the carry line) reads the mirror image's (Held, below).
    int turnedAxis[2] = {-1, -1};
    // The wrist each attach bone was seated on when that is not its own (left-handed play, phase 1), -1 none:
    // the item is kept there once the wrists are final (hand_swap_pose.h Seat, below).
    int seatedOn[2] = {-1, -1};
    if (in.mode == 2 && in.holdGrip && grip.ok) {
        for (int side = 0; side < 2; ++side) {
            const int wb = h.weapon[side], own = h.hand[side], k = in.leftHanded ? h.hand[side ^ 1] : own;
            if (wb < 0 || k < 0 || own < 0) continue;
            // The game hides what leaves the hand (a thrown weapon, a potion)
            // by shrinking its attach bone: that stays the game's.
            const Mat anim = Mul(oldW[wb], InvAffine(oldW[own]));
            g_attachSize[side].store(Len({anim.m[0], anim.m[1], anim.m[2]}));
            // bothAttach: the holding hand's bone is the weapon's whatever the game does with it -
            // it shrinks it away while it moves the weapon to the other wrist (a great axe while
            // walking): copied shrunk to the other one, the axe vanished (2026-10-06).
            const bool holder = in.bothAttach && side == (freeStaff ? staffSide : in.weaponSide ? 1 : 0);
            Mat seat = grip.attach[side];
            if (in.leftHanded) {
                bow::Mat attach, bindOwn, bindOther, mirrored;
                memcpy(&attach, &grip.attach[side], sizeof attach);
                memcpy(&bindOwn, &h.bind[own], sizeof bindOwn); memcpy(&bindOther, &h.bind[k], sizeof bindOther);
                if (h.bindOk && handswap::MirrorGrip(attach, bindOwn, bindOther, mirrored)) {
                    memcpy(&seat, &mirrored, sizeof seat);
                    // the axis to turn over: the weapon's flat, from the holding palm in the bind pose
                    V3 normal{0, 0, 0};
                    if (const int i = h.ind[side], p = h.pnk[side], m = h.mid[side]; i >= 0 && p >= 0 && m >= 0)
                        normal = Cross(Sub(Pos(h.bind[i]), Pos(h.bind[p])), Sub(Pos(h.bind[m]), Pos(h.bind[own])));
                    const bow::Mat attachBind = bow::Multiply(attach, bindOwn);
                    swapAxis[side] = handswap::TurnAxis(in.leftHandedTurnAxis, handswap::FlatAxis(attachBind, {normal.x, normal.y, normal.z}));
                } else {
                    seat = grip.attach[side ^ 1];   // no bind pose: the other wrist's own attach bone, as the game holds it
                    swapAxis[side] = handswap::TurnAxis(in.leftHandedTurnAxis, 0);
                }
                swapped[side] = true;
            }
            if (Len({anim.m[0], anim.m[1], anim.m[2]}) < 0.3f && !holder) { newW[wb] = Mul(anim, newW[k]); swapped[side] = false; }
            else newW[wb] = freeStaff && side == staffSide ? Mul(InvAffine(grip.inStaff[0]), newW[h.hand[0]]) : Mul(seat, newW[k]);
            if (in.leftHanded && !(freeStaff && side == staffSide)) seatedOn[side] = k;
            std::vector<char> fromWeapon(n, 0);
            fromWeapon[wb] = 1;
            Propagate(h, oldW, newW, fromWeapon, wb);
        }
    }

    // A crossbow is held like a gun: its bone is set in the right controller's own
    // frame - the origin (where the game hangs it) in the middle of the right palm,
    // the stock (the bone axis nearest the line between the palms in the game's
    // grip) where the controller points, the next bone axis along its top.
    // [weapon_crossbow] then turns it about the controller's axes (pitch about its
    // right, yaw about its top, roll about where it points) and moves it along them,
    // cm. Taken from the game's grip, laid along the hand and turned in the bone's
    // own axes, the stock lay askew, the bolts flew along it - to the left - and the
    // crossbow hung from a point beside the hand (2026-10-05). Native OpenXR now
    // resolves the actual held bolt helper for support-hand placement and aim;
    // the historical controller ray remains the fallback for unknown rigs.
    V3 gunF{}, gunU{}, gunR{}, gunAt{}, gunStock{};
    const bool gun = freeStaff && in.gunStock && in.gunFrame && h.hand[0] >= 0 && GunFrame(in, c, s, &gunF, &gunU, &gunR);
    if (gun) {
        const int wb = h.weapon[staffSide];
        Mat staff = newW[wb];
        const V3 inR = {grip.palm[0][0], grip.palm[0][1], grip.palm[0][2]}, inL = {grip.palm[1][0], grip.palm[1][1], grip.palm[1][2]};
        const V3 v = Sub(inL, inR);   // staff frame, from the right palm toward the left one
        const float av[3] = {fabsf(v.x), fabsf(v.y), fabsf(v.z)};
        int ai = av[0] >= av[1] && av[0] >= av[2] ? 0 : av[1] >= av[2] ? 1 : 2;
        float sign = (ai == 0 ? v.x : ai == 1 ? v.y : v.z) < 0.0f ? -1.0f : 1.0f;
        // The grip is taken again from whatever pose the animation has (F11, a weapon
        // change): the line between its palms leaned toward another axis and the model
        // jumped a quarter turn (2026-10-05). [hands] xbow_stock_axis holds it.
        if (in.stockAxis >= -3 && in.stockAxis <= 3 && in.stockAxis != 0) {
            ai = abs(in.stockAxis) - 1;
            sign = in.stockAxis < 0 ? -1.0f : 1.0f;
        }
        g_gunAxis.store((ai + 1) * (int)sign);
        float len[3];
        V3 row[3];
        for (int i = 0; i < 3; ++i) row[i] = {staff.m[i * 4], staff.m[i * 4 + 1], staff.m[i * 4 + 2]};
        for (int i = 0; i < 3; ++i) len[i] = Len(row[i]);
        const float det = Dot(row[0], Cross(row[1], row[2])) < 0.0f ? -1.0f : 1.0f;   // the bone's handedness kept
        const int up = (ai + 1) % 3, third = (ai + 2) % 3;
        if (mirrorWorld) itemTurn[staffSide] = third;   // a crossbow is its own mirror image across its side axis
        row[ai] = Scale(gunF, sign);
        row[up] = gunU;
        row[third] = Scale(Cross(row[(third + 1) % 3], row[(third + 2) % 3]), det);
        // [weapon_crossbow]'s turn, about the controller's axes; the model and the line
        // the bolt and the left hand keep to turn with it.
        const float* a = in.weaponAdj;
        const Mat adj = Mul(Mul(TurnAbout(gunF, a[5]), TurnAbout(gunR, a[3])), TurnAbout(gunU, a[4]));
        const Mat T = adj;
        for (int i = 0; i < 3; ++i) {
            const V3 r = Scale(Norm(RotOnly(row[i], T)), len[i]);
            staff.m[i * 4] = r.x; staff.m[i * 4 + 1] = r.y; staff.m[i * 4 + 2] = r.z;
        }
        // [hands] xbow_line_*: the line alone turned, set by eye onto the model as drawn
        const float* lt = in.lineTurnDeg;
        const Mat line = Mul(Mul(TurnAbout(gunF, lt[2]), TurnAbout(gunR, lt[0])), TurnAbout(gunU, lt[1]));
        gunStock = Norm(RotOnly(RotOnly(gunF, line), adj));
        const float headY = in.haveEye ? in.eyeModel[1] : Pos(newW[h.head]).y;
        const float upm = framevr::body::UnitsPerMetre(h.eyeY>0?h.eyeY:headY, in.userHeadM, in.scale);   // model units per metre
        // Fast to the controller, nothing from the animation: placed by where the game's
        // own right hand held it, it moved with the pose the grip was taken in (its palms
        // 0.80 apart just after taking it, 1.3 standing, 4.5 in a stride - 2026-10-05).
        // The bone's origin in the palm, moved along the controller's axes by
        // [weapon_crossbow] x/y/z until the stock runs through the palm; the line the
        // bolt and the left hand keep to runs from the palm along the stock.
        gunAt = ControllerPoint(h, 0, in, newW, c, s);
        const V3 at = Add(gunAt, Add(Scale(gunR, a[0] * 0.01f * upm), Add(Scale(gunU, a[1] * 0.01f * upm), Scale(gunF, a[2] * 0.01f * upm))));
        staff.m[12] = at.x; staff.m[13] = at.y; staff.m[14] = at.z;
        newW[wb] = staff;
        std::vector<char> fromStaff(n, 0);
        fromStaff[wb] = 1;
        Propagate(h, oldW, newW, fromStaff, wb);
    }

    // A Warlock's bow: in his bow hand as the other classes hold theirs, on the line its arrow leaves along
    // (warlock_bow.h). The grip above has it as his animation hung it in the air. Left-handed, this is the mirror world.
    if (h.cls == reach::WarlockClass && !h.form && in.mode == 2 && in.holdGrip && grip.ok && (in.weaponType & 0xFF) == D2RVR_TYPE_BOW &&
        h.weapon[1] >= 0 && h.hand[1] >= 0 && h.mid[1] >= 0 && h.ind[1] >= 0 && h.pnk[1] >= 0 &&
        g_attachSize[1].load() >= 0.3f) {   // (shrunk away by the game: left so)
        warlockbow::Hold hold;
        AcquireSRWLockShared(&g_bowHoldLock);
        if (g_bowHoldGeneration == HeroGen()) hold = g_bowHold;
        ReleaseSRWLockShared(&g_bowHoldLock);
        const int wb = h.weapon[1];
        const V3 wrist = Pos(newW[h.hand[1]]), knuckle = Pos(newW[h.mid[1]]), along = Sub(Pos(newW[h.ind[1]]), Pos(newW[h.pnk[1]]));
        const Mat was = newW[wb];
        if (warlockbow::Seat(newW[wb].m, {wrist.x, wrist.y, wrist.z}, {knuckle.x, knuckle.y, knuckle.z}, {along.x, along.y, along.z}, true, hold)) {
            std::vector<char> fromWeapon(n, 0);
            fromWeapon[wb] = 1;
            Propagate(h, oldW, newW, fromWeapon, wb);
            static std::atomic<uint32_t> told{0};   // once per hero and way of reading the bow
            if (const uint32_t now = (HeroGen() << 2) | (hold.measured ? 2u : 1u); told.exchange(now) != now) {
                const auto off = [&](bow::Vec d) {   // how far that direction of the bow was from where it is now
                    const V3 v{d.x, d.y, d.z};
                    return acosf(std::clamp(Dot(Norm(RotOnly(v, was)), Norm(RotOnly(v, newW[wb]))), -1.0f, 1.0f)) * 57.2958f;
                };
                char line[320]; snprintf(line, sizeof line, "Frame warlock bow: laid in the bow hand by %s (up %.2f %.2f %.2f, forward %.2f %.2f %.2f on its bone); "
                    "the game's hold pointed it %.0f deg off the arrow's way and leaned it %.0f deg", hold.measured ? "its own rig" : "its bone's axes",
                    hold.up.x, hold.up.y, hold.up.z, hold.forward.x, hold.forward.y, hold.forward.z, off(hold.forward), off(hold.up));
                framevr::logging::Write(line);
            }
        }
    }

    // [weapon_<kind>]: what the game hangs on a wrist (R/L_weapon_attach) sits
    // where its own animation put the hand, not where the controller does - a
    // bow came out a little turned in the fist. Moved and turned in the attach
    // bone's own axes, per kind of weapon, set by eye on the Weapon Adjust tab.
    if (in.mode == 2) {
        const float* a = in.weaponAdj;
        if (held::Adjusts(a)) {
            const float headY = in.haveEye ? in.eyeModel[1] : Pos(newW[h.head >= 0 ? h.head : 0]).y;
            const float upm = framevr::body::UnitsPerMetre(h.eyeY>0?h.eyeY:headY, in.userHeadM, in.scale);   // model units per metre
            float local[16];
            held::AdjustTurn(a, local);   // row-vector rotations about the bone's own axes
            for (int side = 0; side < 2; ++side) {
                const int wb = h.weapon[side], holder = freeStaff && side == staffSide ? 0 : in.leftHanded ? side ^ 1 : side;
                if (wb < 0 || !(in.handsValid & (1u << holder))) continue;
                if(side==1&&in.leftShield)continue;
                if (gun && side == staffSide) continue;   // the crossbow's [weapon_crossbow] is the controller's (above)
                held::Adjust(newW[wb].m, a, local, upm);   // moved along its own axes, turned in its own frame about its own origin
                std::vector<char> fromWeapon(n, 0);
                fromWeapon[wb] = 1;
                Propagate(h, oldW, newW, fromWeapon, wb);
            }
        }
    }

    // Left-handed: the bones seated at the other wrist are mirror images so far. Each gets the handedness
    // the game animates it with (an item on a bone of the wrong one is inside out and culled) by one of
    // its own axes turned over: the item is turned in the hand, not mirrored.
    for (int side = 0; side < 2; ++side) if (swapped[side]) {
        const int wb = h.weapon[side];
        bow::Mat seated, like;
        memcpy(&seated, &newW[wb], sizeof seated); memcpy(&like, h.bindOk ? &h.bind[wb] : &oldW[wb], sizeof like);
        const bool turned = handswap::MatchHandedness(seated, like, swapAxis[side]);
        if (turned) {
            memcpy(&newW[wb], &seated, sizeof seated);
            turnedAxis[side] = swapAxis[side];
            std::vector<char> fromWeapon(n, 0);
            fromWeapon[wb] = 1;
            Propagate(h, oldW, newW, fromWeapon, wb);
        }
        static int told[2] = {-1, -1};   // once per bone and outcome
        if (const int now = (turned ? 1 : 0) | (swapAxis[side] << 1) | ((h.cls + 1) << 4); now != told[side]) {
            told[side] = now;
            char line[200]; snprintf(line, sizeof line, "Frame left-handed: %s seated on the %s wrist, mirrored grip%s (class %d)",
                side == 0 ? "R_weapon_attach (main weapon)" : "L_weapon_attach (off hand)", side == 0 ? "left" : "right",
                turned ? (swapAxis[side] == 2 ? ", its z axis turned over" : swapAxis[side] == 1 ? ", its y axis turned over" : ", its x axis turned over")
                       : ", already of the bone's handedness - nothing turned", h.cls);
            framevr::logging::Write(line);
        }
    }
    // Left-handed: where each item now sits on the wrist that holds it, seated, adjusted and turned. The rig
    // keeps R_weapon_attach under the right wrist, so a later turn of that wrist (the shield's bend stop,
    // below) would carry the main weapon along out of the left hand; it is put back once the wrists are
    // final (handswap::Reseat). The shield's own bone is placed by the shield's block instead.
    handswap::Seat seats[2];
    for (int side = 0; side < 2; ++side)
        if (seatedOn[side] >= 0 && !(side == 1 && in.leftShield)) seats[side] = handswap::SeatOn(h.weapon[side], seatedOn[side], newW);

    // A staff is held in both hands, but the game hangs it on one wrist: with
    // each hand on its own controller the staff went with that one and passed
    // beside the other. It is turned about its grip so that it runs through the
    // other hand as well - where the game's own animation has that hand on it.
    //
    // [hands] staff_free_left turns that round: the right hand holds the staff
    // fast (placed above, with the grip and Weapon Adjust), nothing turns it
    // toward the left. The left hand is free on its controller; with the grip
    // held it goes onto the shaft - in the game's grip round it, slid along it
    // to where the controller is - and eases back off when let go.
    bool leftOnStaff = false;   // its fingers keep the game's grip round the shaft, no fist
    int castingAxis=2; // wand/scepter/orb +Y; staff uses its actual shaft below
    if (freeStaff) {
        const int wb = h.weapon[staffSide], lk = h.hand[1], rk = h.hand[0];
        Mat staff = newW[wb];
        // The shaft is one of the staff bone's own axes - the one nearest the
        // line between the palms in the game's grip (that line itself ran
        // askew: the animation's right hand does not quite sit on the shaft,
        // and the left hand slid along a phantom). It runs through the bone's
        // origin: where the game hangs the staff, in the middle of the fist.
        const V3 inR = {grip.palm[0][0], grip.palm[0][1], grip.palm[0][2]}, inL = {grip.palm[1][0], grip.palm[1][1], grip.palm[1][2]};
        const V3 v = Sub(inL, inR);   // staff frame, from the right palm toward the left one
        const float av[3] = {fabsf(v.x), fabsf(v.y), fabsf(v.z)};
        int ai = av[0] >= av[1] && av[0] >= av[2] ? 0 : av[1] >= av[2] ? 1 : 2;
        float sign = (ai == 0 ? v.x : ai == 1 ? v.y : v.z) < 0.0f ? -1.0f : 1.0f;
        if (in.shaftAxis >= -3 && in.shaftAxis <= 3 && in.shaftAxis != 0) { ai = abs(in.shaftAxis) - 1; sign = in.shaftAxis < 0 ? -1.0f : 1.0f; }
        castingAxis=-(ai+1)*int(sign); // left-hand side toward the casting tip
        const V3 shaftInStaff = {ai == 0 ? sign : 0.0f, ai == 1 ? sign : 0.0f, ai == 2 ? sign : 0.0f};
        V3 axis = Norm(RotOnly(shaftInStaff, staff));   // from the right hand toward the left one
        V3 origin = Pos(staff);
        // A crossbow: the line is its stock as the model lies, from where the right hand
        // holds it - the left hand goes on it, the bolt along it (vrcam HandRay): the
        // model and what shoots and is taken are one ("they must coincide", 2026-10-05).
        if (gun) { axis = gunStock; origin = gunAt; }
#ifdef D2RVR_NATIVE_OPENXR
        if(gun) {
            CrossbowGeometry geometry;
            AcquireSRWLockShared(&g_gunBoneLock);geometry=g_crossbowGeometry;ReleaseSRWLockShared(&g_gunBoneLock);
            if(geometry.hero==self&&geometry.generation==HeroGen()&&geometry.key==uint32_t(in.weaponType)&&
               geometry.at&&GetTickCount64()-geometry.at<=100) {
                // (left-handed: the bolt was captured against the bone as drawn, its side axis turned over)
                Mat drawn=staff;
                if(mirrorWorld){const int t=handswap::ItemTurnAxis(in.leftHandedItemTurn,itemTurn[staffSide]);for(int k=0;k<3;++k)drawn.m[t*4+k]=-drawn.m[t*4+k];}
                const Mat bolt=Mul(geometry.boltToAttach,drawn);framevr::crossbow::Mat model;memcpy(&model,&bolt,sizeof model);
                framevr::crossbow::Line line;
                if(framevr::crossbow::FromBolt(model,line)) {
                    const float headY=in.haveEye?in.eyeModel[1]:Pos(newW[h.head]).y;
                    const float upm=framevr::body::UnitsPerMetre(h.eyeY>0?h.eyeY:headY,in.userHeadM,in.scale);
                    const auto right=ControllerPoint(h,0,in,newW,c,s);
                    const float ahead=std::max(0.f,in.leftStaffAtM);
                    const auto point=framevr::crossbow::Support(line,{right.x,right.y,right.z},ahead,upm);
                    axis={line.direction.x,line.direction.y,line.direction.z};
                    origin=Sub({point.x,point.y,point.z},Scale(axis,ahead*upm));
                }
            }
        }
#endif
        const V3 atR = Through(staff, inR);
        const float tR = gun ? 0.0f : Dot(Sub(atR, origin), axis);   // the right palm, along the shaft
        // A Warlock's shaft hovers off both hands: the left one has it off its own fingers too, never in the palm.
        const bool floats = grip.floats && !gun && lk >= 0 && h.ind[1] >= 0 && h.pnk[1] >= 0 && h.mid[1] >= 0;
        // where the left hand would have the shaft: at its controller, or hovering off its fingers there, the hand
        // turned along the shaft as it is below (so its palm stays on its controller)
        auto leftHolds = [&] {
            const V3 C = ControllerPoint(h, 1, in, newW, c, s);
            if (!floats) return C;
            const V3 palm = Scale(Add(Pos(newW[lk]), Pos(newW[h.mid[1]])), 0.5f);
            return Add(C, RotOnly(Sub(FloatPoint(h, 1, newW), palm), RotBetween(Sub(Pos(newW[h.pnk[1]]), Pos(newW[h.ind[1]])), axis)));
        };
        // A crossbow's palms in the game's grip need not lie along its stock: the gap
        // between them is taken whole (along the stock it could be near nothing, and
        // the left hand would never take it).
        float gap = in.gunStock ? Len(Sub(Through(staff, inL), atR))
                                : fabsf(Dot(Sub(Through(staff, inL), origin), axis) - tR);
        // A shaft laid by [hands] *_shaft_axis: the game's left hand is off it, its gap means
        // nothing - the left slides 1.5 x 30 cm either way of the right fist.
        if (in.shaftAxis != 0 && !in.leftHilt && !gun) {
            const float headY = in.haveEye ? in.eyeModel[1] : Pos(newW[h.head]).y;
            gap = 0.3f * framevr::body::UnitsPerMetre(h.eyeY>0?h.eyeY:headY, in.userHeadM, in.scale);
        }
        if (lk >= 0 && (gap > 0.05f || in.leftHilt)) {
            // [hands] staff_grab_cm: how near the shaft (within its length) the
            // left hand has to be for the grip to take the staff.
            bool inReach = false;
            if (in.handsValid & 2u) {
                const float headY = in.haveEye ? in.eyeModel[1] : Pos(newW[h.head]).y;
                const float upm = framevr::body::UnitsPerMetre(h.eyeY>0?h.eyeY:headY, in.userHeadM, in.scale);   // model units per metre
                auto reaches = [&](V3 C) {
                    // a crossbow is taken at its one place only (leftStaffAtM), a sword's hilt
                    // about its one place (leftHilt), a staff anywhere along it
                    const float t = in.leftStaffAtM >= 0.0f ? tR + in.leftStaffAtM * upm
                                  : in.leftHilt ? tR + std::clamp(Dot(Sub(C, origin), axis) - tR, (in.leftHiltAtM - in.leftHiltSlideM) * upm,
                                                                  (in.leftHiltAtM + in.leftHiltSlideM) * upm)
                                                : std::clamp(Dot(Sub(C, origin), axis), tR - kStaffReach * gap, tR + kStaffReach * gap);
                    return Len(Sub(C, Add(origin, Scale(axis, t)))) <= in.staffGrabM * upm;
                };
                // (a hovering one: the hand on it, or as far off it as it then hovers)
                inReach = reaches(ControllerPoint(h, 1, in, newW, c, s)) || (floats && reaches(leftHolds()));
            }
            const float e = gun ? StaffEase(in.grip[1],inReach,true,(in.handsValid&2u)!=0,uint32_t(in.weaponType),HeroGen())
                               : (in.handsValid & 2u) ? StaffEase(in.grip[1], inReach, false, true, 0, 0, in.grip[0], in.soloStaffGrip) : 1.0f;
            leftOnStaff = e >= 0.5f;
            // Held in both hands, the staff is held between them: it runs from
            // the right fist through the left controller, and the right wrist's
            // own turn no longer swings it. Turned about the shaft's point in the
            // right fist, the right hand with it (so the fist stays round the
            // shaft; its roll about the shaft is still the controller's).
            // Not a crossbow: it points where the right controller does, the left hand only holds it.
            // Nor a two-handed sword: the hands sit a fist apart on its hilt, and the line between
            // the controllers that close turned the blade with every tremor.
            // A hovering shaft runs from where it is off the right fingers to where the left hand would have it,
            // turned with the right hand about that hand's palm: it stays as far off the hand, which stays on its
            // controller. That moves the point it runs from, so it is turned again, less each time.
            if (!gun && !in.leftHilt && e > 0.0f && (in.handsValid & 2u) && rk >= 0) {
              const V3 shaftWas = axis;
              for (int pass = 0; pass < (floats ? 3 : 1); ++pass) {
                const V3 from = Add(origin, Scale(axis, tR)), pR = floats ? Through(staff, inR) : from;
                V3 toL = Sub(leftHolds(), from);
                if (Dot(toL, axis) < 0.0f) toL = Scale(toL, -1.0f);   // the left hand past the right one: the same line
                if (Len(toL) > 0.3f * gap) {
                    const Mat R = RotBetween(axis, Add(Scale(shaftWas, 1.0f - e), Scale(Norm(toL), e)));
                    auto about = [&](Mat& w) {   // turned by R about pR
                        const V3 q = RotOnly(Sub(Pos(w), pR), R);
                        TurnAboutSelf(w, R);
                        w.m[12] = pR.x + q.x; w.m[13] = pR.y + q.y; w.m[14] = pR.z + q.z;
                    };
                    about(staff);
                    Mat rh = newW[rk];
                    about(rh);
                    Reach(h, 0, Pos(rh), turn, c, s, baseW, newW);
                    rh.m[12] = newW[rk].m[12]; rh.m[13] = newW[rk].m[13]; rh.m[14] = newW[rk].m[14];
                    newW[rk] = rh;
                    std::vector<char> fromRight(n, 0);
                    fromRight[rk] = 1;
                    Propagate(h, oldW, newW, fromRight, rk);   // the fingers
                    axis = Norm(RotOnly(shaftInStaff, staff));
                    origin = Pos(staff);
                }
              }
            }
            // Along the shaft as far as the controller's grip point is, within
            // reach of the staff's length either way, and never inside the right
            // fist. No left controller: where the game's grip has the hand.
            float along = gap;
            if (in.leftStaffAtM >= 0.0f) {
                // A crossbow: the left hand holds it at one place - under the stock just
                // behind the bow - it does not slide ("only in one place", 2026-10-05).
                const float headY = in.haveEye ? in.eyeModel[1] : Pos(newW[h.head]).y;
                along = in.leftStaffAtM * framevr::body::UnitsPerMetre(h.eyeY>0?h.eyeY:headY, in.userHeadM, in.scale);
            } else if (in.leftHilt) {
                // A two-handed sword: the left fist next to the right one on the hilt, a little
                // play either way with the controller, never past it.
                const float headY = in.haveEye ? in.eyeModel[1] : Pos(newW[h.head]).y;
                const float upm = framevr::body::UnitsPerMetre(h.eyeY>0?h.eyeY:headY, in.userHeadM, in.scale);   // model units per metre
                along = in.leftHiltAtM * upm;
                if (in.handsValid & 2u)
                    along = std::clamp(Dot(Sub(leftHolds(), origin), axis) - tR,
                                       (in.leftHiltAtM - in.leftHiltSlideM) * upm, (in.leftHiltAtM + in.leftHiltSlideM) * upm);
            } else if (in.handsValid & 2u) {
                along = std::clamp(Dot(Sub(leftHolds(), origin), axis) - tR, -kStaffReach * gap, kStaffReach * gap);
                if (fabsf(along) < 0.3f * gap) along = along < 0.0f ? -0.3f * gap : 0.3f * gap;
            }
            const V3 onShaft = Add(origin, Scale(axis, tR + along));
            // The hand on it: turned only so that the line through its fist lies
            // along the shaft; its roll about the shaft stays the controller's -
            // whole, the fist went round the shaft whenever the right hand
            // twisted the staff. Then moved so the fist's middle (the staff's
            // origin in the game's grip) sits on the shaft.
            const Mat inHand = InvAffine(grip.inStaff[1]);   // staff frame -> the left hand's own
            V3 alongInHand = RotOnly(shaftInStaff, inHand), palmInHand = Through(inHand, {0.0f, 0.0f, 0.0f});
            const Mat freeHand = newW[lk];
            // A two-handed sword hangs on the RIGHT wrist and the game's animation keeps the left
            // hand off it: the bone's origin is in the right fist, half a metre from the left one,
            // and the left hand stood that far off the hilt (2026-10-06). The left hand's own fist
            // instead: the hilt runs through it along the knuckles, index -> little finger (toward
            // the pommel, below the right fist), through the palm's middle (wrist to middle knuckle).
            // The same for every shaft laid by its bone's axis (spear, polearm, axe, mace): the game's
            // left hand is not on it either.
            if ((gun || in.leftHilt || in.shaftAxis != 0) && h.ind[1] >= 0 && h.pnk[1] >= 0 && h.mid[1] >= 0) {
                const Mat toHand = InvAffine(freeHand);
                alongInHand = RotOnly(Sub(Pos(newW[h.pnk[1]]), Pos(newW[h.ind[1]])), toHand);
                palmInHand = Through(toHand, floats ? FloatPoint(h, 1, newW) : Scale(Add(Pos(freeHand), Pos(newW[h.mid[1]])), 0.5f));
            }
            Mat onStaff = freeHand;
            // A support palm can cup the stock from below or rest on top.
            // Aligning its knuckle line as a fist forces a near-180-degree
            // wrist turn underneath. Preserve the tracked orientation instead.
            if(!gun)TurnAboutSelf(onStaff, RotBetween(RotOnly(alongInHand, freeHand), axis));
            // [hands] xbow_left_roll: turned about the shaft on top (a crossbow's stock
            // is held from below, palm up - the controller's own roll left it on the side).
            if (const float deg = in.leftStaffRollDeg; deg != 0.0f) {
                const V3 k = axis;
                const float t = deg * 0.0174532925f, cs = cosf(t), sn = sinf(t), C = 1.0f - cs;
                Mat r{};   // row-vector form of the turn about k
                r.m[0] = cs + k.x * k.x * C;       r.m[1] = k.y * k.x * C + k.z * sn; r.m[2] = k.z * k.x * C - k.y * sn;
                r.m[4] = k.x * k.y * C - k.z * sn; r.m[5] = cs + k.y * k.y * C;       r.m[6] = k.z * k.y * C + k.x * sn;
                r.m[8] = k.x * k.z * C + k.y * sn; r.m[9] = k.y * k.z * C - k.x * sn; r.m[10] = cs + k.z * k.z * C;
                r.m[15] = 1.0f;
                TurnAboutSelf(onStaff, r);
            }
            const V3 palmNow = RotOnly(palmInHand, onStaff);
            onStaff.m[12] = onShaft.x - palmNow.x; onStaff.m[13] = onShaft.y - palmNow.y; onStaff.m[14] = onShaft.z - palmNow.z;
            if(gun) {
                framevr::crossbow::Mat tracked;memcpy(&tracked,&onStaff,sizeof tracked);
                tracked=framevr::crossbow::SupportHand(tracked,{palmInHand.x,palmInHand.y,palmInHand.z},{onShaft.x,onShaft.y,onShaft.z});
                memcpy(&onStaff,&tracked,sizeof onStaff);
            }
            // [hands] left_staff_x/y/z: the hand moved along its own axes (cm at
            // the hero's scale), set by eye until the fist sits round the shaft.
            // [hands] left_hold_pitch/yaw/roll: the hand turned about its own axes, round its point on the
            // shaft - the fist stays on it (Weapon Adjust, every two-handed weapon).
            if (const float* t = in.leftStaffTurnDeg; t[0] != 0.0f || t[1] != 0.0f || t[2] != 0.0f) {
                V3 ax[3];
                for (int r = 0; r < 3; ++r) ax[r] = Norm(V3{onStaff.m[r * 4], onStaff.m[r * 4 + 1], onStaff.m[r * 4 + 2]});
                const Mat R = Mul(Mul(TurnAbout(ax[0], t[0]), TurnAbout(ax[1], t[1])), TurnAbout(ax[2], t[2]));
                const V3 q = RotOnly(Sub(Pos(onStaff), onShaft), R);
                TurnAboutSelf(onStaff, R);
                onStaff.m[12] = onShaft.x + q.x; onStaff.m[13] = onShaft.y + q.y; onStaff.m[14] = onShaft.z + q.z;
            }
            if (const float* o = in.leftStaffOffset; o[0] != 0.0f || o[1] != 0.0f || o[2] != 0.0f) {
                const float headY = in.haveEye ? in.eyeModel[1] : Pos(newW[h.head]).y;
                const float upm = framevr::body::UnitsPerMetre(h.eyeY>0?h.eyeY:headY, in.userHeadM, in.scale);   // model units per metre
                for (int r = 0; r < 3; ++r) {
                    const V3 ax = Norm(V3{onStaff.m[r * 4], onStaff.m[r * 4 + 1], onStaff.m[r * 4 + 2]});
                    onStaff.m[12] += ax.x * o[r] * 0.01f * upm; onStaff.m[13] += ax.y * o[r] * 0.01f * upm; onStaff.m[14] += ax.z * o[r] * 0.01f * upm;
                }
            }
            if (e > 0.0f) {
                const V3 F = Pos(freeHand), O = Pos(onStaff);
                Reach(h, 1, Add(F, Scale(Sub(O, F), e)), turn, c, s, baseW, newW);
                Mat m = BlendRot(freeHand, onStaff, e);
                m.m[12] = newW[lk].m[12]; m.m[13] = newW[lk].m[13]; m.m[14] = newW[lk].m[14];
                newW[lk] = m;
                std::vector<char> fromHand(n, 0);
                fromHand[lk] = 1;
                Propagate(h, oldW, newW, fromHand, lk);   // the fingers
            }
            // The staff where the hands put it: the left wrist re-derived it
            // (the game hangs it under that wrist).
            newW[wb] = staff;
            std::vector<char> fromStaff(n, 0);
            fromStaff[wb] = 1;
            Propagate(h, oldW, newW, fromStaff, wb);
            // For the aim: the shaft from the left hand's side toward the right
            // one, back in the head's turn-only frame (ToModel undone).
            const V3 d = Scale(axis, -1.0f);
            const V3 m = {d.x * c - d.z * s, d.y, d.x * s + d.z * c};
            AcquireSRWLockExclusive(&g_staffLock);
            g_staff.dir[0] = -m.x * mirrorX; g_staff.dir[1] = m.y; g_staff.dir[2] = -m.z;
            g_staff.gap = gap;
            g_staff.at = GetTickCount64();
            ReleaseSRWLockExclusive(&g_staffLock);
            // For [debug]: the stretch of the shaft the left hand may take, from the eye in the
            // head's turn-only frame, metres (a sword's hilt drawn at least 25 cm each way). A
            // crossbow's line is vrcam's HandRay.
            if (!gun) {
                const V3 head = in.haveEye ? V3{in.eyeModel[0], in.eyeModel[1], in.eyeModel[2]} : Pos(newW[h.head]);
                const float upm = framevr::body::UnitsPerMetre(h.eyeY>0?h.eyeY:head.y, in.userHeadM, in.scale);   // model units per metre
                float lo = tR - kStaffReach * gap, hi = tR + kStaffReach * gap;
                if (in.leftHilt) {
                    lo = tR + std::min(-0.25f, in.leftHiltAtM - in.leftHiltSlideM) * upm;
                    hi = tR + std::max(0.25f, in.leftHiltAtM + in.leftHiltSlideM) * upm;
                }
                auto back = [&](V3 p) {
                    const V3 d = Scale(Sub(p, head), 1.0f / upm);
                    const V3 m = {d.x * c - d.z * s, d.y, d.x * s + d.z * c};
                    return V3{-m.x * mirrorX, m.y, -m.z};
                };
                const V3 A = back(Add(origin, Scale(axis, lo))), B = back(Add(origin, Scale(axis, hi)));
                GrabLineOut g{{A.x, A.y, A.z}, {B.x, B.y, B.z}, GetTickCount64()};
                AcquireSRWLockExclusive(&g_gunBoneLock); g_grabLine = g; ReleaseSRWLockExclusive(&g_gunBoneLock);
            }
        }
    // Waiting for a grip must not opt a free support hand into the legacy
    // always-two-handed solver, which has no grip-release path.
    } else if (in.staff && !in.staffFreeLeft && in.mode == 2 && (in.handsValid & 3u) == 3u) {
        const int hold = in.staffHand == 0 ? 0 : 1, wb = h.weapon[hold], other = h.hand[hold ^ 1];
        if (wb >= 0 && other >= 0) {
            auto apply = [](const Mat& m, V3 v) {   // a point through a row-vector matrix
                return V3{v.x * m.m[0] + v.y * m.m[4] + v.z * m.m[8] + m.m[12],
                          v.x * m.m[1] + v.y * m.m[5] + v.z * m.m[9] + m.m[13],
                          v.x * m.m[2] + v.y * m.m[6] + v.z * m.m[10] + m.m[14]};
            };
            // the other hand, in the staff's frame: from the grip once taken, else this frame's animation
            const V3 onStaff = grip.ok ? Pos(grip.inStaff[hold ^ 1]) : apply(InvAffine(oldW[wb]), Pos(oldW[other]));
            const V3 gripAt = Pos(newW[wb]);
            V3 want = Pos(newW[other]);
            // [hands] staff_x/y/z: the point it runs through, moved along the
            // other hand's own axes (cm at the hero's scale), set by eye.
            const float* o = in.staffOffset;
            if (o[0] != 0.0f || o[1] != 0.0f || o[2] != 0.0f) {
                const float headY = in.haveEye ? in.eyeModel[1] : Pos(newW[h.head >= 0 ? h.head : other]).y;
                const float upm = framevr::body::UnitsPerMetre(h.eyeY>0?h.eyeY:headY, in.userHeadM, in.scale);   // model units per metre
                const Mat& m = newW[other];
                for (int r = 0; r < 3; ++r) {
                    const V3 axis = Norm(V3{m.m[r * 4], m.m[r * 4 + 1], m.m[r * 4 + 2]});
                    want = Add(want, Scale(axis, o[r] * 0.01f * upm));
                }
            }
            const V3 now = apply(newW[wb], onStaff);
            if (Len(Sub(now, gripAt)) > 0.05f && Len(Sub(want, gripAt)) > 0.05f) {
                TurnAboutSelf(newW[wb], RotBetween(Sub(now, gripAt), Sub(want, gripAt)));
                std::vector<char> fromWeapon(n, 0);
                fromWeapon[wb] = 1;
                Propagate(h, oldW, newW, fromWeapon, wb);
            }
            // [hands] follow_staff: the wrists turn with the staff, the way the
            // game's animation grips it, whatever the controllers' own turn -
            // a fist round a staff does not twist away from it. Each hand keeps
            // its place; its turn is the animation's, relative to the staff.
            if (in.staffHands) {
                const Mat staff = newW[wb];
                for (const int side : {hold, hold ^ 1}) {
                    const int k = h.hand[side];
                    Mat m = Mul(grip.ok ? grip.inStaff[side] : Mul(oldW[k], InvAffine(oldW[wb])), staff);
                    m.m[12] = newW[k].m[12]; m.m[13] = newW[k].m[13]; m.m[14] = newW[k].m[14];
                    newW[k] = m;
                    std::vector<char> fromHand(n, 0);
                    fromHand[k] = 1;
                    Propagate(h, oldW, newW, fromHand, k);   // the fingers
                }
                // the staff stays where it was put (through both hands, Weapon Adjust)
                newW[wb] = staff;
                std::vector<char> fromStaff(n, 0);
                fromStaff[wb] = 1;
                Propagate(h, oldW, newW, fromStaff, wb);
            }
        }
    }

    // Left-handed play, phase 3: out of the mirror world. What the code above posed there comes back
    // reflected - the arms it moved carried to their twins, the weapon hand's fingers onto the left
    // hand - and each attach bone, a mirror image as it comes back, gets the handedness the game
    // animates it with by one of its own axes turned over (an item on a mirrored bone is inside out and
    // culled): the axis the item is its own mirror image across, so it looks mirrored, not turned.
    if (mirrorWorld) {
        std::vector<Mat> mirrored;
        mirrored.swap(newW); newW.swap(realW);
        handswap::LeaveMirror(h.mirror, h.parent, enteredW, mirrored, newW);
        baseW.swap(realBase);
        in = realIn; s = -s; mirrorX = 1.0f;
        for (int side = 0; side < 2; ++side) {
            const int wb = h.weapon[side];
            if (wb < 0) continue;
            // Held in the right fist of the mirror world whichever wrist the game hangs it on (freeStaff),
            // else on its own wrist: the item in that hand's frame, and that hand's palm in the bind pose.
            const bool inFist = freeStaff && side == staffSide;
            const int holder = inFist ? 0 : side;
            int chosen = itemTurn[side];
            bool fromRig = false;
            if (chosen < 0 && !inFist && side == 1 && !strcmp(in.leftHandedKind, "bow"))
                if (const uint32_t known = g_bowPlaneAxis.load(std::memory_order_relaxed); (known & 3u) && (known >> 2) == (HeroGen() & 0x3FFFFFFFu)) {
                    chosen = int(known & 3u) - 1; fromRig = true;   // across the bow's own plane, as its rig has it
                }
            if (chosen < 0) {
                chosen = 0;
                const int k = h.hand[holder], i = h.ind[holder], p = h.pnk[holder], m = h.mid[holder];
                if (grip.ok && k >= 0 && i >= 0 && p >= 0 && m >= 0) {
                    const Mat rel = inFist ? InvAffine(grip.inStaff[0]) : grip.attach[side];
                    const V3 normal = Cross(Sub(Pos(h.bind[i]), Pos(h.bind[p])), Sub(Pos(h.bind[m]), Pos(h.bind[k])));
                    // a shaft's own axis never: turned over, the weapon would point backwards
                    chosen = handswap::SymmetryAxis(handswap::ToBow(Mul(rel, h.bind[k])), {normal.x, normal.y, normal.z}, inFist && !gun ? abs(castingAxis) - 1 : -1);
                }
            }
            chosen = handswap::ItemTurnAxis(in.leftHandedItemTurn, chosen);
            bow::Mat seated = handswap::ToBow(newW[wb]);
            const bool turned = handswap::MatchHandedness(seated, handswap::ToBow(h.bind[wb]), chosen);
            if (turned) {
                handswap::FromBow(seated, newW[wb]);
                turnedAxis[side] = chosen;
                std::vector<char> fromWeapon(n, 0);
                fromWeapon[wb] = 1;
                Propagate(h, oldW, newW, fromWeapon, wb);
            }
            static int told[2] = {-1, -1};   // once per bone, kind and outcome
            const int shown = Len({newW[wb].m[0], newW[wb].m[1], newW[wb].m[2]}) >= 0.3f ? 1 : 0;   // the game shrinks the bone that holds nothing
            if (const int now = int((uint32_t(turned ? 1 : 0) | uint32_t(chosen << 1) | uint32_t(shown << 3) | (inFist ? 16u : 0u) | (gun ? 32u : 0u) | (fromRig ? 0x8000u : 0u) | (uint32_t(h.cls + 1) << 6)) ^
                                    (uint32_t(in.weaponType) * 2654435761u)) & 0x7FFFFFFF; now != told[side]) {
                told[side] = now;
                const char* wrist = inFist ? "left" : side == 0 ? "left" : "right";   // the mirror world's right fist is the left hand
                const char* why = in.leftHandedItemTurn >= 1 && in.leftHandedItemTurn <= 3 ? "set by [hands] left_handed_*_turn_axis"
                                : fromRig ? "across the bow's plane, from its rig" : itemTurn[side] >= 0 ? "the crossbow's side axis"
                                : "nearest the holding palm's normal";
                char line[400]; snprintf(line, sizeof line, "Frame left-handed: %s MIRRORED - %s %s on the %s wrist%s%s%s; mirror image of the right-handed pose%s (%s) "
                    "(class %d, wrists' bind joints %.3f model units from mirror images)", in.leftHandedKind,
                    side == 0 ? "R_weapon_attach" : "L_weapon_attach", shown ? "seated" : "(holds nothing now)", wrist,
                    inFist ? (gun ? ", the stock in the LEFT controller's frame, the right hand supports it with its grip"
                                  : ", the LEFT hand drives it, the right hand takes the shaft with its grip") : "",
                    !inFist && side == 1 && !strcmp(in.leftHandedKind, "bow") ? " (the bow: held by the RIGHT hand, the left draws the string)" : "",
                    in.bothAttach && !inFist ? " (both hands on it)" : "",
                    turned ? (chosen == 2 ? ", its z axis turned over" : chosen == 1 ? ", its y axis turned over" : ", its x axis turned over")
                           : ", already of the bone's handedness - nothing turned", why, h.cls, h.mirror.asymmetry);
                framevr::logging::Write(line);
            }
        }
    }
    // An attach bone as its mirror image has it (turnedAxis), its +Y toward the item's point: for directions read off its axes.
    auto Held = [&](int side) {
        Mat m = newW[h.weapon[side]];
        if (const int t = turnedAxis[side]; t >= 0) for (int k = 0; k < 3; ++k) m.m[t * 4 + k] = -m.m[t * 4 + k];
        // What reads it takes +Y as the way to the point: a Warlock's dagger has it on -Y.
        if (side == 0 && in.mode == 2 && in.holdGrip && grip.ok && grip.tipDown) for (int k = 4; k < 7; ++k) m.m[k] = -m.m[k];
        return m;
    };

    // Forearm twist: the hand alone turned with the controller, so a turned
    // wrist left the sleeve, bracer and shield facing the old way. The forearm
    // takes a share of the twist the hand has about it - measured against the
    // hand as the animation holds it on that forearm - turned about its own
    // length at the elbow. The hand and all it holds keep exactly the pose the
    // controller gave them.
    if (in.mode == 2 && in.forearmTwist) {
        // One hand axis can lie nearly along the forearm and then swings wildly
        // (the arm twisted ~90 degrees and pinched the elbow): instead two
        // directions square to the forearm are carried from the held hand to
        // the real one, and their mean turn about the forearm is the twist.
        constexpr float kShare = 0.6f, kMaxTurn = 1.0f;   // radians the forearm may turn
        for (int side = 0; side < 2; ++side) {
            const int l = h.lwr[side], k = h.hand[side];
            if (l < 0 || k < 0 || !(in.handsValid & (1u << side))) continue;
            const V3 axis = Norm(Sub(Pos(newW[k]), Pos(newW[l])));
            const Mat held = Mul(Mul(baseW[k], InvAffine(baseW[l])), newW[l]);   // the hand untwisted on this forearm
            V3 heldAx[3], nowAx[3];
            for (int r = 0; r < 3; ++r) {
                heldAx[r] = Norm({held.m[r * 4], held.m[r * 4 + 1], held.m[r * 4 + 2]});
                nowAx[r] = Norm({newW[k].m[r * 4], newW[k].m[r * 4 + 1], newW[k].m[r * 4 + 2]});
            }
            const V3 p = Norm(Cross(axis, fabsf(axis.y) < 0.9f ? V3{0, 1, 0} : V3{1, 0, 0}));
            const V3 q = Cross(axis, p);
            auto carry = [&](V3 v) {   // v as the held hand has it, where the real hand has it
                V3 out{0, 0, 0};
                for (int r = 0; r < 3; ++r) out = Add(out, Scale(nowAx[r], Dot(v, heldAx[r])));
                return out;
            };
            const V3 p2 = carry(p), q2 = carry(q);
            float twist = atan2f(Dot(Add(Cross(p, p2), Cross(q, q2)), axis), Dot(p, p2) + Dot(q, q2));
            if (!std::isfinite(twist)) continue;
            // Near half a turn (the wrist turned up to read the map) the reading
            // wraps from +180 to -180 degrees and the forearm flipped between its limits.
            // Keep the reading continuous with the last frame's, and ease into
            // the limit instead of stopping hard at it.
            static float lastTwist[2] = {0.0f, 0.0f};
            constexpr float kTau = 6.2831853f;
            while (twist - lastTwist[side] > kTau * 0.5f) twist -= kTau;
            while (twist - lastTwist[side] < -kTau * 0.5f) twist += kTau;
            twist = std::clamp(twist, -kTau * 0.75f, kTau * 0.75f);   // a real wrist goes no further
            lastTwist[side] = twist;
            if (fabsf(twist) < 0.01f) continue;
            const float t = kMaxTurn * tanhf(kShare * twist / kMaxTurn);
            const V3 a = p;
            const Mat R = RotBetween(a, Add(Scale(a, cosf(t)), Scale(Cross(axis, a), sinf(t))));
            // keep the hand's whole subtree as posed; turn the forearm and re-derive
            // only its other children (twist helpers, armor pieces)
            std::vector<char> handTree(n, 0); handTree[k] = 1;
            for (int i = k + 1; i < n; ++i) if (h.parent[i] >= 0 && handTree[h.parent[i]]) handTree[i] = 1;
            const auto before = newW;
            TurnAboutSelf(newW[l], R);
            std::vector<char> fromL(n, 0); fromL[l] = 1;
            Propagate(h, before, newW, fromL, l);
            for (int i = 0; i < n; ++i) if (handTree[i]) newW[i] = before[i];
        }
    }

#ifdef D2RVR_NATIVE_OPENXR
    // A shield has its own left-wrist attachment. Taking it from a random
    // combat animation or applying the sword/bow adjustment makes it orbit
    // the forearm. The bind relationship follows the final tracked wrist.
    bool shieldFollowed=false;
    // Left-handed: the turn taking the shield's bone back to its mirror image (shield::PlaceAcross), for its
    // contact capsule and guard, as Held is for a weapon; identity otherwise.
    Mat shieldMirror{};shieldMirror.m[0]=shieldMirror.m[5]=shieldMirror.m[10]=shieldMirror.m[15]=1.0f;
    struct {int bone=-1,side=1;float heldBack=0,bend=-1;shield::Frame frame;} seatTrace;   // for [debug] shield_trace
    if(in.mode==2&&in.leftHanded&&in.leftShield&&(in.handsValid&1u)&&h.bindOk&&h.weapon[1]>=0&&h.hand[0]>=0&&h.hand[1]>=0) {
        // Left-handed play: the shield on the RIGHT forearm. Its bones (L_weapon_attach under the left
        // wrist, shield_attach under the left forearm) are authored on the left arm, so each is carried
        // across in the arms' own frames (joint positions only, as right-handed): the bind frame is the
        // left arm's, the frame now the right arm's built the same anatomical way, which is its mirror
        // image; shield::PlaceAcross puts the bone where the mirror has it and turns the shield there
        // (in.leftHandedShieldTurn), since a mirrored bone cannot be drawn. The same settings apply
        // (Shield wrist turn, Shield roll, Grip / Out / Up), each meaning the same direction on this arm,
        // and the wrist has the left arm's bend stop (shield::WristStop).
        const int wb=h.weapon[1],sa=h.shieldAttach;
        const int bl=h.lwr[1],bk=h.hand[1],bi=h.ind[1],bp=h.pnk[1],bm=h.mid[1];        // the bind pose's arm: the left
        const int l=h.lwr[0],k=h.hand[0],ki=h.ind[0],kp=h.pnk[0];                      // the arm that carries it now
        const Mat animated=Mul(oldW[wb],InvAffine(oldW[bk]));
        const bool joints=bl>=0&&bi>=0&&bp>=0&&bm>=0&&l>=0&&ki>=0&&kp>=0;
        bool placedAny=false;
        if(Len({animated.m[0],animated.m[1],animated.m[2]})>=.3f&&joints) {
            auto bv=[](V3 v){return bow::Vec{v.x,v.y,v.z};};
            // the shield's side of the forearm, from the bind pose (as StopShieldWrist decides it)
            int side=1;
            if(sa>=0) {
                const V3 back=RotOnly(Cross(Sub(Pos(h.bind[bi]),Pos(h.bind[bp])),Sub(Pos(h.bind[bm]),Pos(h.bind[bk]))),InvAffine(h.bind[bk]));
                const V3 fb=Norm(Sub(Pos(h.bind[bk]),Pos(h.bind[bl]))),ob=Sub(Pos(h.bind[sa]),Pos(h.bind[bl]));
                const V3 off=Sub(ob,Scale(fb,Dot(ob,fb)));
                side=Len(off)>.05f*Len(Sub(Pos(h.bind[bk]),Pos(h.bind[bl])))&&Dot(off,RotOnly(back,h.bind[bk]))<0?-1:1;
            }
            // The wrist's bend stop, before the shield takes the hand's turn (StopShieldWrist on the left
            // arm): the back of the right hand, from its knuckles - the mirror image of the left one's, so
            // the cross product the other way round - eased into where the hand lies straight on the forearm.
            if(const int km=h.mid[0];km>=0) {
                const V3 back=RotOnly(Cross(Sub(Pos(h.bind[km]),Pos(h.bind[k])),Sub(Pos(h.bind[ki]),Pos(h.bind[kp]))),InvAffine(h.bind[k]));
                const Mat rigid=Mul(Mul(h.bind[k],InvAffine(h.bind[l])),newW[l]);
                const V3 now=Norm(RotOnly(back,newW[k])),stop=Norm(RotOnly(back,rigid)),f=Norm(Sub(Pos(newW[k]),Pos(newW[l])));
                bow::Vec letGo;
                seatTrace.heldBack=shield::WristStop(bv(now),bv(stop),bv(f),letGo);
                if(seatTrace.heldBack>0) {
                    const auto before=newW;
                    TurnAboutSelf(newW[k],RotBetween(now,V3{letGo.x,letGo.y,letGo.z}));
                    std::vector<char> fromK(n,0);fromK[k]=1;Propagate(h,before,newW,fromK,k);   // fingers, the main weapon's bone
                }
            }
            const float handed=shield::Handed(bv(Pos(h.bind[bl])),bv(Pos(h.bind[bk])),bv(Pos(h.bind[bi])),bv(Pos(h.bind[bp])),bv(Pos(h.bind[bm])),side);
            const shield::Frame bindFrame=shield::ArmFrame(bv(Pos(h.bind[bl])),bv(Pos(h.bind[bk])),bv(Pos(h.bind[bi])),bv(Pos(h.bind[bp])),handed);
            // the right arm, the mirror's way: the opposite turn from Cross(up, along) to out
            const shield::Frame bindOther=shield::ArmFrame(bv(Pos(h.bind[l])),bv(Pos(h.bind[k])),bv(Pos(h.bind[ki])),bv(Pos(h.bind[kp])),-handed);
            bow::Mat wristBind,wristNow;
            memcpy(&wristBind,&h.bind[k],sizeof wristBind);memcpy(&wristNow,&newW[k],sizeof wristNow);
            const shield::Frame wristFrame=shield::Carry(bindOther,wristBind,wristNow);
            const shield::Frame strapped=shield::ArmFrame(bv(Pos(newW[l])),bv(Pos(newW[k])),bv(Pos(newW[ki])),bv(Pos(newW[kp])),-handed);
            const shield::Frame frame=shield::Roll(shield::Blend(strapped,wristFrame,in.shieldFollowPct/shield::kFollowMaxPct),in.shieldRollDeg);
            const V3 bindRow{h.bind[bk].m[0],h.bind[bk].m[1],h.bind[bk].m[2]},handRow{newW[k].m[0],newW[k].m[1],newW[k].m[2]};
            auto across=[&](int bone,const shield::Frame& now) {
                bow::Mat bind,result;memcpy(&bind,&h.bind[bone],sizeof bind);
                bow::Mat mirror;
                if(!shield::PlaceAcross(bind,bindFrame,bv(Pos(h.bind[bk])),Len(bindRow),now,bv(Pos(newW[k])),Len(handRow),in.leftHandedShieldTurn,result,&mirror))return false;
                if(bone==(sa>=0?sa:wb))memcpy(&shieldMirror,&mirror,sizeof shieldMirror);
                const auto before=newW;memcpy(&newW[bone],&result,sizeof result);
                std::vector<char> moved(n,0);moved[bone]=1;Propagate(h,before,newW,moved,bone);
                return true;
            };
            if(bindFrame.ok&&frame.ok&&across(wb,wristFrame.ok?wristFrame:frame)) {
                placedAny=shieldFollowed=true;
                if(sa>=0&&sa!=wb&&across(sa,frame)) {
                    const auto beforeAttach=newW;
                    const float units=Len(Sub(Pos(newW[k]),Pos(newW[l])));   // this model's forearm, ~0.26 m on an adult
                    const bow::Vec move=shield::Offset(frame.along,frame.out,frame.up,in.shieldGripCm,in.shieldOutCm,in.shieldUpCm,units/0.26f);
                    newW[sa].m[12]+=move.x;newW[sa].m[13]+=move.y;newW[sa].m[14]+=move.z;
                    {   // steadied as on the left arm (shield_steady.h), its own filter
                        static steady::Filter steadied;static LARGE_INTEGER last{};
                        static LARGE_INTEGER freq{};if(!freq.QuadPart)QueryPerformanceFrequency(&freq);
                        LARGE_INTEGER now;QueryPerformanceCounter(&now);
                        const float dt=last.QuadPart?float(double(now.QuadPart-last.QuadPart)/double(freq.QuadPart)):0.f;
                        last=now;
                        bow::Mat m;memcpy(&m,&newW[sa],sizeof m);
                        steadied.Apply(m,dt,std::max(1e-4f,units)/26.f,steady::Shield);
                        memcpy(&newW[sa],&m,sizeof m);
                    }
                    seatTrace.bone=sa;seatTrace.side=side;seatTrace.frame=frame;
                    std::vector<char> movedAttach(n,0);movedAttach[sa]=1;Propagate(h,beforeAttach,newW,movedAttach,sa);
                }
            }
        }
        static int told=-1;   // once per outcome and class
        if(const int now=(placedAny?1:0)|(joints?2:0)|(in.leftHandedShieldTurn<<2)|((h.cls+1)<<5);now!=told) {
            told=now;
            char line[220];snprintf(line,sizeof line,"Frame left-handed: shield %s (class %d%s)",
                placedAny?(in.leftHandedShieldTurn==2?"on the right forearm, turned over its up axis":in.leftHandedShieldTurn==1?"on the right forearm, turned over its out axis":
                           "on the right forearm, face out, turned end for end along the arm"):"NOT placed on the right forearm - it stays where the game animates it",
                h.cls,joints?"":"; the rig has no knuckle joints to build the arm's frame from");
            framevr::logging::Write(line);
        }
    }
    if(in.mode==2&&!in.leftHanded&&in.leftShield&&(in.handsValid&2u)&&h.bindOk&&h.weapon[1]>=0&&h.hand[1]>=0) {
        const int wb=h.weapon[1],hand=h.hand[1];
        int side=1;const float heldBack=StopShieldWrist(h,newW,&side);   // before the shield takes the hand's turn
        bow::Mat wristBind,shieldBind,wristNow,result;
        memcpy(&wristBind,&h.bind[hand],sizeof wristBind);
        memcpy(&shieldBind,&h.bind[wb],sizeof shieldBind);
        memcpy(&wristNow,&newW[hand],sizeof wristNow);
        const Mat animated=Mul(oldW[wb],InvAffine(oldW[hand]));
        if(Len({animated.m[0],animated.m[1],animated.m[2]})>=.3f&&
           shield::Follow(wristBind,shieldBind,wristNow,result)) {
            const auto before=newW;memcpy(&newW[wb],&result,sizeof result);
            std::vector<char> moved(n,0);moved[wb]=1;Propagate(h,before,newW,moved,wb);
            shieldFollowed=true;
            // The visible shield hangs on shield_attach, a FOREARM child. It is
            // placed in the arm's own frame (shield::ArmFrame - joint positions,
            // never a bone's axes, so every slider means the same direction on
            // every class): VR Settings > Gameplay > Shield > Shield wrist turn blends it from
            // strapped to the forearm (0%, the wrist's bend ignored) to turning
            // with the hand (100%, the original wrist attach), then the resting
            // roll (Shield roll) turns it about the forearm, and
            // Grip / Out / Up move it - a big shield's straps are far from its
            // attach bone - scaled by this model's forearm (~0.26 m on an adult).
            const int sa=h.shieldAttach,l=h.lwr[1],ki=h.ind[1],kp=h.pnk[1],km=h.mid[1];bow::Mat attachBind,attachNow;
            if(sa>=0&&sa!=wb&&l>=0) {
                memcpy(&attachBind,&h.bind[sa],sizeof attachBind);
                auto bv=[](V3 v){return bow::Vec{v.x,v.y,v.z};};
                shield::Frame bindFrame,wristFrame,strapped,frame;
                if(ki>=0&&kp>=0&&km>=0) {
                    const float handed=shield::Handed(bv(Pos(h.bind[l])),bv(Pos(h.bind[hand])),bv(Pos(h.bind[ki])),bv(Pos(h.bind[kp])),bv(Pos(h.bind[km])),side);
                    bindFrame=shield::ArmFrame(bv(Pos(h.bind[l])),bv(Pos(h.bind[hand])),bv(Pos(h.bind[ki])),bv(Pos(h.bind[kp])),handed);
                    wristFrame=shield::Carry(bindFrame,wristBind,wristNow);
                    strapped=shield::ArmFrame(bv(Pos(newW[l])),bv(Pos(newW[hand])),bv(Pos(newW[ki])),bv(Pos(newW[kp])),handed);
                    frame=shield::Roll(shield::Blend(strapped,wristFrame,in.shieldFollowPct/shield::kFollowMaxPct),in.shieldRollDeg);
                }
                const V3 handRow{newW[hand].m[0],newW[hand].m[1],newW[hand].m[2]},bindRow{h.bind[hand].m[0],h.bind[hand].m[1],h.bind[hand].m[2]};
                const bool placed=frame.ok&&shield::Place(attachBind,bindFrame,bv(Pos(h.bind[hand])),Len(bindRow),frame,bv(Pos(newW[hand])),Len(handRow),attachNow);
                if(placed||shield::Follow(wristBind,attachBind,wristNow,attachNow)) {   // no knuckles: the wrist attach, unmoved
                    const auto beforeAttach=newW;memcpy(&newW[sa],&attachNow,sizeof attachNow);
                    if(placed) {
                        const float units=Len(Sub(Pos(newW[hand]),Pos(newW[l])));   // this model's forearm, ~0.26 m on an adult
                        const bow::Vec move=shield::Offset(frame.along,frame.out,frame.up,in.shieldGripCm,
                                                           in.shieldOutCm,in.shieldUpCm,units/0.26f);
                        newW[sa].m[12]+=move.x;newW[sa].m[13]+=move.y;newW[sa].m[14]+=move.z;
                    }
                    // Steadied last of all (shield_steady.h): the controller's tremor
                    // shook the shield; dead zones drop it, real moves pass at once. The guard pose
                    // blocking reads is this bone, so it is the steady one too.
                    {
                        static steady::Filter steadied;static LARGE_INTEGER last{};
                        static LARGE_INTEGER freq{};if(!freq.QuadPart)QueryPerformanceFrequency(&freq);
                        LARGE_INTEGER now;QueryPerformanceCounter(&now);
                        const float dt=last.QuadPart?float(double(now.QuadPart-last.QuadPart)/double(freq.QuadPart)):0.f;
                        last=now;
                        bow::Mat m;memcpy(&m,&newW[sa],sizeof m);
                        steadied.Apply(m,dt,std::max(1e-4f,Len(Sub(Pos(newW[hand]),Pos(newW[l]))))/26.f,steady::Shield);   // forearm ~26 cm
                        memcpy(&newW[sa],&m,sizeof m);
                        static bool told=false;
                        if(!told){told=true;char line[120];snprintf(line,sizeof line,"Frame shield steady: on (dead zones %.1f degree and %.1f mm)",steady::Shield.angleDeadDeg,steady::Shield.moveDeadCm*10);framevr::logging::Write(line);}
                    }
                    seatTrace.bone=sa;seatTrace.side=side;seatTrace.heldBack=heldBack;seatTrace.frame=placed?frame:shield::Frame{};
                    if(in.shieldTrace){bow::Vec axis;float angle;seatTrace.bend=shield::TurnBetween(strapped,wristFrame,axis,angle)?angle*57.2958f:-1;}
                    std::vector<char> movedAttach(n,0);movedAttach[sa]=1;Propagate(h,beforeAttach,newW,movedAttach,sa);
                }
            }
        }
    }
#endif
    // Left-handed: each item back where it was seated on the wrist that holds it (handswap::Reseat). The right
    // wrist's bend stop under a shield turned the right hand - and, through the rig, the main weapon in the
    // LEFT hand with it, about the right wrist, by the stop's angle. Says, at once and then at most every
    // 30 s, how often and how far an item was put back.
    for (int side = 0; side < 2; ++side) {
        const int wb = seats[side].bone;
        if (wb < 0) continue;
        const Mat was = newW[wb];
        if (!handswap::Reseat(seats[side], h.parent, newW)) continue;
        static float mostDeg[2] = {}, mostCm[2] = {};   // the largest correction since the last line
        static unsigned count[2] = {};
        static ULONGLONG toldAt[2] = {};
        const float headY = in.haveEye ? in.eyeModel[1] : Pos(newW[h.head >= 0 ? h.head : 0]).y;
        const float upm = framevr::body::UnitsPerMetre(h.eyeY>0?h.eyeY:headY, in.userHeadM, in.scale);
        bow::Mat a, b; memcpy(&a, &was, sizeof a); memcpy(&b, &newW[wb], sizeof b);
        const float deg = shield::TurnDeg(a, b), cm = upm > 0 ? Len(Sub(Pos(was), Pos(newW[wb]))) * 100.0f / upm : 0.0f;
        if (deg < 0.05f && cm < 0.05f) continue;   // the rounding of being put back where it was
        ++count[side]; mostDeg[side] = std::max(mostDeg[side], deg); mostCm[side] = std::max(mostCm[side], cm);
        if (const ULONGLONG now = GetTickCount64(); now - toldAt[side] >= 30000) {
            toldAt[side] = now;
            char line[260]; snprintf(line, sizeof line, "Frame left-handed: %s kept in the %s hand - put back %u times (at most %.1f deg, %.1f cm) "
                "after the other wrist turned under it (the shield's bend stop) (class %d)", side == 0 ? "main weapon" : "off-hand item",
                side == 0 ? "left" : "right", count[side], mostDeg[side], mostCm[side], h.cls);
            framevr::logging::Write(line);
            count[side] = 0; mostDeg[side] = mostCm[side] = 0;
        }
    }
    // The forearms as they will be drawn, for FlatVR (g_forearm): the same
    // head point and scale the hands were placed with, undone.
    if (h.head >= 0) {
        const V3 head = in.haveEye ? V3{in.eyeModel[0], in.eyeModel[1], in.eyeModel[2]} : Pos(newW[h.head]);
        const float upm = framevr::body::UnitsPerMetre(h.eyeY>0?h.eyeY:head.y, in.userHeadM, in.scale);
        for (int side = 0; side < 2; ++side) {
            const int l = h.lwr[side], k = h.hand[side];
            if (l < 0 || k < 0 || upm <= 0.0f) continue;
            const V3 E = Pos(newW[l]), W = Pos(newW[k]);
            const V3 axis = Norm(Sub(W, E));
            V3 across{0, 0, 0};
            if (const int i = h.ind[side], p = h.pnk[side]; i >= 0 && p >= 0) {
                // The way the palm faces, square to the forearm: from the
                // knuckles' line (pinky -> index), which a bending wrist turns
                // about and so leaves alone - only the forearm's own twist
                // turns it. As Fist works the palm out, the forearm in place
                // of wrist -> middle knuckle. (The hand's axis most square to
                // the forearm, picked afresh each frame, swapped for another
                // as the wrist bent: the toolbar jumped onto the arm's edge.)
                V3 line = Sub(Pos(newW[i]), Pos(newW[p]));
                const float d = Dot(line, axis);
                line = V3{line.x - axis.x * d, line.y - axis.y * d, line.z - axis.z * d};
                across = Norm(Scale(Cross(axis, line), side == 0 ? -1.0f : 1.0f));
            } else {
                float best = 2.0f;
                for (int r = 0; r < 3; ++r) {   // no knuckles: the hand's axis most square to the forearm
                    const V3 a = Norm(V3{newW[k].m[r * 4], newW[k].m[r * 4 + 1], newW[k].m[r * 4 + 2]});
                    if (std::fabs(Dot(a, axis)) < best) { best = std::fabs(Dot(a, axis)); across = a; }
                }
                const float d = Dot(across, axis);
                across = Norm(V3{across.x - axis.x * d, across.y - axis.y * d, across.z - axis.z * d});
            }
            ForearmOut f{};
            FromModel(V3{(E.x - head.x) / upm, (E.y - head.y) / upm, (E.z - head.z) / upm}, c, s, f.elbow);
            FromModel(V3{(W.x - head.x) / upm, (W.y - head.y) / upm, (W.z - head.z) / upm}, c, s, f.wrist);
            FromModel(across, c, s, f.across);
            for (int i = 0; i < 3; ++i) { f.elbow[i] -= in.handOffset[i]; f.wrist[i] -= in.handOffset[i]; }
            f.handOk = (in.handsValid & (1u << side)) != 0;
            for (int i = 0; i < 3; ++i) { f.hand[i] = in.hand[side][i]; f.offset[i] = in.handOffset[i]; }
            for (int i = 0; i < 4; ++i) f.rot[i] = in.rot[side][i];
            f.at = GetTickCount64();
            AcquireSRWLockExclusive(&g_forearmLock); g_forearm[side] = f; ReleaseSRWLockExclusive(&g_forearmLock);
        }
    }

    if (in.mode == 2 && in.holdGrip && grip.ok) {
        const int hs = freeStaff ? staffSide : in.weaponSide ? 1 : 0;
        if (h.weapon[hs] >= 0 && h.hand[hs] >= 0 && h.head >= 0) {
            const float headY = in.haveEye ? in.eyeModel[1] : Pos(oldW[h.head]).y;
            const float cm = 100.0f / (framevr::body::UnitsPerMetre(h.eyeY>0?h.eyeY:headY, in.userHeadM, in.scale));
            const Mat now = Mul(oldW[h.weapon[hs]], InvAffine(oldW[h.hand[hs]]));
            const V3 a = Norm(V3{now.m[4], now.m[5], now.m[6]}), b = Norm(V3{grip.game[hs].m[4], grip.game[hs].m[5], grip.game[hs].m[6]});
            g_weaponCalm.store(Len(Sub(Pos(now), Pos(grip.game[hs]))) * cm < 2.0f && Dot(a, b) > 0.9976f);   // cos 4 deg
        }
    }
    if (in.bothAttach && grip.ok && h.bindOk && h.hand[0] >= 0 && h.hand[1] >= 0 && h.weapon[0] >= 0 && h.weapon[1] >= 0) {
        const float headY = in.haveEye ? in.eyeModel[1] : Pos(oldW[h.head >= 0 ? h.head : 0]).y;
        const float cm = 100.0f / (framevr::body::UnitsPerMetre(h.eyeY>0?h.eyeY:headY, in.userHeadM, in.scale));   // model units -> cm
        for (int side = 0; side < 2; ++side) {
            const Mat now = Mul(oldW[h.weapon[side]], InvAffine(oldW[h.hand[side]]));
            const V3 d = Sub(Pos(now), Pos(grip.game[side]));
            const V3 a = Norm(V3{now.m[4], now.m[5], now.m[6]}), b = Norm(V3{grip.game[side].m[4], grip.game[side].m[5], grip.game[side].m[6]});
            g_diag[side * 2].store(Len(d) * cm);
            g_diag[side * 2 + 1].store(acosf(std::clamp(Dot(a, b), -1.0f, 1.0f)) * 57.2958f);
        }
        const Mat sR = Mul(InvAffine(h.bind[h.weapon[0]]), oldW[h.weapon[0]]), sL = Mul(InvAffine(h.bind[h.weapon[1]]), oldW[h.weapon[1]]);
        g_diag[4].store(Len(Sub(Pos(sR), Pos(sL))) * cm);
        g_diag[5].store(Len(Sub(Pos(oldW[h.weapon[0]]), Pos(oldW[h.weapon[1]]))) * cm);
        g_diag[6].store(Len(Sub(Pos(oldW[h.weapon[0]]), Pos(oldW[h.hand[0]]))) * cm);
        g_diag[7].store(Len(Sub(Pos(oldW[h.weapon[1]]), Pos(oldW[h.hand[0]]))) * cm);
    }
    // The body's two-handed weapon bone where the holding wrist's attach bone is: walking, the game
    // draws the great axe from it, and it went where the animation carries it - along the arm.
    // Same world matrix (an item model follows its attach bone as it is); g_diag[8..9] say how far
    // the game's own pose has it from the wrist's attach, standing and walking.
    if (in.bothAttach && in.mode == 2 && in.holdGrip && grip.ok && h.twoHand >= 0) {
        const int hs = freeStaff ? staffSide : in.weaponSide ? 1 : 0, from = h.weapon[hs];
        if (from >= 0) {
            const float headY = in.haveEye ? in.eyeModel[1] : Pos(oldW[h.head >= 0 ? h.head : 0]).y;
            const float cm = 100.0f / (framevr::body::UnitsPerMetre(h.eyeY>0?h.eyeY:headY, in.userHeadM, in.scale));
            const V3 a = Norm(V3{oldW[h.twoHand].m[4], oldW[h.twoHand].m[5], oldW[h.twoHand].m[6]}), b = Norm(V3{oldW[from].m[4], oldW[from].m[5], oldW[from].m[6]});
            g_diag[8].store(Len(Sub(Pos(oldW[h.twoHand]), Pos(oldW[from]))) * cm);
            g_diag[9].store(acosf(std::clamp(Dot(a, b), -1.0f, 1.0f)) * 57.2958f);
            // (not moved any more: [debug] shrink_bone showed the weapon never hangs on it, 2026-10-06)
        }
    }
    // bothAttach: the other wrist's attach bone where the holding one is - whichever of the two
    // the game hangs the weapon on in this animation, it stays in the holding hand.
    if (in.bothAttach && in.mode == 2 && in.holdGrip && grip.ok) {
        const int hs = freeStaff ? staffSide : in.weaponSide ? 1 : 0, from = h.weapon[hs], to = h.weapon[hs ^ 1];
        // (the arm that holds it: the right one for a free staff, else its slot's - the other, left-handed)
        if (from >= 0 && to >= 0 && h.bindOk && (in.handsValid & (1u << (freeStaff ? mainArm : in.leftHanded ? hs ^ 1 : hs)))) {
            // Running, the game puts a two-handed weapon in the LEFT hand (it said so, 2026-10-06: "standing
            // it is in the hand, running he takes it with the left"); the item follows L_weapon_attach then.
            // The same world matrix on it made the axe vanish, bind(to) bind(from)^-1 turned it 72 deg: the
            // left attach bone is a mirror of the right one (negative determinant) - the item drawn from
            // a mirror-less matrix is inside out and culled. So the right one's matrix, with its own X
            // axis turned over whenever the game's left bone is mirrored and the right one is not.
            newW[to] = newW[from];
            // ...and moving, the game lays a two-handed weapon along the line from the right attach bone
            // to the left one (both hands on the haft): with the two in one point the line had no length
            // and the axe was squashed flat along its Y (10:23 log: its matrix had Y 0, both bones Y 1).
            // So the left one goes along the right one's own Y (+-in.carryAxis), 40 cm out.
            {
                const float headY = in.haveEye ? in.eyeModel[1] : Pos(newW[h.head >= 0 ? h.head : 0]).y;
                const float upm = framevr::body::UnitsPerMetre(h.eyeY>0?h.eyeY:headY, in.userHeadM, in.scale);
                const int ax = std::clamp(abs(in.carryAxis), 1, 3) - 1;
                const float sg = (in.carryAxis < 0 ? -1.0f : 1.0f) * (turnedAxis[hs] == ax ? -1.0f : 1.0f);   // (an axis turned over left-handed: the mirror image's way)
                const V3 dir = Norm(V3{newW[from].m[ax * 4], newW[from].m[ax * 4 + 1], newW[from].m[ax * 4 + 2]});
                const float k = sg * in.carryM * upm;
                newW[to].m[12] += dir.x * k; newW[to].m[13] += dir.y * k; newW[to].m[14] += dir.z * k;
            }
            auto det = [](const Mat& m) {
                return Dot(V3{m.m[0], m.m[1], m.m[2]}, Cross(V3{m.m[4], m.m[5], m.m[6]}, V3{m.m[8], m.m[9], m.m[10]}));
            };
            const bool flip = (det(oldW[to]) < 0.0f) != (det(newW[from]) < 0.0f);
            if (flip) for (int c2 = 0; c2 < 3; ++c2) newW[to].m[c2] = -newW[to].m[c2];
            g_diag[12].store(det(oldW[to])); g_diag[13].store(det(oldW[from]));
            std::vector<char> fromWeapon(n, 0);
            fromWeapon[to] = 1;
            Propagate(h, oldW, newW, fromWeapon, to);
        }
    }

    // The bone of the weapon in hand as it ended up, for vrcam's debug drawing ([debug]
    // bone_axes, phantom_ray): held alone in the right hand (staff, crossbow, spear, sword),
    // the bone it hangs on; else the hand slot it is in, or the other wrist when the game
    // shrank that one's bone (holds nothing there). Model space -> the head's turn-only
    // frame (ToModel undone), from the eye, metres.
    int axesSide = freeStaff ? staffSide : in.weaponSide ? 1 : 0;
    if (!freeStaff && h.weapon[0] >= 0 && h.weapon[1] >= 0 && h.hand[0] >= 0 && h.hand[1] >= 0) {
        auto size = [&](int side) { const Mat a = Mul(oldW[h.weapon[side]], InvAffine(oldW[h.hand[side]])); return Len({a.m[0], a.m[1], a.m[2]}); };
        if (size(axesSide) < 0.3f && size(axesSide ^ 1) > 0.7f) axesSide ^= 1;
    }
    auto back = [&](V3 d) { const V3 m = {d.x * c - d.z * s, d.y, d.x * s + d.z * c}; return V3{-m.x, m.y, -m.z}; };
    const V3 head = in.haveEye ? V3{in.eyeModel[0], in.eyeModel[1], in.eyeModel[2]} : Pos(newW[h.head >= 0 ? h.head : 0]);
    const float upm = framevr::body::UnitsPerMetre(h.eyeY>0?h.eyeY:head.y, in.userHeadM, in.scale);   // model units per metre
    if (h.weapon[axesSide] >= 0) {
        const Mat& w = newW[h.weapon[axesSide]];
        GunBoneOut g{};
        const V3 o = back(Scale(Sub(Pos(w), head), 1.0f / upm));
        g.o[0] = o.x; g.o[1] = o.y; g.o[2] = o.z;
        for (int i = 0; i < 3; ++i) {
            const V3 d = back(Norm(V3{w.m[i * 4], w.m[i * 4 + 1], w.m[i * 4 + 2]}));
            g.ax[i][0] = d.x; g.ax[i][1] = d.y; g.ax[i][2] = d.z;
        }
        // Bow input is explicitly right-handed: bow on L_weapon_attach,
        // string in the right hand. The generic axesSide follows inventory
        // slot ownership; that can be RIGHT even when the mesh is on LEFT.
        // Using the string hand's attachment makes its inverse cancel the
        // draw motion. Keep a separate, explicitly left-handed transform.
        if(h.weapon[1]>=0) {
            const Mat& left=newW[h.weapon[1]];
            const V3 leftOrigin=back(Scale(Sub(Pos(left),head),1.f/upm));
            g.leftToHead.m[12]=leftOrigin.x;g.leftToHead.m[13]=leftOrigin.y;g.leftToHead.m[14]=leftOrigin.z;g.leftToHead.m[15]=1;g.hero=self;
            for(int i=0;i<3;++i) {
                const V3 row=back(Scale(V3{left.m[i*4],left.m[i*4+1],left.m[i*4+2]},1.f/upm));
                g.leftToHead.m[i*4]=row.x;g.leftToHead.m[i*4+1]=row.y;g.leftToHead.m[i*4+2]=row.z;
            }
        }
        g.at = GetTickCount64();
#ifdef D2RVR_NATIVE_OPENXR
        g.poseStamp=in.poseStamp;g.havePoseStamp=in.havePoseStamp;
        g.handOffset={in.handOffset[0],in.handOffset[1],in.handOffset[2]};
        // Keep collision in the world frame of THIS completed pose. Rebuilding
        // it later from the timer's newer camera yaw/eye displaced fast swings.
        HeroXform hx;Mat model;
        if(HeroOf(posed,&hx,&model)&&(hx.parent&0xFFFFFu)==0xFFFFFu) {
            // Contact motion follows the right controller, independently of
            // native inventory slots. A free staff uses its authored attachment.
            const int contactSide=freeStaff?staffSide:0;
            const int contactBone=h.weapon[contactSide];
            const Mat attachment=contactBone>=0?Held(contactSide):Mat{};   // its axes as directions (left-handed: the mirror image's)
            const Mat world=Mul(attachment,model);
            if(gun) {
                // the bone as drawn: the rendered crossbow is measured against it (CrossbowRendered)
                g.crossbow=true;g.crossbowWorld=contactBone>=0?Mul(newW[contactBone],model):world;g.weaponKey=in.weaponType;g.heroGeneration=HeroGen();g.crossbowUpm=upm;
                g.session=gamestate::LocalPlayer();g.equipment=gamestate::HandsKey()^(gamestate::WeaponSet()<<30);g.worldEpoch=in.worldEpoch;
            }
            const V3 origin=Pos(world),axis=Norm({world.m[4],world.m[5],world.m[6]}),player=Pos(model);
            g.melee={{origin.x,origin.y,origin.z},{axis.x,axis.y,axis.z},{player.x,player.y,player.z},in.poseStamp,in.worldEpoch,HeroGen()};
            if(g_flailLive.load(std::memory_order_relaxed)) {   // a flail's chain swings in the world this pose places him in
                FlailWorld here{upm*Len({model.m[0],model.m[1],model.m[2]}),model.m[13],{},in.worldEpoch,HeroGen(),GetTickCount64()};
                const V3 eyes=Pos(Mul(Mat{{1,0,0,0, 0,1,0,0, 0,0,1,0, head.x,head.y,head.z,1}},model));   // his eyes in the world
                here.eyes[0]=eyes.x;here.eyes[1]=eyes.y;here.eyes[2]=eyes.z;
                AcquireSRWLockExclusive(&g_flailWorldLock);g_flailWorld=here;ReleaseSRWLockExclusive(&g_flailWorldLock);
            }
            g.melee.weaponType=in.weaponType;
            g.melee.flail=(gamestate::Flails()&4u)!=0;   // the item the kind came from (weapon_reach.h)
            const auto equipment=gamestate::MeleeEquipment();
            if(contactBone>=0&&!gun){
                g.bloodClass=h.cls;
                g.bloodGrip[0]=Mul(newW[contactBone],model);
                g.bloodCode[0]=gamestate::SurfaceCode(equipment.BodyHand(0));
                if(h.weapon[1]>=0&&h.weapon[1]<n&&equipment.BodyHand(1)>=0){
                    g.bloodGrip[1]=Mul(newW[h.weapon[1]],model);
                    g.bloodCode[1]=gamestate::SurfaceCode(equipment.BodyHand(1));
                }
            }
            if(framevr::dualwield::Eligible(h.cls,equipment)){g.melee.weaponType=equipment.Type(0);g.melee.flail=equipment.Flail(0);}
            const V3 headAxis=back(Norm({attachment.m[4],attachment.m[5],attachment.m[6]}));
            const float* holdRot=in.rot[mainArm];   // the controller of the hand that holds it (a free staff's too)
            const framevr::math::Quat holdTurn{holdRot[0],holdRot[1],holdRot[2],holdRot[3]};
            const auto gripAxis=framevr::math::Rotate(framevr::math::Conjugate(holdTurn),{headAxis.x,headAxis.y,headAxis.z});
            g.melee.gripAxis[0]=gripAxis.x;g.melee.gripAxis[1]=gripAxis.y;g.melee.gripAxis[2]=gripAxis.z;
            // Once per weapon held and handedness: the weapon as the holding controller has it - its blade's
            // tilt from the grip's -Z (out of the fist on the thumb's side) and heading about it (from -Y, the
            // knuckles, toward +X), and its origin from the grip point, in the grip's own axes. Left-handed it is
            // the mirror image of right-handed: the same tilt, the heading and x the other way (OpenXR's grip
            // axes have +X to the user's right in either hand), which the line gives to compare in a headset.
            if(contactBone>=0&&in.mode==2&&grip.ok&&!in.attacking&&(in.handsValid&(1u<<mainArm))&&
               Len({attachment.m[0],attachment.m[1],attachment.m[2]})>=0.3f) {   // (a bone the game shrank holds nothing: a bow's other hand, bare hands)
                static uint32_t told=0;
                const uint32_t key=(uint32_t(in.weaponType)<<8)^(uint32_t(h.cls+1)<<2)^(in.leftHanded?1u:0u)^(freeStaff?2u:0u)^(HeroGen()<<16);
                if(key!=told) {
                    told=key;
                    const float* at=in.hand[mainArm];
                    const V3 o=back(Scale(Sub(Pos(attachment),head),1.0f/upm));
                    const auto off=framevr::math::Rotate(framevr::math::Conjugate(holdTurn),
                        {(o.x-at[0]-in.handOffset[0])*100.f,(o.y-at[1]-in.handOffset[1])*100.f,(o.z-at[2]-in.handOffset[2])*100.f});
                    const float tilt=acosf(std::clamp(-gripAxis.z,-1.f,1.f))*57.2958f,heading=atan2f(gripAxis.x,-gripAxis.y)*57.2958f;
                    const char* type=unsigned(in.weaponType)<unsigned(D2RVR_TYPE_COUNT)?kD2RVRWeaponTypeNames[in.weaponType]:"?";
                    char line[360];
                    if(in.leftHanded)snprintf(line,sizeof line,"Frame held: main weapon (%s) in the LEFT grip - blade tilt %.1f deg, heading %.1f deg, origin %.1f %.1f %.1f cm "
                        "(grip axes); the mirror image of right-handed tilt %.1f, heading %.1f, origin %.1f %.1f %.1f (class %d)",
                        type,tilt,heading,off.x,off.y,off.z,tilt,-heading,-off.x,off.y,off.z,h.cls);
                    else snprintf(line,sizeof line,"Frame held: main weapon (%s) in the RIGHT grip - blade tilt %.1f deg, heading %.1f deg, origin %.1f %.1f %.1f cm "
                        "(grip axes; left-handed shows the mirror image: the same tilt, heading and x the other way) (class %d)",
                        type,tilt,heading,off.x,off.y,off.z,h.cls);
                    framevr::logging::Write(line);
                }
            }
            const int row=abs(castingAxis)-1;
            const V3 casting=Scale(Norm({world.m[row*4],world.m[row*4+1],world.m[row*4+2]}),castingAxis<0?-1.f:1.f);
            g.melee.castingAxis[0]=casting.x;g.melee.castingAxis[1]=casting.y;g.melee.castingAxis[2]=casting.z;
            if (contactBone >= 0) {
                const V3 o = back(Scale(Sub(Pos(attachment), head), 1.0f / upm));
                const V3 d = back(Norm(V3{attachment.m[4], attachment.m[5], attachment.m[6]}));
                g.melee.tipHead[0] = o.x + d.x * 0.56f;
                g.melee.tipHead[1] = o.y + d.y * 0.56f;
                g.melee.tipHead[2] = o.z + d.z * 0.56f;
                g.melee.dirHead[0] = d.x; g.melee.dirHead[1] = d.y; g.melee.dirHead[2] = d.z;
            }
            g.haveMelee=Len({world.m[4],world.m[5],world.m[6]})>.001f&&
                std::isfinite(origin.x+origin.y+origin.z+axis.x+axis.y+axis.z+player.x+player.y+player.z);
        }
#endif
        AcquireSRWLockExclusive(&g_gunBoneLock); g_gunBone = g; ReleaseSRWLockExclusive(&g_gunBoneLock);
#ifdef D2RVR_NATIVE_OPENXR
        g_crossbowHeldAt.store(g.crossbow ? g.at : 0, std::memory_order_relaxed);
#endif
    }

#ifdef D2RVR_NATIVE_OPENXR
    {
        MeleeWeaponPose offhand{};ULONGLONG offAt=0;
        const auto weapons=gamestate::MeleeEquipment();
        ClawGuard clawGuard{};
        HeroXform offHx;Mat offModel;
        if(!freeStaff&&h.weapon[1]>=0&&h.weapon[1]<n&&
           HeroOf(posed,&offHx,&offModel)&&(offHx.parent&0xFFFFFu)==0xFFFFFu) {
            const Mat attachment=Held(1);const Mat world=Mul(attachment,offModel);
            const V3 origin=Pos(world),axis=Norm({world.m[4],world.m[5],world.m[6]}),player=Pos(offModel);
            if(Len({world.m[4],world.m[5],world.m[6]})>.001f&&
               std::isfinite(origin.x+origin.y+origin.z+axis.x+axis.y+axis.z+player.x+player.y+player.z)) {
                offhand={{origin.x,origin.y,origin.z},{axis.x,axis.y,axis.z},{player.x,player.y,player.z},in.poseStamp,in.worldEpoch,HeroGen()};
                offhand.weaponType=weapons.Type(1);offhand.flail=weapons.Flail(1);
                const V3 d=Norm({attachment.m[4],attachment.m[5],attachment.m[6]});
                const V3 headAxis={-(d.x*c-d.z*s),d.y,-(d.x*s+d.z*c)};
                const framevr::math::Quat grip{in.rot[offArm][0],in.rot[offArm][1],in.rot[offArm][2],in.rot[offArm][3]};
                const auto axisInGrip=framevr::math::Rotate(framevr::math::Conjugate(grip),{headAxis.x,headAxis.y,headAxis.z});
                offhand.gripAxis[0]=axisInGrip.x;offhand.gripAxis[1]=axisInGrip.y;offhand.gripAxis[2]=axisInGrip.z;
                const V3 o1 = back(Scale(Sub(Pos(attachment), head), 1.0f / upm));
                const V3 d1 = back(Norm(V3{attachment.m[4], attachment.m[5], attachment.m[6]}));
                offhand.tipHead[0] = o1.x + d1.x * 0.56f;
                offhand.tipHead[1] = o1.y + d1.y * 0.56f;
                offhand.tipHead[2] = o1.z + d1.z * 0.56f;
                offhand.dirHead[0] = d1.x; offhand.dirHead[1] = d1.y; offhand.dirHead[2] = d1.z;
                offAt=GetTickCount64();
                // A claw in each hand: the guard between the two blades (guard::Crossed), from this same pose.
                if(in.haveEye&&offhand.weaponType==D2RVR_TYPE_CLAW&&weapons.Type(0)==D2RVR_TYPE_CLAW&&h.weapon[0]>=0&&h.weapon[0]<n) {
                    const float modelUpm=framevr::body::UnitsPerMetre(h.eyeY>0?h.eyeY:in.eyeModel[1],in.userHeadM,in.scale);
                    framevr::guard::Pose claw;
                    if(framevr::guard::FromAttachment(world.m,offModel.m,{in.eyeModel[0],in.eyeModel[1],in.eyeModel[2]},
                           {in.hand[offArm][0],in.hand[offArm][1],in.hand[offArm][2]},modelUpm,offAt,in.worldEpoch,claw)) {
                        const Mat mainWorld=Mul(Held(0),offModel);
                        const V3 mainOrigin=Pos(mainWorld),mainAxis=Norm({mainWorld.m[4],mainWorld.m[5],mainWorld.m[6]});
                        const float metres=1/claw.unitsPerMetre,blade=framevr::guard::ClawBlade;
                        const framevr::math::Vec offBlade{claw.center.x+axis.x*blade,claw.center.y+axis.y*blade,claw.center.z+axis.z*blade};
                        const framevr::math::Vec mainBlade{(mainOrigin.x-player.x)*metres+mainAxis.x*blade,(mainOrigin.y-player.y)*metres+mainAxis.y*blade,
                            (mainOrigin.z-player.z)*metres+mainAxis.z*blade};
                        clawGuard.crossed=framevr::guard::Crossed(claw,offBlade,mainBlade,{in.hand[mainArm][0],in.hand[mainArm][1],in.hand[mainArm][2]},
                            clawGuard.pose,&clawGuard.apart);
                        clawGuard.generation=HeroGen();
                    }
                }
            }
        }
        AcquireSRWLockExclusive(&g_gunBoneLock);g_clawGuard=clawGuard;ReleaseSRWLockExclusive(&g_gunBoneLock);
        // a grafted form's paws are its weapons: PublishClaws writes the off hand once this pass is drawn
        if(!(graft&&in.mode==2)){AcquireSRWLockExclusive(&g_gunBoneLock);g_offhandPose=offhand;g_offhandAt=offAt;ReleaseSRWLockExclusive(&g_gunBoneLock);}
        MeleeWeaponPose shieldPose{};framevr::guard::Pose guardPose{};ULONGLONG at=0;HeroXform hx;Mat model,attachWorld{};
        const int shieldBone=h.shieldAttach>=0?h.shieldAttach:h.weapon[1];
        if(shieldFollowed&&in.havePoseStamp&&shieldBone>=0&&
           HeroOf(posed,&hx,&model)&&(hx.parent&0xFFFFFu)==0xFFFFFu) {
            // Held items collide: the box hangs on the drawn attach bone, the frame its mesh is rendered in. The
            // contact capsule and guard below use the mirror image's axes when left-handed.
            attachWorld=Mul(newW[shieldBone],model);
            const Mat world=in.leftHanded?Mul(Mul(shieldMirror,newW[shieldBone]),model):attachWorld;   // (left-handed: the mirror image's axes)
            const V3 origin=Pos(world),axis=Norm({world.m[4],world.m[5],world.m[6]}),player=Pos(model);
            if(Len({world.m[4],world.m[5],world.m[6]})>.3f&&
               std::isfinite(origin.x+origin.y+origin.z+axis.x+axis.y+axis.z+player.x+player.y+player.z)) {
                shieldPose={{origin.x,origin.y,origin.z},{axis.x,axis.y,axis.z},{player.x,player.y,player.z},in.poseStamp,in.worldEpoch,HeroGen()};
                at=GetTickCount64();
                if(in.haveEye) {
                    const float modelUpm=framevr::body::UnitsPerMetre(h.eyeY>0?h.eyeY:in.eyeModel[1],in.userHeadM,in.scale);
                    framevr::guard::FromAttachment(world.m,model.m,
                        {in.eyeModel[0],in.eyeModel[1],in.eyeModel[2]},
                        {in.hand[offArm][0],in.hand[offArm][1],in.hand[offArm][2]},modelUpm,at,in.worldEpoch,guardPose);
                }
            }
        }
        AcquireSRWLockExclusive(&g_gunBoneLock);g_shieldPose=shieldPose;g_shieldAt=at;g_shieldGuardPose=guardPose;
        g_shieldContext={guardPose,{shieldPose.player[0],shieldPose.player[1],shieldPose.player[2]},self,HeroGen(),gamestate::HandsKey(),gamestate::LocalPlayer(),attachWorld};
        ReleaseSRWLockExclusive(&g_gunBoneLock);
        // Held items collide (HeldCollide): each item as drawn in this pose, in the frame of the controller that holds
        // it - where its hand was drawn (the hands' offset and this pose's push), turned as that controller is. A lone
        // weapon or shield too, for the walls and the floor (held_world.h).
        if(in.mode==2&&!mirrorWorld&&!h.form&&h.head>=0&&(in.held.pair!=framevr::held::Pair::None||in.heldWorld.Any())) {
            namespace hc=framevr::held;
            HeldItems items;items.at=GetTickCount64();items.generation=HeroGen();
            auto vec=[](V3 v){return framevr::math::Vec{v.x,v.y,v.z};};
            auto toHead=[&](V3 p){return vec(back(Scale(Sub(p,head),1.0f/upm)));};   // a model-space point, metres from the eyes
            auto grip=[&](int arm){
                hc::Grip g;g.p={in.hand[arm][0]+in.handOffset[0]+in.heldPush[arm][0],in.hand[arm][1]+in.handOffset[1]+in.heldPush[arm][1],
                                in.hand[arm][2]+in.handOffset[2]+in.heldPush[arm][2]};
                const float* r=in.rot[arm];const float q=std::sqrt(r[0]*r[0]+r[1]*r[1]+r[2]*r[2]+r[3]*r[3]);
                if(q>.5f)g.q={r[0]/q,r[1]/q,r[2]/q,r[3]/q};
                return g;
            };
            const unsigned hidden=g_interactionHidden.load();   // stowed for a potion in that hand (drawn shrunk below)
            // A weapon on attach bone `item` (0 the main one, 1 a second), held by `arm`: its grip and blade (+Y).
            // The game shrinks an attach bone that holds nothing (its size against the hand, as in its own pose).
            auto blade=[&](int item,int arm){
                const int bone=h.weapon[item],own=h.hand[item];
                if(bone<0||own<0||(hidden&(1u<<item))||!(in.handsValid&(1u<<arm)))return;
                const Mat relative=Mul(oldW[bone],InvAffine(oldW[own]));
                if(Len({relative.m[0],relative.m[1],relative.m[2]})<.3f)return;
                const Mat drawn=Held(item);const auto g=grip(arm);
                items.blade[arm]=true;
                items.grip[arm]=hc::PointIn(g,toHead(Pos(drawn)));
                items.along[arm]=hc::AxisIn(g,vec(back(Norm({drawn.m[4],drawn.m[5],drawn.m[6]}))));
            };
            blade(0,mainArm);
            if(!in.leftShield)blade(1,offArm);
            if(shieldFollowed&&shieldBone>=0&&(in.handsValid&(1u<<offArm))) {
                items.shield=1;items.shieldArm=offArm;
                // The rendered mesh's box (ShieldRendered), in its attach bone's frame: carried by the bone as drawn now.
                HeldPlate local;
                AcquireSRWLockShared(&g_gunBoneLock);local=g_heldPlate;ReleaseSRWLockShared(&g_gunBoneLock);
                if(local.ok&&local.generation==HeroGen()&&local.equipment==gamestate::HandsKey()) {
                    const Mat& w=newW[shieldBone];
                    auto point=[&](framevr::math::Vec v){return V3{v.x*w.m[0]+v.y*w.m[4]+v.z*w.m[8]+w.m[12],v.x*w.m[1]+v.y*w.m[5]+v.z*w.m[9]+w.m[13],
                                                                  v.x*w.m[2]+v.y*w.m[6]+v.z*w.m[10]+w.m[14]};};
                    auto axis=[&](framevr::math::Vec v){return vec(back(Scale(V3{v.x*w.m[0]+v.y*w.m[4]+v.z*w.m[8],v.x*w.m[1]+v.y*w.m[5]+v.z*w.m[9],
                                                                               v.x*w.m[2]+v.y*w.m[6]+v.z*w.m[10]},1.0f/upm)));};
                    const hc::Plate now=hc::Thin({toHead(point(local.plate.center)),axis(local.plate.right),axis(local.plate.up),axis(local.plate.out)});
                    if(hc::Valid(now)){items.plate=hc::In(grip(offArm),now);items.shield=2;}
                }
                // The mesh not measured (2026-11-12: on the owner's Paladin it never was, in any session, and the mace
                // passed through): a shield-sized box on the attach bone, in its XY plane - the plane the guard's own
                // attachment fallback takes as the shield's face (shield_guard.h FromAttachment). shield=3 in the log.
                if(items.shield==1) {
                    const Mat& w=newW[shieldBone];
                    const V3 x=Norm({w.m[0],w.m[1],w.m[2]}),y=Norm({w.m[4],w.m[5],w.m[6]}),z=Norm(Cross(x,y));
                    const hc::Plate guess=hc::Thin({toHead(Pos(w)),vec(back(Scale(x,hc::GuessHalfRight))),vec(back(Scale(y,hc::GuessHalfUp))),
                                                    vec(back(Scale(z,hc::MaxHalfThickness*.5f)))});
                    if(hc::Valid(guess)){items.plate=hc::In(grip(offArm),guess);items.shield=3;}
                }
            }
            AcquireSRWLockExclusive(&g_heldLock);g_heldItems=items;ReleaseSRWLockExclusive(&g_heldLock);
        }
    }
#endif
    // [hands] fist: free hands close and open with the controllers' grips.
    if (h.cls >= 0 && !h.form) g_heroClass.store(h.cls);   // a form's rig is not the hero's class
    if (in.fist && in.mode == 2)
        for (int side = 0; side < 2; ++side)
            if (in.handFree[side] && (in.handsValid & (1u << side)) && in.grip[side] >= 0.0f && !(side == offArm && leftOnStaff))   // on a shaft: the game's grip, not our fist (it wraps better, 2026-10-06)
                Fist(h, side, in.grip[side], in.fistClose[h.cls >= 0 ? h.cls : 3], in.fistOpen[h.cls >= 0 ? h.cls : 3], oldW, newW);

    // Presentation-only stow/grab. Native equipment and its stats stay intact.
    // This runs after attachment posing and before the final skin matrices.
    unsigned hidden=g_interactionHidden.load();
    // A free staff can use the opposite authored attachment even though the
    // right controller owns it. Hide its actual attachment while grabbing.
    if(freeStaff&&(hidden&1u))hidden|=1u<<staffSide;
    for(int side=0;side<2;++side)if((hidden&(1u<<side))&&h.weapon[side]>=0) {
        const int bone=h.weapon[side];const V3 p=Pos(newW[bone]);
        for(int i=0;i<n;++i) {
            int ancestor=i;int budget=n;
            while(ancestor>=0&&ancestor!=bone&&budget-->0)ancestor=h.parent[ancestor];
            if(ancestor!=bone)continue;
            Mat& w=newW[i];for(int r=0;r<3;++r)for(int c=0;c<3;++c)w.m[r*4+c]*=.0001f;
            w.m[12]=p.x;w.m[13]=p.y;w.m[14]=p.z;
        }
    }
    // First person: the head and the neck shrink into a point at the neck's
    // base, so a camera at the eyes sees out instead of the inside of the skull,
    // and looking down sees the chest, not a neck.
    // [arms] head_shadow (full body): the head stays whole, so the hero's shadow has one,
    // while the eye views cut it away instead (steamvr/head_shadow.h; not in a shapeshift form).
    // Only a body put under the neck this pose: the cut clears a head around the eyes, not one left where the
    // animation has it, ahead of them (a load, a portal). That pose shrinks the head as without the shadow.
    if (in.hideHead && in.headShadow && h.head >= 0 && trackedNeckApplied)
        in.hideHead = headshadow::HideHead(h.form != 0, reinterpret_cast<const float*>(newW.data()), h.inNeck.data(), n,
                                           in.haveEye ? in.eyeModel : nullptr, upm * 0.01f);
    if (in.hideHead && h.head >= 0) {
        const V3 p = Pos(newW[h.neck >= 0 ? h.neck : h.head]);
        for (int i = 0; i < n; ++i) if (h.inNeck[i]) {
            Mat& w = newW[i];
            for (int r = 0; r < 3; ++r) for (int cc = 0; cc < 3; ++cc) w.m[r*4+cc] *= 0.001f;
            w.m[12] = p.x; w.m[13] = p.y; w.m[14] = p.z;
        }
    }
#endif
#if D2RVR_FIRST_PERSON
    // [diag] the weapon bone as we leave it, against the grip: must stay 0 whatever the game animates
    if (in.mode == 2 && h.weapon[0] >= 0 && h.hand[0] >= 0 && h.head >= 0) {
        Grip g; AcquireSRWLockShared(&g_gripLock); g = g_grip; ReleaseSRWLockShared(&g_gripLock);
        if (g.ok) {
            const float headY = in.haveEye ? in.eyeModel[1] : Pos(oldW[h.head]).y;
            const float cm = 100.0f / (framevr::body::UnitsPerMetre(h.eyeY>0?h.eyeY:headY, in.userHeadM, in.scale));
            const Mat now = Mul(newW[h.weapon[0]], InvAffine(newW[h.hand[0]]));
            const V3 a = Norm(V3{now.m[4], now.m[5], now.m[6]}), b = Norm(V3{g.attach[0].m[4], g.attach[0].m[5], g.attach[0].m[6]});
            g_diag[10].store(Len(Sub(Pos(now), Pos(g.attach[0]))) * cm);
            g_diag[11].store(acosf(std::clamp(Dot(a, b), -1.0f, 1.0f)) * 57.2958f);
        }
    }
    if (h.weapon[0] >= 0) {
        AcquireSRWLockExclusive(&g_rAttachLock);
        g_rAttach = newW[h.weapon[0]];
        if (in.bothAttach) { g_diagOld = oldW; g_diagNew = newW; g_diagWrist = h.hand[0]; g_diagAttach = h.weapon[0]; g_diagSkel = h.skel; }
        ReleaseSRWLockExclusive(&g_rAttachLock);
    }
    if (in.shrinkBone[0]) {   // [debug] shrink_bone: which bone does the weapon hang on? shrink it and see
        AcquireSRWLockShared(&g_namesLock);
        const auto it = g_boneNames.find(h.skel);
        if (it != g_boneNames.end())
            for (int i = 0; i < n && i < (int)it->second.size(); ++i)
                if (const std::string& nm = it->second[i]; !nm.empty() &&
                    (","+ std::string(in.shrinkBone) + ",").find("," + nm + ",") != std::string::npos)   // a comma list
                    for (int r = 0; r < 3; ++r) for (int c2 = 0; c2 < 3; ++c2) newW[i].m[r * 4 + c2] *= 0.001f;
        ReleaseSRWLockShared(&g_namesLock);
    }
#endif
#ifdef D2RVR_NATIVE_OPENXR
    // [debug] shield_trace: the held shield's pose chain at 5 Hz, and at once when
    // it jumps (turns over 20 degrees in one frame). Everything is in model space
    // from the eye - the tracked hand too, turned by the yaw the controllers are
    // placed with (`face`) - so a body turn or a level load no longer reads as a
    // flip; a new world placement (snap turn, recenter, level) restarts the check.
    if (in.shieldTrace && shieldFollowed && seatTrace.bone >= 0 && h.hand[1] >= 0 && h.lwr[1] >= 0 && h.head >= 0) {
        const int k = h.hand[1], l = h.lwr[1], sb = seatTrace.bone;
        const V3 head = in.haveEye ? V3{in.eyeModel[0], in.eyeModel[1], in.eyeModel[2]} : Pos(newW[h.head]);
        const float upm = framevr::body::UnitsPerMetre(h.eyeY > 0 ? h.eyeY : head.y, in.userHeadM, in.scale);
        bow::Mat hand, elbow, shieldNow;
        memcpy(&hand, &newW[k], sizeof hand); memcpy(&elbow, &newW[l], sizeof elbow); memcpy(&shieldNow, &newW[sb], sizeof shieldNow);
        const float cm = upm > 0 ? 100 / upm : 0;
        static bow::Mat lastFrame{}, lastLine{}; static bool haveFrame = false; static ULONGLONG nextLine = 0, lastSeen = 0; static uint32_t lastEpoch = 0;
        static uintptr_t lastSkel = 0; static int lastBone = -1;
        const ULONGLONG now = GetTickCount64();
        // a new world placement, the first frame after the shield or arm appears, or a gap
        // (a level loading) starts the jump check over, so spawning never prints a JUMP
        if (in.worldEpoch != lastEpoch || shield::TraceFresh(haveFrame, lastSeen, now, lastSkel == h.skel && lastBone == sb)) {
            haveFrame = false; lastEpoch = in.worldEpoch;
        }
        lastSeen = now; lastSkel = h.skel; lastBone = sb;
        const float jump = haveFrame ? shield::TurnDeg(lastFrame, shieldNow) : 0;
        const bool sudden = jump > 20;
        if (now >= nextLine || sudden) {
            nextLine = now + 200;
            bow::Mat tracked = bow::Identity();
            const float* q = in.rot[1];
            const Q4 qq = {q[0], q[1], q[2], q[3]};
            const V3 raw[3] = {QRot(qq, {1, 0, 0}), QRot(qq, {0, 1, 0}), QRot(qq, {0, 0, 1})};
            for (int r = 0; r < 3; ++r) {   // the controller's axes in model space, as the hand is placed
                const float a[3] = {raw[r].x, raw[r].y, raw[r].z};
                const V3 m = Norm(ToModel(a, c, s));
                tracked.m[r * 4] = m.x; tracked.m[r * 4 + 1] = m.y; tracked.m[r * 4 + 2] = m.z;
            }
            const auto ta = shield::Angles(tracked), wa = shield::Angles(hand), ea = shield::Angles(elbow), sa = shield::Angles(shieldNow);
            auto at = [&](V3 p) { p = Sub(p, head); return V3{p.x * cm, p.y * cm, p.z * cm}; };
            const V3 t = at(ControllerPoint(h, 1, in, newW, c, s)), w = at(Pos(newW[k])), e = at(Pos(newW[l])), s2 = at(Pos(newW[sb]));
            // the attach bone from the wrist in the arm's frame (along, out, up), cm
            const shield::Frame& f = seatTrace.frame;
            const V3 d = Sub(Pos(newW[sb]), Pos(newW[k]));
            const V3 seat = f.ok ? V3{Dot(d, {f.along.x, f.along.y, f.along.z}) * cm, Dot(d, {f.out.x, f.out.y, f.out.z}) * cm, Dot(d, {f.up.x, f.up.y, f.up.z}) * cm} : V3{0, 0, 0};
            char line[640]; std::snprintf(line, sizeof line,
                "Frame shield trace: t=%llu%s face=%.0f hand=(%.1f,%.1f,%.1f|%.0f,%.0f,%.0f) wrist=(%.1f,%.1f,%.1f|%.0f,%.0f,%.0f) "
                "elbow=(%.1f,%.1f,%.1f|%.0f,%.0f,%.0f) seat=(%.1f,%.1f,%.1f) shield=(%.1f,%.1f,%.1f|%.0f,%.0f,%.0f) side=%s stop=%.0f "
                "follow=%.0f%% roll=%.0f bend=%.0f%s turn=%.1fdeg",
                (unsigned long long)now, sudden ? " JUMP" : "", in.yawInModel * 57.29578f,
                t.x, t.y, t.z, ta.x, ta.y, ta.z,
                w.x, w.y, w.z, wa.x, wa.y, wa.z, e.x, e.y, e.z, ea.x, ea.y, ea.z, seat.x, seat.y, seat.z,
                s2.x, s2.y, s2.z, sa.x, sa.y, sa.z, seatTrace.side < 0 ? "palm" : "back", seatTrace.heldBack,
                in.shieldFollowPct, in.shieldRollDeg, seatTrace.bend, f.ok ? "" : " (wrist attach)",
                haveFrame ? shield::TurnDeg(lastLine, shieldNow) : 0.f);
            framevr::logging::Write(line);
            lastLine = shieldNow;
        }
        lastFrame = shieldNow; haveFrame = true;
    }
#endif
    if (graft && std::fabs(drawScale - 1.0f) > 1e-4f)   // a grafted form's rig only
        for (Mat& w : newW)
            for (int r = 0; r < 4; ++r) for (int col = 0; col < 3; ++col) w.m[r * 4 + col] *= drawScale;
#if D2RVR_FIRST_PERSON && defined(D2RVR_NATIVE_OPENXR)
    if (graft && in.mode == 2) PublishClaws(posed, h, in, newW, c, s, drawScale);
#endif
    const bool written = SafeWrite((void*)mats, newW.data(), sizeof(Mat) * n);
#ifdef D2RVR_NATIVE_OPENXR
    // Send the final local two-handed grip, not a second approximation from raw
    // controllers. This includes authored left-wrist staff mounts and bothAttach.
    upperbody::Resolved solved{};
    if(written&&!h.form&&in.mode==2&&in.haveEye&&in.haveYaw&&
       (in.staff||in.bothAttach)&&!in.leftShield&&(in.handsValid&3)==3){
        const int bones[4]={h.hand[0],h.hand[1],h.weapon[0],h.weapon[1]};
        const float upm=h.eyeY/std::max(.5f,in.userHeadM);
        for(int i=0;i<4;++i)if(bones[i]>=0&&bones[i]<n&&
           upperbodyrender::PackFrame(newW[bones[i]].m,in.eyeModel,upm,in.yawInModel,solved.frame[i]))solved.mask|=uint8_t(1u<<i);
        if(solved.mask!=15)solved={};
    }
    const auto solvedSession=gamestate::LocalPlayer();const auto solvedHands=gamestate::HandsKey();
    AcquireSRWLockExclusive(&g_resolvedLock);
    g_resolved=solved;g_resolvedSession=solvedSession;g_resolvedHands=solvedHands;
    g_resolvedEpoch=in.worldEpoch;g_resolvedClass=h.cls;g_resolvedGeneration=HeroGen();g_resolvedAt=GetTickCount64();
    ReleaseSRWLockExclusive(&g_resolvedLock);
    if(written&&in.followTrackedNeck&&h.spine>=0&&h.head>=0) {
        static std::atomic<uint64_t> nextReport{0};auto before=nextReport.load();const auto now=GetTickCount64();
        if(now>=before&&nextReport.compare_exchange_strong(before,now+5000)) {
            // as drawn: the eye point back at the drawn scale, standing = the eyes' height then
            const auto eye=V3{in.eyeModel[0]*drawScale,in.eyeModel[1]*drawScale,in.eyeModel[2]*drawScale},chest=Pos(newW[h.spine]);
            char message[340];std::snprintf(message,sizeof message,
                "VR body pose: class=%d bones=%d head=%d neck=%d spine=%d hidden=%u aligned=%d eye=%.2f,%.2f,%.2f chest=%.2f,%.2f,%.2f standing=%.2f form=%d scale=%.2f legs_held=%.2f",
                h.cls,n,h.head,h.neck,h.spine,unsigned(std::count(h.inNeck.begin(),h.inNeck.end(),char(1))),trackedNeckApplied,
                eye.x,eye.y,eye.z,chest.x,chest.y,chest.z,h.eyeY*drawScale,h.form,drawScale,legHold);
            framevr::logging::Write(message);
        }
    }
    if(written&&trackedNeckApplied) {
        static std::atomic<unsigned> reported{0};
        const unsigned bit=1u<<(h.cls>=0&&h.cls<8?h.cls:8);
        if(!(reported.fetch_or(bit)&bit)) {
            char message[160];
            std::snprintf(message,sizeof message,"VR body: tracked-neck alignment active; hero class=%d, grounded leg chains=%d",h.cls,
                int(h.leg[0][2]>=0)+int(h.leg[1][2]>=0));
            framevr::logging::Write(message);
        }
    }
#endif
}

#if D2RVR_FIRST_PERSON
// A held weapon has a skeleton of its own (root > translate > anim > cog > alt_cog, the club's; bows
// add their string), its model skinned to it, and the game animates it with the hero: walking turned a
// great axe along the arm inside the hand, whatever its attach bone did (2026-10-06 - the attach bone
// was held fast, the 2H diag showed it never moved to the other wrist). With the arms on the controllers
// (in.holdGrip) a melee weapon's own skeleton keeps the pose it had while the hero's animation held it
// as the grip does (g_weaponCalm, standing) - not its bind pose: that lay the axe along the forearm.
// Bows and crossbows keep theirs animated (the string). Every unit's held weapons, NPCs' too - nothing
// yet tells the hero's apart.
struct WeaponItem { bool held = false; int count = 0; std::vector<Mat> pose, last; bool havePose = false; ULONGLONG stillSince = 0; };
SRWLOCK g_itemLock = SRWLOCK_INIT;
std::map<std::pair<uintptr_t, uintptr_t>, WeaponItem> g_items;
// for vrcam's log: weapon skeletons met, poses remembered / held, the last one's model and bone count
std::atomic<uint32_t> g_itemNew{0}, g_itemCaught{0}, g_itemHeld{0}, g_itemCalls{0};
SRWLOCK g_itemNameLock = SRWLOCK_INIT;
std::string g_itemName;
std::atomic<int> g_itemBones{0};
// held-weapon SkeletonInstances met lately (for the entity diag): self -> when
SRWLOCK g_itemSelfLock = SRWLOCK_INIT;
std::map<uintptr_t, ULONGLONG> g_itemSelves;

void HoldWeaponItem(uintptr_t self) {
    bool hold;
    AcquireSRWLockShared(&g_inLock); hold = g_in.mode == 2 && g_in.holdGrip; ReleaseSRWLockShared(&g_inLock);
    if (!hold) return;
    uintptr_t modelInst = 0, skel = 0;
    if (!Get(self + 0x08, &modelInst) || !Get(modelInst + 0x08, &skel)) return;
    const auto key = std::make_pair(self, skel);
    WeaponItem w; bool have = false;
    AcquireSRWLockShared(&g_itemLock);
    if (const auto it = g_items.find(key); it != g_items.end()) { w = it->second; have = true; }
    ReleaseSRWLockShared(&g_itemLock);
    if (!have) {
        uintptr_t nameObj = 0, nameP = 0, bones = 0; int32_t count = 0;
        Get(self, &nameObj); Get(nameObj + 8, &nameP);
        const std::string model = Str(nameP);
        if (model.find("/items/") != std::string::npos && model.find("dropped") == std::string::npos) {
            Get(skel + 8, &count);
            AcquireSRWLockExclusive(&g_itemNameLock); g_itemName = model; ReleaseSRWLockExclusive(&g_itemNameLock);
            g_itemBones.store(count);
            g_itemNew++;
        }
        if (model.find("/items/weapon/") != std::string::npos && model.find("/bow/") == std::string::npos &&
            model.find("crossbow") == std::string::npos && Get(skel + 8, &count) && Get(skel + 0xC, &bones) && count > 0 && count <= 64) {
            w.held = true; w.count = count;
        }
        AcquireSRWLockExclusive(&g_itemLock);
        if (g_items.size() > 4096) g_items.clear();
        g_items[key] = w;
        ReleaseSRWLockExclusive(&g_itemLock);
    }
    if (!w.held) return;
    g_itemCalls++;
    {
        AcquireSRWLockExclusive(&g_itemSelfLock);
        if (g_itemSelves.size() > 512) g_itemSelves.clear();
        g_itemSelves[self] = GetTickCount64();
        ReleaseSRWLockExclusive(&g_itemSelfLock);
    }
    uintptr_t world = 0, mats = 0; int32_t n = 0;
    if (!Get(self + 0x20, &world) || !Get(world, &n) || !Get(world + 4, &mats) || n != w.count || !mats) return;
    // The pose to keep: one the game's animation has held still for 0.4 s (standing - walking never
    // rests). g_weaponCalm (the attach bone in its grip) hardly ever read true: the grip may be taken
    // in another pose, and a stale pose was held instead (09:50).
    std::vector<Mat> now(n);
    if (!SafeCopy(now.data(), (const void*)mats, sizeof(Mat) * n)) return;
    bool still = (int)w.last.size() == n;
    for (int i = 0; i < n && still; ++i) {
        for (int r = 0; r < 3 && still; ++r) {
            const V3 a = Norm(V3{now[i].m[r * 4], now[i].m[r * 4 + 1], now[i].m[r * 4 + 2]});
            const V3 b = Norm(V3{w.last[i].m[r * 4], w.last[i].m[r * 4 + 1], w.last[i].m[r * 4 + 2]});
            still = Dot(a, b) > 0.99985f;   // under 1 deg since the last call
        }
        still = still && Len(Sub(Pos(now[i]), Pos(w.last[i]))) < 0.01f;
    }
    const ULONGLONG t = GetTickCount64();
    w.stillSince = still ? (w.stillSince ? w.stillSince : t) : 0;
    w.last = now;
    if (w.stillSince && t - w.stillSince > 400) { w.pose = now; w.havePose = true; g_itemCaught++; }
    AcquireSRWLockExclusive(&g_itemLock); g_items[key] = w; ReleaseSRWLockExclusive(&g_itemLock);
    if (w.havePose && !(w.stillSince && t - w.stillSince > 400)) {
        SafeWrite((void*)mats, w.pose.data(), sizeof(Mat) * n);
        g_itemHeld++;
    }
}
#endif

#ifdef D2RVR_NATIVE_OPENXR
struct MotionBowInput {bool active=false,drawing=false;float draw=0;ULONGLONG at=0;bool anchors=false;bow::Vec stringHand{},bowHand{};uint32_t stamp=0;};
SRWLOCK g_bowInputLock=SRWLOCK_INIT,g_bowRigLock=SRWLOCK_INIT;
MotionBowInput g_motionBow;
std::atomic<bool> g_bowLive{false};   // g_motionBow.active, read without the lock: every skeleton's pose asks (PoseMotionBow)
std::array<MotionBowInput,16> g_bowHistory{};size_t g_bowHistoryNext=0;
std::atomic<ULONGLONG> g_bowPosedAt{0};
std::atomic<ULONGLONG> g_bowAnchoredAt{0};
std::atomic<uint32_t> g_bowHeroGen{0};
struct MotionBowRig {
    bow::Rig rig;
    bow::ArrowMask arrows{};
    warlockbow::Bones holdBones{};   // the limbs and the string by name, for a reduced rig
    uintptr_t bones=0;
    uint32_t entity=0;
    bool entityKnown=false;
    ULONGLONG lookupAt=0;
};
framevr::AgedCache<std::pair<uintptr_t,uintptr_t>,MotionBowRig,framevr::PairHash> g_bowRigs{Remembered,RememberedFor,SweepEvery};
struct CrossbowRig {uintptr_t bones=0;int cog=-1;Mat relative{};uint32_t entity=0;bool entityKnown=false;ULONGLONG lookupAt=0;};
SRWLOCK g_crossbowRigLock=SRWLOCK_INIT;
framevr::AgedCache<std::pair<uintptr_t,uintptr_t>,CrossbowRig,framevr::PairHash> g_crossbowRigs{Remembered,RememberedFor,SweepEvery};

// The packed Granny model layout is shared with the skeleton reader above:
// model MeshBindings +0x54 (count/pointer), mesh BoneBindings +0x30,
// binding stride 0x2c: name +0, OBBMin +8, OBBMax +0x14. Read only bounded
// metadata belonging to the exact local hero; no asset extraction is needed.
bool CaptureShield(uintptr_t self,const ShieldContext& context,const HeroXform& hero) {
    ShieldStage(8);
    ShieldRenderSource source;source.self=self;source.hero=context.hero;
    source.parent=hero.entity;source.generation=context.generation;source.equipment=context.equipment;source.session=context.session;
    if(!Get(self+8,&source.model)||!Get(source.model+8,&source.skeleton)||
       !Get(source.skeleton+8,&source.count)||source.count<1||source.count>64||
       !Get(source.skeleton+0xC,&source.bones)||!source.bones)return false;
    ShieldStage(16);
    int meshes=0;uintptr_t bindings=0;
    if(!Get(source.model+0x54,&meshes)||meshes<1||meshes>16||!Get(source.model+0x58,&bindings)||!bindings)return false;
    ShieldStage(32);
    uintptr_t nameObject=0,pathPointer=0;Get(self,&nameObject);Get(nameObject+8,&pathPointer);
    const auto path=Str(pathPointer);
    const bool shieldPath=path.find("/items/armor/shield/")!=std::string::npos;
    // The bone names only once a mesh is the shield's: RefreshShield's scan
    // meets every skeleton in the game, and most have no shield mesh.
    std::array<std::string,64> names;bool named=false;
    for(int m=0;m<meshes;++m) {
        uintptr_t mesh=0,name=0,bounds=0;int count=0;
        if(!Get(bindings+uintptr_t(m)*8,&mesh)||!Get(mesh,&name)||(!shieldPath&&!framevr::guard::ShieldMesh(Str(name))))continue;
        for(int i=0;!named&&i<source.count;++i) {
            uintptr_t boneName=0;if(!Get(source.bones+uintptr_t(i)*0xA4,&boneName))return false;
            names[i]=Str(boneName);
        }
        named=true;
        ShieldStage(64);
        if(!Get(mesh+0x30,&count)||count<1||count>16||!Get(mesh+0x34,&bounds)||!bounds)return false;
        for(int b=0;b<count;++b) {
            const auto at=bounds+uintptr_t(b)*0x2C;ShieldBound bound;uintptr_t boneName=0;
            if(!Get(at,&boneName)||!Get(at+8,&bound.low)||!Get(at+0x14,&bound.high))return false;
            const auto label=Str(boneName);
            for(int i=0;i<source.count;++i)if(names[i]==label){bound.bone=i;break;}
            if(bound.bone<0||!framevr::guard::Finite(bound.low)||!framevr::guard::Finite(bound.high))return false;
            if(source.boundCount==int(source.bounds.size()))return false;
            source.bounds[source.boundCount++]=bound;
        }
    }
    if(!source.boundCount)return false;
    ShieldStage(128);
    {
        ecs::Locked locked(false);   // read only
        uint32_t index=0,parent=0;uintptr_t components=0;
        if(!ecs::EntityOf(self,&source.entity)||!ecs::Dense(ecs::g_xs,source.entity,&index)||
           !Get(ecs::g_xs+0x38,&components)||!components||
           !Get(components+uintptr_t(index)*kTransformSize+0xC0,&parent)||parent!=hero.entity)return false;
    }
    ShieldStage(256);
    AcquireSRWLockExclusive(&g_gunBoneLock);
    const bool current=g_shieldContext.pose.at==context.pose.at&&g_shieldContext.hero==context.hero&&
        g_shieldContext.generation==context.generation&&g_shieldContext.equipment==context.equipment&&g_shieldContext.session==context.session;
    if(current){g_shieldRenderSource=source;g_shieldEntity=source.entity;ShieldStage(512);}
    ReleaseSRWLockExclusive(&g_gunBoneLock);
    return current;
}
void RefreshShield(Posed& posed) {
    const uintptr_t self=posed.self;
    if(self!=g_heroSelf.load())return;
    ShieldStage(1);
    ShieldContext context;ShieldRenderSource source;
    AcquireSRWLockShared(&g_gunBoneLock);context=g_shieldContext;source=g_shieldRenderSource;ReleaseSRWLockShared(&g_gunBoneLock);
    if(!context.pose.at||context.hero!=self)return;
    ShieldStage(2);
    if(source.hero==self&&source.generation==context.generation&&source.equipment==context.equipment&&source.session==context.session) {
        uintptr_t model=0,skeleton=0,bones=0;int count=0;
        if(Get(source.self+8,&model)&&model==source.model&&Get(model+8,&skeleton)&&skeleton==source.skeleton&&
           Get(skeleton+8,&count)&&count==source.count&&Get(skeleton+0xC,&bones)&&bones==source.bones) {
            AcquireSRWLockShared(&ecs::g_lock);   // read only
            uintptr_t existing=0,components=0;uint32_t index=0,parent=0;
            const bool owned=ecs::SkeletonOf(source.entity,&existing)&&existing==source.self&&
                ecs::Dense(ecs::g_xs,source.entity,&index)&&Get(ecs::g_xs+0x38,&components)&&components&&
                Get(components+uintptr_t(index)*kTransformSize+0xC0,&parent)&&parent==source.parent;
            ReleaseSRWLockShared(&ecs::g_lock);if(owned)return;
        }
    }
    // Static shields may not get another pose callback after equipping. Scan
    // validated skeleton storage only while discovery is pending, once/second.
    static std::atomic<uint64_t> nextLook{0};auto next=nextLook.load();const auto now=GetTickCount64();
    if(now<next||!nextLook.compare_exchange_strong(next,now+1000))return;
    HeroXform hero;if(!HeroOf(posed,&hero))return;
    std::vector<uint64_t> components;
    {
        ecs::Locked locked(false);   // read only
        uintptr_t begin=0,end=0,data=0;
        if(!ecs::IsStorage(ecs::g_ss,ecs::g_vtS)||!Get(ecs::g_ss+0x20,&begin)||!Get(ecs::g_ss+0x28,&end)||
           end<begin||(end-begin)/4>32768||!Get(ecs::g_ss+0x38,&data)||!data)return;
        components.resize((end-begin)/4*(kSkeletonCompSize/8));
        if(!SafeCopy(components.data(),reinterpret_cast<void*>(data),components.size()*8))return;
    }
    ShieldStage(4);
    for(size_t i=0;i<components.size();i+=kSkeletonCompSize/8)
        if(CaptureShield(uintptr_t(components[i]),context,hero))return;
}

// Runtime model names need not be the asset's full archive path. Recognize
// the authored helper bones; the caller then requires exact hero ownership.
CrossbowRig LearnCrossbowRig(uintptr_t bones,int count) {
    CrossbowRig rig;rig.bones=bones;
    int cog=-1,bolt=-1,left=-1,right=-1;
    for(int i=0;i<count;++i) {
        uintptr_t n=0;if(!Get(bones+uintptr_t(i)*0xA4,&n))break;
        const auto bone=Str(n);if(bone=="cog")cog=i;if(bone=="bolt_helper")bolt=i;
        if(bone=="L_bowBend")left=i;if(bone=="R_bowBend")right=i;
    }
    if(cog>=0&&bolt>=0)g_crossbowStages.fetch_or(1);
    bow::Mat inverseCog,inverseBolt,inverseLeft,inverseRight,barrel;
    if(cog>=0&&bolt>=0&&left>=0&&right>=0&&SafeCopy(&inverseCog,reinterpret_cast<void*>(bones+uintptr_t(cog)*0xA4+0x50),sizeof inverseCog)&&
       SafeCopy(&inverseBolt,reinterpret_cast<void*>(bones+uintptr_t(bolt)*0xA4+0x50),sizeof inverseBolt)&&
       SafeCopy(&inverseLeft,reinterpret_cast<void*>(bones+uintptr_t(left)*0xA4+0x50),sizeof inverseLeft)&&
       SafeCopy(&inverseRight,reinterpret_cast<void*>(bones+uintptr_t(right)*0xA4+0x50),sizeof inverseRight)&&
       framevr::crossbow::BarrelInCog(inverseCog,inverseBolt,inverseLeft,inverseRight,barrel)) {
        memcpy(&rig.relative,&barrel,sizeof barrel);rig.cog=cog;
    }
    return rig;
}
// Read the held crossbow's authored bolt helper through its actual item/root
// transform. Never apply another player's, inventory preview's or dropped rig.
// The instance's model and skeleton are the pose call's own read of them (Identify), its bone
// count and bones one read (Boned): four reads of its own before, for every skeleton posed
// while a crossbow is held. And what the shared entry said of a skeleton that is no crossbow
// is noted by this thread (Noted): no lock, for NotedFor, while the skeleton and its bones -
// all the entry is checked against - are the ones noted.
void CaptureCrossbow(Posed& posed) {
    const uintptr_t self=posed.self;
    const auto now=GetTickCount64();
    if(!Identify(posed)||!Boned(posed))return;
    const uintptr_t skeleton=posed.skeleton,bones=posed.bones;const int count=posed.boneCount;
    if(count<4||count>64||!bones)return;
    Noted* const note=posed.note;
    if(note&&note->notCrossbowAt&&note->crossbowSkeleton==skeleton&&note->crossbowBones==bones&&now-note->notCrossbowAt<NotedFor)return;
    auto& rigs=g_crossbowRigs;
    const auto key=std::make_pair(self,skeleton);
    // A rig met for the first time is learned outside the lock: the other
    // render workers keep posing meanwhile. Most rigs are not crossbows.
    bool known=false,crossbow=false;
    AcquireSRWLockShared(&g_crossbowRigLock);
    if(const CrossbowRig* found=std::as_const(rigs).Find(key,now);found&&found->bones==bones){known=true;crossbow=found->cog>=0;}
    ReleaseSRWLockShared(&g_crossbowRigLock);
    if(!known) {
        SKELETON_IDENTIFYING;
        const CrossbowRig learned=LearnCrossbowRig(bones,count);crossbow=learned.cog>=0;
        framevr::CacheSweep swept;
        AcquireSRWLockExclusive(&g_crossbowRigLock);
        if(const CrossbowRig* found=rigs.Find(key,now);!found||found->bones!=bones)rigs.Put(key,learned,now,&swept);
        ReleaseSRWLockExclusive(&g_crossbowRigLock);
        hookstats::Forgot(hookstats::CrossbowRigs,swept,now);
    }
    if(!crossbow) {
        if(note){note->crossbowSkeleton=skeleton;note->crossbowBones=bones;note->notCrossbowAt=now?now:1;}
        return;
    }
    AcquireSRWLockExclusive(&g_crossbowRigLock);struct Unlock {SRWLOCK* lock;~Unlock(){ReleaseSRWLockExclusive(lock);}} unlock{&g_crossbowRigLock};
    CrossbowRig* const kept=rigs.Find(key,now);
    if(!kept||kept->bones!=bones||kept->cog<0)return;   // dropped meanwhile: learned again on its next pose
    auto& rig=*kept;
    g_crossbowStages.fetch_or(2);
    // Learn the item even if its skeleton is evaluated before the hero. Static
    // item poses need not be evaluated again after the hero becomes available.
    GunBoneOut attach;
    AcquireSRWLockShared(&g_gunBoneLock);attach=g_gunBone;ReleaseSRWLockShared(&g_gunBoneLock);
    if(!attach.crossbow||!attach.at||now-attach.at>100||attach.heroGeneration!=HeroGen())return;
    g_crossbowStages.fetch_or(4);
    HeroXform hero;if(!HeroTransform(&hero)||hero.self!=attach.hero)return;
    g_crossbowStages.fetch_or(8);
    {
        ecs::Locked locked(false);   // the registry is only read; the rig written here is under g_crossbowRigLock
        uintptr_t existing=0;
        if(!rig.entityKnown||!ecs::SkeletonOf(rig.entity,&existing)||existing!=self) {
            rig.entityKnown=false;if(rig.lookupAt&&now-rig.lookupAt<500)return;rig.lookupAt=now;
            if(!ecs::EntityOf(self,&rig.entity))return;rig.entityKnown=true;
        }
        g_crossbowStages.fetch_or(16);
        uint32_t index=0,parent=0;uintptr_t components=0;
        if(!ecs::Dense(ecs::g_xs,rig.entity,&index)||!Get(ecs::g_xs+0x38,&components)||!components||
           !Get(components+uintptr_t(index)*kTransformSize+0xC0,&parent)||parent!=hero.entity)return;
        g_crossbowStages.fetch_or(32);
    }
    // Discovery happens during posing; the game's item attachment is evaluated
    // later. Do not approximate it as item-local * selected wrist: attachment
    // overrides/secondary bones are applied by UpdateTransform too.
    AcquireSRWLockExclusive(&g_gunBoneLock);
    g_crossbowRenderSource={self,attach.hero,hero.entity,attach.heroGeneration,attach.equipment,count,rig.cog,rig.relative,now};
    g_crossbowEntity.store(rig.entity);
    ReleaseSRWLockExclusive(&g_gunBoneLock);
}
void RefreshCrossbow(uintptr_t hero) {
    if(hero!=g_heroSelf.load())return;
    GunBoneOut attach;
    AcquireSRWLockShared(&g_gunBoneLock);attach=g_gunBone;ReleaseSRWLockShared(&g_gunBoneLock);
    // Held again, or a rebuilt hero: a static crossbow posed while none was
    // held is looked for at once below, not within the second.
    static std::atomic<uint64_t> holding{0};
    const uint64_t holdingNow=attach.crossbow?(uint64_t(attach.heroGeneration)<<1)|1:0;
    const bool newlyHeld=holding.exchange(holdingNow)!=holdingNow;
    if(!attach.crossbow)return;
    std::vector<uintptr_t> items;
    AcquireSRWLockShared(&g_crossbowRigLock);
    g_crossbowRigs.Each([&](const std::pair<uintptr_t,uintptr_t>& key,const CrossbowRig& rig){if(rig.cog>=0)items.push_back(key.first);});
    ReleaseSRWLockShared(&g_crossbowRigLock);
    for(auto item:items){Posed held(item,nullptr);CaptureCrossbow(held);}   // not being posed: no note of it is kept
    AcquireSRWLockShared(&g_gunBoneLock);const auto source=g_crossbowRenderSource;ReleaseSRWLockShared(&g_gunBoneLock);
    if(source.hero==hero&&source.generation==attach.heroGeneration&&source.equipment==attach.equipment&&
       source.seen&&GetTickCount64()-source.seen<=100)return;
    // Also discover static held skeletons that were initialized before our
    // pose hook ran. Snapshot the same validated ECS storage as EntityOf;
    // never hold its lock while resolving an item or publishing a pose.
    static std::atomic<uint64_t> nextLook{0};if(newlyHeld)nextLook.store(0);
    auto next=nextLook.load();const auto now=GetTickCount64();
    if(now<next||!nextLook.compare_exchange_strong(next,now+1000))return;
    std::vector<uint64_t> components;
    {
        ecs::Locked locked(false);   // read only
        uintptr_t begin=0,end=0,data=0;
        if(!ecs::IsStorage(ecs::g_ss,ecs::g_vtS)||!Get(ecs::g_ss+0x20,&begin)||!Get(ecs::g_ss+0x28,&end)||
           end<begin||(end-begin)/4>32768||!Get(ecs::g_ss+0x38,&data)||!data)return;
        components.resize((end-begin)/4*(kSkeletonCompSize/8));
        if(!SafeCopy(components.data(),reinterpret_cast<void*>(data),components.size()*8))return;
    }
    for(size_t i=0;i<components.size();i+=kSkeletonCompSize/8) {
        {Posed item(uintptr_t(components[i]),nullptr);CaptureCrossbow(item);}   // not being posed: no note of it is kept
        AcquireSRWLockShared(&g_gunBoneLock);const auto captured=g_crossbowRenderSource;ReleaseSRWLockShared(&g_gunBoneLock);
        if(captured.hero==hero&&captured.generation==attach.heroGeneration&&captured.equipment==attach.equipment&&
           captured.seen&&GetTickCount64()-captured.seen<=100)break;
    }
}

// As CaptureCrossbow: the pose call's identity, one read for the bone count and bones, and this
// thread's note of a skeleton the shared entry says is neither the bow nor has an arrow to hide.
// g_bowRigLock was taken exclusively by every 4-64 bone skeleton's pose while a bow is drawn;
// now by the bows, and by any other once a second.
void PoseMotionBow(Posed& p) {
    const uintptr_t self=p.self;
    if(!g_bowLive.load(std::memory_order_relaxed))return;   // no bow in play: nothing below would match
    GunBoneOut attach;
    AcquireSRWLockShared(&g_gunBoneLock);attach=g_gunBone;ReleaseSRWLockShared(&g_gunBoneLock);
    MotionBowInput input;bool matched=false;
    AcquireSRWLockShared(&g_bowInputLock);
    if(g_motionBow.active&&attach.havePoseStamp)
        for(const auto& candidate:g_bowHistory)if(candidate.active&&candidate.stamp==attach.poseStamp){input=candidate;matched=true;break;}
    ReleaseSRWLockShared(&g_bowInputLock);
    const auto now=GetTickCount64();
    if(!matched||now-input.at>100||now-attach.at>100)return;
    if(!Identify(p)||!Boned(p))return;
    const uintptr_t skeleton=p.skeleton,bones=p.bones;const int count=p.boneCount;
    if(count<4||count>int(bow::MaxBones)||!bones)return;
    // Cache only small item rigs. Hero, corpse and other character rigs
    // fail the count check before a model-name read or ECS lookup.
    Noted* const note=p.note;
    if(note&&note->notBowAt&&note->bowSkeleton==skeleton&&note->bowBones==bones&&now-note->notBowAt<NotedFor)return;
    AcquireSRWLockExclusive(&g_bowRigLock);
    struct Unlock {~Unlock(){ReleaseSRWLockExclusive(&g_bowRigLock);}} unlock;
    const auto key=std::make_pair(self,skeleton);
    MotionBowRig* rig=g_bowRigs.Find(key,now);
    if(!rig||rig->bones!=bones) {
        SKELETON_IDENTIFYING;
        MotionBowRig learned;learned.bones=bones;
        uintptr_t object=0,name=0;Get(self,&object);Get(object+8,&name);
        const std::string path=Str(name);
        bool valid=path.find("/items/weapon/bow/")!=std::string::npos&&path.find("dropped")==std::string::npos;
        std::array<std::string,bow::MaxBones> names;
        std::array<std::string_view,bow::MaxBones> views;
        std::array<int,bow::MaxBones> parents{};
        for(int i=0;i<count&&valid;++i) {
            uintptr_t boneName=0;const auto at=bones+uintptr_t(i)*0xA4;
            valid=Get(at,&boneName)&&Get(at+8,&parents[i])&&!(names[i]=Str(boneName)).empty();views[i]=names[i];
        }
        if(valid)learned.arrows=bow::ArrowBones({views.data(),size_t(count)},{parents.data(),size_t(count)});
        if(valid)learned.holdBones=warlockbow::Find({views.data(),size_t(count)});
        valid=valid&&count==bow::Count;
        bow::Pose bind;
        for(int i=0;i<bow::Count&&valid;++i) {
            const auto at=bones+uintptr_t(i)*0xA4;int parent=0;uintptr_t boneName=0;bow::Mat inverse;
            valid=Get(at,&boneName)&&Str(boneName)==bow::Names[i]&&Get(at+8,&parent)&&parent==bow::Parents[i]&&
                  SafeCopy(&inverse,reinterpret_cast<const void*>(at+0x50),sizeof inverse)&&bow::Inverse(inverse,bind[i]);
        }
        if(valid)learned.rig.Learn(bind);
        framevr::CacheSweep swept;
        rig=&g_bowRigs.Put(key,learned,now,&swept);
        hookstats::Forgot(hookstats::BowRigs,swept,now);
    }
    auto& held=*rig;
    if(!held.rig.valid&&std::none_of(held.arrows.begin(),held.arrows.end(),[](bool arrow){return arrow;})) {
        if(note){note->bowSkeleton=skeleton;note->bowBones=bones;note->notBowAt=now?now:1;}
        return;
    }
    HeroXform hero;
    if(!HeroTransform(&hero))return;
    bow::Mat itemLocal;
    {
        ecs::Locked locked(false);   // the registry is only read; the rig written here is under g_bowRigLock
        uintptr_t existing=0;
        if(!held.entityKnown||!ecs::SkeletonOf(held.entity,&existing)||existing!=self) {
            held.entityKnown=false;
            if(held.lookupAt&&now-held.lookupAt<500)return;
            held.lookupAt=now;
            if(!ecs::EntityOf(self,&held.entity))return;
            held.entityKnown=true;
        }
        uint32_t index=0,parent=0;uintptr_t components=0;
        if(!ecs::Dense(ecs::g_xs,held.entity,&index)||!Get(ecs::g_xs+0x38,&components)||!components||
           !Get(components+uintptr_t(index)*kTransformSize+0xC0,&parent)||parent!=hero.entity)return;
        if(!SafeCopy(&itemLocal,reinterpret_cast<const void*>(components+uintptr_t(index)*kTransformSize),sizeof itemLocal)||!bow::Affine(itemLocal))return;
        // Full generational entity equality: an NPC's or dropped bow using
        // exactly the same asset must never be posed by our controller.
    }
    const uintptr_t world=p.worldPose;uintptr_t matrices=0;int worldCount=0;bow::Pose native,posed;
    if(!Get(world,&worldCount)||worldCount!=count||!Get(world+4,&matrices)||!matrices)return;
    // How the bow hangs on its attach bone, for a Warlock's (warlock_bow.h). One that does not tell keeps the last answer.
    const auto publishHold=[](const warlockbow::Hold& hold) {
        if(!hold.measured)return;
        AcquireSRWLockExclusive(&g_bowHoldLock);
        g_bowHold=hold;g_bowHoldGeneration=HeroGen();
        ReleaseSRWLockExclusive(&g_bowHoldLock);
    };
    if(!held.rig.valid) {
        if(held.holdBones.Known()) {
            bow::Mat upper,lower,string;
            const auto read=[&](int bone,bow::Mat& to) {
                return SafeCopy(&to,reinterpret_cast<const void*>(matrices+uintptr_t(bone)*sizeof to),sizeof to)&&bow::Affine(to);
            };
            if(read(held.holdBones.upper,upper)&&read(held.holdBones.lower,lower)&&read(held.holdBones.string,string))
                publishHold(warlockbow::FromBones(bow::Position(upper),bow::Position(lower),bow::Position(string),itemLocal));
        }
        // Hide only the local bow's built-in arrow. The independent native
        // projectile mesh (or the tracked guide fallback) supplies its pose.
        for(int i=0;i<count;++i)if(held.arrows[i]) {
            bow::Mat bone;
            if(SafeCopy(&bone,reinterpret_cast<const void*>(matrices+i*sizeof bone),sizeof bone)&&bow::Affine(bone)) {
                bow::HideArrow(bone);SafeWrite(reinterpret_cast<void*>(matrices+i*sizeof bone),&bone,sizeof bone);
            }
        }
        return;
    }
    if(!SafeCopy(native.data(),reinterpret_cast<const void*>(matrices),sizeof native))return;
    publishHold(warlockbow::FromRig(held.rig,native[bow::Cog],itemLocal));
    {   // Left-handed play (hand_swap_pose.h): which of the attach bone's axes runs across this bow's plane
        float alignment=0;
        const int axis=handswap::NearestAxis(bow::Multiply(native[bow::Cog],itemLocal),held.rig.AcrossPlane(),&alignment);
        g_bowPlaneAxis.store(axis>=0&&alignment>=.9f?((HeroGen()&0x3FFFFFFFu)<<2)|uint32_t(axis+1):0u,std::memory_order_relaxed);
    }
    bool posedAtHands=false;
    if(input.drawing&&input.anchors) {
        bow::Mat toHead,headToCog;
        memcpy(&toHead,&attach.leftToHead,sizeof toHead);
        toHead=bow::Multiply(native[bow::Cog],bow::Multiply(itemLocal,toHead));
        if(attach.hero==hero.self&&now-attach.at<150&&bow::Inverse(toHead,headToCog)) {
            const auto nock=bow::Vector(headToCog,input.stringHand+attach.handOffset)+bow::Position(headToCog);
            const auto line=bow::Vector(headToCog,input.bowHand-input.stringHand);
            posedAtHands=held.rig.DrawAt(native[bow::Cog],nock,line,true,posed);
        }
    }
    if(!posedAtHands&&!held.rig.Draw(native[bow::Cog],input.drawing?input.draw:0,input.drawing,posed))return;
    for(int i=0;i<count;++i)if(held.arrows[i])bow::HideArrow(posed[i]);
    // The native root/placement is authoritative; replace only the deforming
    // bones after cog. Continued override after release prevents a second,
    // delayed native wind-up. Basic-arrow release/costs are handled by bowvr.
    constexpr size_t first=bow::Cog+1;
    if(SafeWrite(reinterpret_cast<void*>(matrices+first*sizeof(bow::Mat)),posed.data()+first,(bow::Count-first)*sizeof(bow::Mat))) {
        g_bowHeroGen.store(HeroGen());g_bowPosedAt.store(now);
        g_bowAnchoredAt.store(posedAtHands?now:0);
    }
}
#endif

#ifdef D2RVR_NATIVE_OPENXR
// ---- A flail's chain swings (steamvr/flail_chain.h; [hands] flail_chain) ----
// After the game has posed a held flail's own skeleton (its class's animation of the chain), the chain's bones are laid
// where the chain and ball hang and swing from the handle in the world, as PoseMotionBow lays a bow's string. Only the
// local hero's held item (its transform's parent is his entity), only bones named as a flail's chain, and only while
// a flail is in a hand in first person (g_flailLive); anything not usable leaves the game's own pose, and says why once.
struct FlailRig {
    uintptr_t bones=0;
    framevr::flail::Rig rig;
    uint32_t entity=0;bool entityKnown=false,toldLaid=false,toldLeft=false;ULONGLONG lookupAt=0,leftSince=0;
    std::unique_ptr<framevr::flail::Swing> swing;   // a flail's only: its chains swing together (Khalim's balls meet)
};
SRWLOCK g_flailLock=SRWLOCK_INIT;   // the rigs, their swings and the report
framevr::AgedCache<std::pair<uintptr_t,uintptr_t>,FlailRig,framevr::PairHash> g_flailRigs{Remembered,RememberedFor,SweepEvery};
struct FlailReport {framevr::flail::Stats stats;unsigned flails=0,notHeld=0,noWorld=0;ULONGLONG windowAt=0,lastAt=0;};
FlailReport g_flailReport;   // under g_flailLock
// Ten seconds of the swing while a flail is out (or up to its last pose, put away): how often it was laid and stepped,
// hung afresh and carried and why, what was left to the game and why, the ball's fastest about the hand, its widest
// swing from hanging straight, and the links' worst stretch. Nothing while no flail is posed.
void TellFlails(ULONGLONG now) {
    FlailReport& r=g_flailReport;
    if(!r.windowAt){r.windowAt=r.lastAt=now;return;}
    const bool idle=now-r.lastAt>2000;
    if(!idle&&now-r.windowAt<10000){r.lastAt=now;return;}
    if(r.flails||r.notHeld||r.noWorld) {
        const auto& s=r.stats;
        const double seconds=double((idle?r.lastAt:now)-r.windowAt)/1000;
        char line[900];
        std::snprintf(line,sizeof line,"Frame flail chain: %.0f seconds: %u flail poses, %u laid (%u chains); %u flail frames (a stereo pair one), "
            "%u steps (%.2f a frame), %u laid again for the other eye (the item read moved up to %.1f cm between a frame's eyes); hung afresh %u "
            "(first %u, new sizes %u, lost %u), carried %u (pauses %u, jumps %u, snap turns %u); left to the game %u (not ours %u, no world %u, "
            "unusable %u%s%s); the ball up to %.1f m/s about the hand, swung out up to %.0f deg from hanging, links within %.1f%% of length",
            seconds,r.flails,s.poses,s.chains,s.frames,s.steps,s.frames?double(s.steps)/s.frames:0.0,s.again,s.eyesApart*100,
            s.starts+s.resized+s.lost,s.starts,s.resized,s.lost,s.pauses+s.jumps+s.turns,s.pauses,s.jumps,
            s.turns,r.notHeld+r.noWorld+s.refused,r.notHeld,r.noWorld,s.refused,s.refused?": ":"",s.refused?framevr::flail::Text(s.why):"",
            s.fastest,s.widest,s.stretch*100);
        framevr::logging::Write(line);
    }
    r={};r.windowAt=r.lastAt=now;
}
void PoseFlailChain(Posed& p) {
    namespace fc=framevr::flail;
    if(!g_flailLive.load(std::memory_order_relaxed))return;   // no flail out: nothing below would match
    if(!Identify(p)||!Boned(p))return;
    const uintptr_t self=p.self,skeleton=p.skeleton,bones=p.bones;const int count=p.boneCount;
    if(count<6||count>int(fc::MaxBones)||!bones)return;   // a flail's rig is 23 to 51 bones: heroes and most props fail here
    const auto now=GetTickCount64();
    Noted* const note=p.note;
    if(note&&note->notFlailAt&&note->flailSkeleton==skeleton&&note->flailBones==bones&&now-note->notFlailAt<NotedFor)return;
    AcquireSRWLockExclusive(&g_flailLock);
    struct Unlock {~Unlock(){ReleaseSRWLockExclusive(&g_flailLock);}} unlock;
    const auto key=std::make_pair(self,skeleton);
    FlailRig* rig=g_flailRigs.Find(key,now);
    if(!rig||rig->bones!=bones) {
        SKELETON_IDENTIFYING;
        FlailRig learned;learned.bones=bones;
        std::array<std::string,fc::MaxBones> names;std::array<std::string_view,fc::MaxBones> views;std::array<int,fc::MaxBones> parents{};
        bool valid=true;
        for(int i=0;i<count&&valid;++i) {
            uintptr_t boneName=0;const auto at=bones+uintptr_t(i)*0xA4;
            valid=Get(at,&boneName)&&Get(at+8,&parents[i])&&!(names[i]=Str(boneName)).empty();views[i]=names[i];
        }
        if(valid)learned.rig=fc::Find({views.data(),size_t(count)},{parents.data(),size_t(count)});
        if(learned.rig.Valid())learned.swing=std::make_unique<fc::Swing>();
        else if(learned.rig.why!=fc::RigWhy::NoLinks) {   // chain bones, but no chain the swing may move: for WatchFlails
            g_flailBroken.fetch_add(1,std::memory_order_relaxed);g_flailBrokenWhy.store(uint8_t(learned.rig.why),std::memory_order_relaxed);
        }
        framevr::CacheSweep swept;
        rig=&g_flailRigs.Put(key,std::move(learned),now,&swept);
        hookstats::Forgot(hookstats::FlailRigs,swept,now);
    }
    auto& held=*rig;
    if(!held.rig.Valid()||!held.swing) {
        if(note){note->flailSkeleton=skeleton;note->flailBones=bones;note->notFlailAt=now?now:1;}
        return;
    }
    TellFlails(now);
    // The local hero's own held item only (a monster's or another player's flail has the same bones), and where the
    // game placed it in the world: its transform's world matrix, as the last evaluation left it.
    HeroXform hero;
    if(!HeroTransform(&hero)){++g_flailReport.notHeld;return;}
    fc::Mat item;
    {
        ecs::Locked locked(false);   // the registry is only read; the rig written here is under g_flailLock
        uintptr_t existing=0;
        if(!held.entityKnown||!ecs::SkeletonOf(held.entity,&existing)||existing!=self) {
            held.entityKnown=false;
            if(held.lookupAt&&now-held.lookupAt<500){++g_flailReport.notHeld;return;}
            held.lookupAt=now;
            if(!ecs::EntityOf(self,&held.entity)){++g_flailReport.notHeld;return;}
            held.entityKnown=true;
        }
        uint32_t index=0,parent=0;uintptr_t components=0;
        if(!ecs::Dense(ecs::g_xs,held.entity,&index)||!Get(ecs::g_xs+0x38,&components)||!components||
           !Get(components+uintptr_t(index)*kTransformSize+0xC0,&parent)||parent!=hero.entity||
           !SafeCopy(&item,reinterpret_cast<const void*>(components+uintptr_t(index)*kTransformSize+0x40),sizeof item)) {
            // A monster's flail, another player's or one on the ground: this thread leaves it alone for NotedFor.
            ++g_flailReport.notHeld;g_flailOthers.fetch_add(1,std::memory_order_relaxed);
            if(note){note->flailSkeleton=skeleton;note->flailBones=bones;note->notFlailAt=now?now:1;}
            return;
        }
    }
    g_flailHeldAt.store(now,std::memory_order_relaxed);
    FlailWorld world;
    AcquireSRWLockShared(&g_flailWorldLock);world=g_flailWorld;ReleaseSRWLockShared(&g_flailWorldLock);
    if(!world.at||now<world.at||now-world.at>200||world.generation!=HeroGen()) {
        ++g_flailReport.noWorld;g_flailNoWorld.fetch_add(1,std::memory_order_relaxed);return;
    }
    uintptr_t matrices=0;int worldCount=0;
    if(!Get(p.worldPose,&worldCount)||worldCount!=count||!Get(p.worldPose+4,&matrices)||!matrices)return;
    static LARGE_INTEGER frequency{};if(!frequency.QuadPart)QueryPerformanceFrequency(&frequency);
    LARGE_INTEGER counter;QueryPerformanceCounter(&counter);
    const double time=double(counter.QuadPart)/double(frequency.QuadPart);
    ++g_flailReport.flails;
    // Every chain read first, then all swung together (Khalim's three balls keep apart), then all written.
    std::array<std::array<fc::Mat,fc::MaxLinks>,fc::MaxChains> native,out;
    fc::Bones chains;chains.chains=held.rig.chains;
    for(int c=0;c<held.rig.chains;++c) {
        const fc::Chain& chain=held.rig.chain[size_t(c)];
        for(int k=0;k<chain.count;++k)
            if(chain.bone[size_t(k)]>=count||
               !SafeCopy(&native[size_t(c)][size_t(k)],reinterpret_cast<const void*>(matrices+uintptr_t(chain.bone[size_t(k)])*sizeof(fc::Mat)),sizeof(fc::Mat)))
                return;
        chains.native[size_t(c)]={native[size_t(c)].data(),size_t(chain.count)};
        chains.out[size_t(c)]={out[size_t(c)].data(),size_t(chain.count)};
    }
    fc::World there;
    there.unitsPerMetre=world.unitsPerMetre;there.floor=world.floor;there.turn=world.turn;
    there.head={world.eyes[0],world.eyes[1],world.eyes[2]};
    fc::Stats stats;
    // One step a game frame: both eyes of a stereo pair are posed inside one draw of the game (vrcam's GameDrawSpan), the
    // second a pass later with the frame time held; it lays the first eye's very bones again (flail_chain.h Pose).
    uint32_t serial=0;
    const uint64_t frame=gamedraw::Now(&serial)?(uint64_t(serial)<<1|1u):0;
    const bool laid=held.swing->Pose(chains,item,there,time,stats,frame);
    if(laid)
        for(int c=0;c<held.rig.chains;++c) {
            const fc::Chain& chain=held.rig.chain[size_t(c)];
            for(int k=0;k<chain.count;++k)
                SafeWrite(reinterpret_cast<void*>(matrices+uintptr_t(chain.bone[size_t(k)])*sizeof(fc::Mat)),&out[size_t(c)][size_t(k)],sizeof(fc::Mat));
        }
    g_flailReport.stats.Add(stats);
    // Once for each held flail: its rig and the chain it swings, or why the game's animation keeps it (once that has
    // lasted a second, never laid: a flail just taken up may not be placed in its first frame).
    if(!laid&&!held.toldLaid&&!held.leftSince)held.leftSince=now?now:1;
    if(laid&&!held.toldLaid) {
        held.toldLaid=true;
        const fc::Swing& s=*held.swing;
        char line[400];
        std::snprintf(line,sizeof line,"Frame flail chain: the held flail's rig - %d chain(s) of %d links (%.2f m to the last joint, the ball %.2f m round "
            "%.2f m on; the item at %.0f %.0f %.0f in the world); its chain and ball swing from the handle ([hands] flail_chain=1; 0 leaves the "
            "game's animation)",held.rig.chains,held.rig.chain[0].count,s.ChainLength(0),s.BallSize(0),fc::BallReach*s.ChainLength(0),
            item.m[12],item.m[13],item.m[14]);
        framevr::logging::Write(line);
    } else if(!laid&&!held.toldLeft&&!held.toldLaid&&now-held.leftSince>=1000) {
        held.toldLeft=true;
        char line[400];
        std::snprintf(line,sizeof line,"Frame flail chain: the held flail's rig - %d chain(s), %d links - left to the game's animation: %s "
            "(the item at %g %g %g in the world, %.2f units a metre)",held.rig.chains,held.rig.links,fc::Text(stats.why),item.m[12],item.m[13],
            item.m[14],world.unitsPerMetre);
        framevr::logging::Write(line);
    }
}
// A flail in hand and, five seconds on, no posed skeleton was the hero's own held flail: one line why, each time one is
// taken up. (Once one is found, PoseFlailChain says whether its chain swings.)
void WatchFlails(bool live) {
    static SRWLOCK lock=SRWLOCK_INIT;static bool was=false,told=false;static ULONGLONG since=0;
    AcquireSRWLockExclusive(&lock);
    struct Unlock {~Unlock(){ReleaseSRWLockExclusive(&lock);}} unlock;
    const ULONGLONG now=GetTickCount64();
    if(live&&!was) {
        since=now;told=false;
        g_flailHeldAt.store(0);g_flailBroken.store(0);g_flailOthers.store(0);g_flailNoWorld.store(0);
    }
    was=live;
    if(!live||told||now-since<5000)return;
    told=true;
    if(g_flailHeldAt.load()>=since)return;
    const unsigned broken=g_flailBroken.load(),others=g_flailOthers.load(),noWorld=g_flailNoWorld.load();
    char line[500];
    if(!broken&&!others&&!noWorld)
        std::snprintf(line,sizeof line,"Frame flail chain: a flail is in hand, but in 5 s no item skeleton with a flail's chain bones (chain_bnd_jnt_NN, "
            "L_/C_/R_chain_NN) was posed - the game's animation moves its chain");
    else
        std::snprintf(line,sizeof line,"Frame flail chain: a flail is in hand, but in 5 s none of the posed flail skeletons was the hero's own - the "
            "game's animation moves its chain: %u with chain bones but no chain (%s), %u flail rigs not held by him (their transform's parent is "
            "not his entity), %u poses without his world",broken,broken?framevr::flail::Text(framevr::flail::RigWhy(g_flailBrokenWhy.load())):"none",
            others,noWorld);
    framevr::logging::Write(line);
}
#endif

#ifdef D2RVR_NATIVE_OPENXR
// Remote-only visual path: no local hero, weapon or damage cache writes.
// Arm/wrist mathematics reuse this module's existing helpers; reference design:
// diablo2-vr-port-main PoseRemoteHero (MPL-2.0).
bool PoseRemoteUpper(uintptr_t self,const Hero&h,const float*local) {
    if(h.form||!h.bindOk||h.head<0||h.spine<0||h.cls<0||self==g_heroSelf.load())return false;
    std::vector<RemoteUpperBody> targets;
    AcquireSRWLockShared(&g_remoteLock);
    if(GetTickCount64()-g_remoteAt<=500)targets=g_remoteBodies;
    ReleaseSRWLockShared(&g_remoteLock);
    if(targets.empty())return false;
    float pos[3];Mat model;
    if(!ecs::CandidatePosition(self,pos,nullptr,model.m))return false;
    std::vector<upperbodyrender::Candidate> candidates;
    for(const auto&r:targets)candidates.push_back({r.unit,r.classId,{r.worldPosition[0],r.worldPosition[1],r.worldPosition[2]}});
    int match=upperbodyrender::Match(candidates.data(),candidates.size(),h.cls,pos,local);
    if(match<0)return false;
    const auto&r=targets[match];
    if(r.nativeAttack){upperbodyskin::ForgetOwner(self);return true;} // native animation owns this actor only, for this attack
    uintptr_t world=0,mats=0,previous=0;int n=0;
    if(!Get(self+0x20,&world)||!Get(world,&n)||n!=h.count||!Get(world+4,&mats)||!mats)return true;
    std::vector<Mat> oldW(n);if(!SafeCopy(oldW.data(),reinterpret_cast<void*>(mats),sizeof(Mat)*n))return true;
    // Reject corpses and hidden duplicate rigs rather than animating them upright.
    if(oldW[h.head].m[13]<h.bind[h.head].m[13]*.35f)return true;
    std::vector<Mat> newW=oldW;
    V3 heading=RotOnly({sinf(r.worldYaw),0,cosf(r.worldYaw)},InvAffine(model));
    float yaw=atan2f(heading.x,heading.z),c=cosf(yaw),s=sinf(yaw);
    Mat turn{{c,0,-s,0, 0,1,0,0, s,0,c,0, 0,0,0,1}};
    const V3 pivot=Pos(oldW[h.spine]),bindPivot=Pos(h.bind[h.spine]);
    for(int i=0;i<n;++i)if(h.upper[i]){
        newW[i]=Mul(h.bind[i],turn);
        const V3 at=Add(pivot,RotOnly(Sub(Pos(h.bind[i]),bindPivot),turn));
        newW[i].m[12]=at.x;newW[i].m[13]=at.y;newW[i].m[14]=at.z;
    }
    // Keep native hand-local grip and weapon offsets on the tracked wrists.
    for(int side=0;side<2;++side)if(h.hand[side]>=0){
        std::vector<char> descendants(n,0);descendants[h.hand[side]]=1;
        Propagate(h,oldW,newW,descendants,h.hand[side]);
    }
    const auto baseW=newW;
    Input in{};in.wrist=true;in.userHeadM=r.userHeadM;
    memcpy(in.rot,r.rot,sizeof in.rot);
    const float upm=h.eyeY/std::max(.5f,r.userHeadM);
    const V3 eye=Add(Pos(newW[h.head]),RotOnly(Sub(h.eyeBind,Pos(h.bind[h.head])),turn));
    for(int side=0;side<2;++side){
        int u=h.upr[side],l=h.lwr[side],k=h.hand[side];
        if(!(r.handsValid&(1u<<side))||u<0||l<0||k<0)continue;
        V3 target=Add(eye,Scale(ToModel(r.hand[side],c,s),upm));
        Wrist wrist=PlanWrist(h,side,baseW,in,c,s);
        if(wrist.ok)target=Sub(target,Scale(wrist.point,.5f*wrist.reach));
        V3 shoulder=Pos(newW[u]);float l1=Len(Sub(Pos(newW[l]),shoulder)),l2=Len(Sub(Pos(newW[k]),Pos(newW[l])));
        if(l1<1e-4f||l2<1e-4f)continue;
        V3 pole=RotOnly({side==0?-.5f:.5f,-1,-.3f},turn);
        V3 elbow=Elbow(shoulder,l1,l2,target,pole);
        AimChain(h,u,l,k,elbow,target,baseW,newW);
        if(wrist.ok){ApplyWrist(newW[k],wrist);std::vector<char> descendants(n,0);descendants[k]=1;Propagate(h,baseW,newW,descendants,k);}
    }
    // Apply both final wrists and their actual authored weapon-slot frames as
    // one snapshot. In particular a sorceress staff can mount on the LEFT bone
    // while the local solver places it in the RIGHT controller's grip.
    if((r.handsValid&3)==3&&r.resolved.mask==15&&upperbody::Valid(r.resolved)){
        const float eyePoint[3]={eye.x,eye.y,eye.z};Mat solved[4];bool ready=true;
        const int bones[4]={h.hand[0],h.hand[1],h.weapon[0],h.weapon[1]};
        for(int i=0;i<4;++i)ready=ready&&bones[i]>=0&&bones[i]<n&&
            upperbodyrender::UnpackFrame(r.resolved.frame[i],eyePoint,upm,yaw,solved[i].m);
        if(ready){
            for(int side=0;side<2;++side){
                const int u=h.upr[side],l=h.lwr[side],k=h.hand[side];
                if(u<0||l<0||k<0)continue;
                const auto beforeReach=newW;
                Reach(h,side,Pos(solved[side]),true,c,s,beforeReach,newW,false,true);
                const auto beforeHand=newW;newW[k]=solved[side];
                std::vector<char> moved(n,0);moved[k]=1;Propagate(h,beforeHand,newW,moved,k);
            }
            for(int side=0;side<2;++side){
                const int wb=h.weapon[side];const auto beforeWeapon=newW;
                newW[wb]=solved[side+2];std::vector<char> moved(n,0);moved[wb]=1;
                Propagate(h,beforeWeapon,newW,moved,wb);
            }
        }
    }
    // Head's authored axes follow headset pitch/roll and world-facing yaw.
    Wrist head{};head.ok=true;head.det=1;
    const Mat inv=InvAffine(h.bind[h.head]);
    head.pLocal=Norm(RotOnly({0,0,1},inv));head.kLocal=Norm(RotOnly({0,1,0},inv));
    Q4 q=QMul(QAxis(1,0,0,r.headPitch*57.2957795f),QAxis(0,0,1,r.headRoll*57.2957795f));
    V3 forward=QRot(q,{0,0,-1}),up=QRot(q,{0,1,0});
    float f[3]={forward.x,forward.y,forward.z},v[3]={up.x,up.y,up.z};
    head.point=ToModel(f,c,s);head.along=ToModel(v,c,s);
    auto beforeHead=newW;ApplyWrist(newW[h.head],head);
    std::vector<char> descendants(n,0);descendants[h.head]=1;Propagate(h,beforeHead,newW,descendants,h.head);
    // Special attachments not parented under the wrist follow its delta too.
    for(int attach:{h.shieldAttach,h.twoHand})if(attach>=0){
        int side=attach==h.shieldAttach?1:0;
        if(attach==h.twoHand&&h.hand[0]>=0&&h.hand[1]>=0&&Len(Sub(Pos(oldW[attach]),Pos(oldW[h.hand[1]])))<Len(Sub(Pos(oldW[attach]),Pos(oldW[h.hand[0]]))))side=1;
        int k=h.hand[side];if(k<0||!(r.handsValid&(1u<<side)))continue;
        auto before=newW;newW[attach]=Mul(Mul(oldW[attach],InvAffine(oldW[k])),newW[k]);
        std::vector<char> moved(n,0);moved[attach]=1;Propagate(h,before,newW,moved,attach);
    }
    // Keep the native stride, but not its movement-direction yaw. Walking
    // backwards must not turn the pelvis/feet away from the VR-facing torso.
    Mat legsTurn{};legsTurn.m[0]=legsTurn.m[5]=legsTurn.m[10]=legsTurn.m[15]=1;
    if(h.pelvis>=0){
        Mat bind=h.bind[h.pelvis],animated=oldW[h.pelvis];
        bind.m[12]=bind.m[13]=bind.m[14]=animated.m[12]=animated.m[13]=animated.m[14]=0;
        const Mat delta=Mul(InvAffine(bind),animated);
        const V3 p=Pos(oldW[h.pelvis]);const float pivot[3]={p.x,p.y,p.z};
        upperbodyrender::FacingCorrection(atan2f(delta.m[8],delta.m[10]),yaw,pivot,legsTurn.m);
    }
    for(int i=0;i<n;++i){
        // A rigid yaw correction preserves stride articulation and foot height.
        if(!h.upper[i]&&i!=h.twoHand&&i!=h.shieldAttach&&i!=h.weapon[0]&&i!=h.weapon[1])newW[i]=Mul(oldW[i],legsTurn);
        for(float x:newW[i].m)if(!std::isfinite(x))return true;
    }
    if(SafeWrite(reinterpret_cast<void*>(mats),newW.data(),sizeof(Mat)*n)){
        Get(self+0x28,&previous);
        upperbodyskin::Publish(world,previous,newW[0].m,n,h.skel,self);
    }
    return true;
}

// ---- Held items collide (steamvr/held_collision.h; VR Settings > Combat > Weapons collide) ----
// Once per pose stamp, before the arms are posed: the items as the last pose drew them, carried by this pose's
// controllers to where they would be drawn with no push, are held apart by the solver; its pushes move the drawn
// hands (ControllerPoint). Everything read off the drawn skeleton afterwards - melee contact, the guard, the props,
// bottles and bodies - meets the corrected pose. The swing's speed still comes from the real controllers.
// Held items meet the world (steamvr/held_world.h): what the hands hold that meets it, at each change.
void HeldWorldChange(const framevr::held::Reach& reach,ULONGLONG now) {
    namespace hc=framevr::held;
    static uint64_t told=~0ull,said=~0ull;static ULONGLONG saidAt=0;
    const uint32_t lasting=reach.why&(hc::WorldOff|hc::View|hc::Form|hc::Bow|hc::TwoHands|hc::EmptyHand);
    const uint64_t key=uint64_t(reach.item[0])|uint64_t(reach.item[1])<<1|uint64_t(reach.shield[0])<<2|uint64_t(reach.shield[1])<<3|
                       uint64_t(reach.type[0]&0xff)<<8|uint64_t(reach.type[1]&0xff)<<16|uint64_t(lasting)<<24;
    if(key!=told)told=key;
    if(told==said||now-saidAt<500)return;
    said=told;saidAt=now;
    auto name=[](uint32_t t){return t<D2RVR_TYPE_COUNT?kD2RVRWeaponTypeNames[t]:"?";};
    char items[120]="nothing";int used=0;
    const char* armName[2]={"right","left"};
    for(int arm=0;arm<2;++arm)if(reach.item[arm]) {
        const int n=snprintf(items+used,sizeof items-used,"%s%s %s",used?" and ":"",armName[arm],reach.shield[arm]?"shield":name(reach.type[arm]));
        if(n>0&&size_t(n)<sizeof items-used)used+=n;
    }
    char line[320];
    if(lasting) {
        char why[160];hc::Reasons(lasting,why,sizeof why);
        snprintf(line,sizeof line,"Frame held world: %s, not meeting walls or the floor (%s)",items,why);
    } else snprintf(line,sizeof line,"Frame held world: the %s stop at walls, closed doors and the floor (VR Settings > Physics > Weapons hit walls)",items);
    framevr::logging::Write(line);
}
void HeldReport(const framevr::held::Gate& gate,const framevr::held::Reach& reach,ULONGLONG now) {
    namespace hc=framevr::held;
    // What the hands hold, at each change (at most twice a second; the last one is always told).
    static uint64_t told=~0ull,said=~0ull;static ULONGLONG saidAt=0;
    const uint32_t lasting=gate.why&(hc::Off|hc::View|hc::Form|hc::Bow|hc::TwoHands|hc::EmptyHand);
    const uint64_t key=uint64_t(gate.pair)|uint64_t(gate.arm[0])<<4|uint64_t(gate.type[0]&0xff)<<8|uint64_t(gate.type[1]&0xff)<<16|uint64_t(lasting)<<24;
    if(key!=told)told=key;
    if(told!=said&&now-saidAt>=500) {
        said=told;saidAt=now;char line[240];
        auto name=[](uint32_t t){return t<D2RVR_TYPE_COUNT?kD2RVRWeaponTypeNames[t]:"?";};
        const char* armName[2]={"right","left"};
        if(lasting) {
            char why[160];hc::Reasons(lasting,why,sizeof why);
            snprintf(line,sizeof line,"Frame held collisions: %s, not colliding (%s)",hc::PairName(gate.pair),why);
        } else if(gate.pair==hc::Pair::WeaponShield)
            snprintf(line,sizeof line,"Frame held collisions: weapon-shield - the %s hand's %s yields to the shield on the %s arm",
                armName[gate.arm[0]&1],name(gate.type[0]),armName[gate.arm[1]&1]);
        else snprintf(line,sizeof line,"Frame held collisions: weapon-weapon - %s (%s hand) and %s (%s hand) share each push, most to the faster hand",
                name(gate.type[0]),armName[gate.arm[0]&1],name(gate.type[1]),armName[gate.arm[1]&1]);
        framevr::logging::Write(line);
    }
    HeldWorldChange(reach,now);
    // Ten seconds of touches: how many, how deep, how many let through, the clanks, and what kept it off.
    static ULONGLONG windowAt=0;
    if(!windowAt)windowAt=now;
    if(now-windowAt<10000)return;
    windowAt=now;
    const hc::Stats s=g_heldSolver.TakeStats();
    const hc::WorldStats w=g_heldWorld.TakeStats();
    const HeldCost cost=g_heldCost;g_heldCost={};
    // Told while a pair is held too, touching or not (owner 2026-11-12: a Paladin's mace "just passes through" the
    // shield, and nothing was logged): what kept them apart is the question.
    if(s.contacts[0]||s.contacts[1]||gate.pair!=hc::Pair::None) {
        char why[200];hc::Reasons(s.why,why,sizeof why);char line[800];
        const HeldItems& items=g_heldItems;   // HeldCollide holds g_heldLock
        const float bladeLength=hc::BladeLength(gate.type[0]);   // the first item's (the one that yields)
        char nearest[32];
        if(s.nearest<1e8f)snprintf(nearest,sizeof nearest,"%.1f cm",s.nearest*100);else snprintf(nearest,sizeof nearest,"never measured");
        snprintf(line,sizeof line,"Frame held collisions: %u contacts (weapon-shield %u, weapon-weapon %u), deepest %.1f cm, pushes capped %u, "
            "haptic clanks %u, sounds %u (a knock of %.1f m/s, %.1f s apart), fastest touch %.1f m/s; ten seconds: %u steps, %u acting, %u with no "
            "usable shape, nearest %s; items %llu ms old: blade right=%d left=%d "
            "(length %.2f m), shield=%d on arm %d (box %.1f x %.1f x %.1f cm half; 2 measured, 3 guessed), shield mesh capture reached 0x%x of 0x3fff; excluded: %s",
            s.contacts[0]+s.contacts[1],s.contacts[0],s.contacts[1],s.deepest*100,s.capped,s.clanks,s.sounds,hc::KnockSoundSpeed,hc::KnockSoundGap,
            s.fastest,s.steps,s.acting,s.badShapes,nearest,
            items.at?(unsigned long long)(now-items.at):0ull,int(items.blade[0]),int(items.blade[1]),bladeLength,items.shield,items.shieldArm,
            hc::Length(items.plate.right)*100,hc::Length(items.plate.up)*100,hc::Length(items.plate.out)*100,g_shieldStagesSeen.exchange(0),why);
        framevr::logging::Write(line);
    }
    // The world (held_world.h): touches by what was met, what kept the items off it, the cells around the hands and
    // what was left out of them, and what the hook's step costs.
    const unsigned worldContacts=w.contacts[0]+w.contacts[1]+w.contacts[2];
    if(worldContacts||reach.Any()) {
        char why[200];hc::Reasons(w.why,why,sizeof why);
        auto cm=[](float m,char* out,size_t size){if(m<1e8f)snprintf(out,size,"%.1f cm",m*100);else snprintf(out,size,"-");};
        char wall[24],door[24],ground[24];cm(w.nearest[int(hc::Meets::Wall)],wall,sizeof wall);cm(w.nearest[int(hc::Meets::Door)],door,sizeof door);
        cm(w.nearest[int(hc::Meets::Floor)],ground,sizeof ground);
        char sample[64];
        if(cost.patch)snprintf(sample,sizeof sample,"%llu ms old",(unsigned long long)cost.patchAge);else snprintf(sample,sizeof sample,"none");
        static LARGE_INTEGER frequency{};if(!frequency.QuadPart)QueryPerformanceFrequency(&frequency);
        const double us=frequency.QuadPart?1e6/double(frequency.QuadPart):0;
        char line[720];
        snprintf(line,sizeof line,"Frame held world: %u contacts (walls %u, doors %u, floor %u), deepest %.1f cm, pushes capped %u, haptic clanks %u; "
            "ten seconds: %u steps, %u acting (%u with no wall sample), nearest wall %s, door %s, floor %s; wall sample %s; around the hands: "
            "%u wall cells (%u doors, %u inside a wall), left out %u object footprints, %u with no room, %u outside the sample; "
            "hook %.1f us a pose stamp (slowest %.1f us, %u stamps); excluded: %s",
            worldContacts,w.contacts[int(hc::Meets::Wall)],w.contacts[int(hc::Meets::Door)],w.contacts[int(hc::Meets::Floor)],w.deepest*100,w.capped,w.clanks,
            w.steps,w.acting,w.noWalls,wall,door,ground,sample,w.cells.walls,w.cells.doors,w.cells.inside,w.cells.objects,w.cells.unknown,w.cells.uncovered,
            cost.steps?double(cost.ticks)*us/cost.steps:0.0,double(cost.worst)*us,cost.steps,why);
        framevr::logging::Write(line);
    }
}
void HeldCollide(Input& in,Posed& posed,const Hero& hero) {
    namespace hc=framevr::held;
    AcquireSRWLockExclusive(&g_heldLock);
    if(!(in.havePoseStamp&&g_heldStep.stamped&&in.poseStamp==g_heldStep.stamp)) {
        static LARGE_INTEGER frequency{};if(!frequency.QuadPart)QueryPerformanceFrequency(&frequency);
        LARGE_INTEGER counter;QueryPerformanceCounter(&counter);
        const double clock=double(counter.QuadPart)/double(frequency.QuadPart);
        const ULONGLONG now=GetTickCount64();
        // The pose's time: its controllers' sample stamp (0.1 ms), else this clock.
        double time=clock;
        if(g_heldStep.primed)time=g_heldStep.time+(in.havePoseStamp&&g_heldStep.stamped?double(uint32_t(in.poseStamp-g_heldStep.stamp))*1e-4:
                                                   std::max(0.0,clock-g_heldStep.clock));
        // Where each controller is now (and the hands' offset), with no push.
        auto grip=[&](int arm){
            hc::Grip g;g.p={in.hand[arm][0]+in.handOffset[0],in.hand[arm][1]+in.handOffset[1],in.hand[arm][2]+in.handOffset[2]};
            const float* r=in.rot[arm];const float n=std::sqrt(r[0]*r[0]+r[1]*r[1]+r[2]*r[2]+r[3]*r[3]);
            if(n>.5f)g.q={r[0]/n,r[1]/n,r[2]/n,r[3]/n};
            return g;
        };
        const HeldItems& items=g_heldItems;
        const bool posedNow=items.at&&now-items.at<=150&&items.generation==HeroGen();
        hc::Gate gate=in.held;
        if(in.mode!=2)gate.why|=hc::View;
        hc::Input step;step.time=time;
        if(gate.pair!=hc::Pair::None) {
            const int A=gate.arm[0]&1,B=gate.arm[1]&1;
            if(!(in.handsValid&(1u<<A))||!(in.handsValid&(1u<<B)))gate.why|=hc::Untracked;
            if(!posedNow)gate.why|=hc::NotPosed;
            else {
                if(!items.blade[A])gate.why|=hc::PutAway;
                if(gate.pair==hc::Pair::WeaponWeapon){if(!items.blade[B])gate.why|=hc::PutAway;}
                else if(!items.shield||items.shieldArm!=B)gate.why|=hc::PutAway;
                else if(items.shield==1)gate.why|=hc::Unmeasured;
            }
            if(!gate.why) {
                step.a=hc::Out(grip(A),hc::Blade(items.grip[A],items.along[A],gate.type[0]));
                if(gate.pair==hc::Pair::WeaponWeapon)step.b=hc::Out(grip(B),hc::Blade(items.grip[B],items.along[B],gate.type[1]));
                else step.plate=hc::Out(grip(B),items.plate);
            }
        }
        step.gate=gate;
        const hc::Output out=g_heldSolver.Step(step);
        // Held items meet the world (held_world.h): each item where its controller holds it, moved by its push against
        // the other item, taken into the world by this pose's own mapping of the hands (the hero's place, the eye, the
        // camera's yaw); the floor and the wall cells under them; the pushes back into the hands' frame.
        hc::Reach reach=in.heldWorld;
        if(in.mode!=2)reach.why|=hc::View;
        hc::WorldInput world;world.time=time;
        static hc::Frame frame;   // the last pose's that had one (under g_heldLock): the pushes are turned back by it
        if(reach.Any()&&!reach.why) {
            HeroXform hx;Mat model;hc::Frame here;
            if(in.haveEye&&in.haveYaw&&HeroOf(posed,&hx,&model)&&(hx.parent&0xFFFFFu)==0xFFFFFu)
                here=hc::FrameOf(model.m,{in.eyeModel[0],in.eyeModel[1],in.eyeModel[2]},in.yawInModel,
                                 framevr::body::UnitsPerMetre(hero.eyeY>0?hero.eyeY:in.eyeModel[1],in.userHeadM,in.scale));
            if(here.ok)frame=here;else reach.why|=hc::NoFrame;
            if(!posedNow)reach.why|=hc::NotPosed;
            for(int arm=0;arm<2;++arm)if(reach.item[arm]) {
                if(!(in.handsValid&(1u<<arm))){reach.armWhy[arm]|=hc::Untracked;continue;}
                if(!posedNow)continue;
                if(reach.shield[arm]){if(!items.shield||items.shieldArm!=arm)reach.armWhy[arm]|=hc::PutAway;else if(items.shield==1)reach.armWhy[arm]|=hc::Unmeasured;}
                else if(!items.blade[arm])reach.armWhy[arm]|=hc::PutAway;
            }
            if(!reach.why) {
                for(int arm=0;arm<2;++arm)if(reach.Acts(arm)) {
                    const hc::Grip g=grip(arm);const hc::Vec pushed=out.push[arm];
                    hc::Shape& s=world.item[arm];
                    if(reach.shield[arm]) {
                        const hc::Plate p=hc::Out(g,items.plate);
                        s.plate=true;s.box={frame.Point(p.center+pushed),frame.Axis(p.right),frame.Axis(p.up),frame.Axis(p.out)};
                    } else {
                        const hc::Capsule c=hc::Out(g,hc::Blade(items.grip[arm],items.along[arm],reach.type[arm]));
                        s.blade={frame.Point(c.a+pushed),frame.Point(c.b+pushed),c.radius};
                    }
                }
                world.gate=reach;
                hc::Vec lo{},hi{};
                if(g_heldWorld.Need(world,lo,hi)) {
                    // The walls: the game thread samples the cells around the hero (vr/wall_cells.cpp), asked in the
                    // rendered world's units (one to its "metre"); each pose takes the newest sample's cells under the items.
                    const uint64_t session=gamestate::LocalPlayer();
                    wallcells::WantHeld({session,frame.heroUnits,frame.floorUnits,1.f},now);
                    hc::Surroundings& around=g_heldSurroundings;around.count=0;around.cells={};
                    hc::AddFloor(around,frame.FloorY(),lo,hi);
                    static framevr::bottles::Patch patch;   // under g_heldLock
                    g_heldCost.patch=false;
                    if(session&&wallcells::LatestHeld(patch)&&patch.session==session&&now>=patch.at&&now-patch.at<2000) {
                        hc::AddWalls(around,patch,frame.floorUnits,frame.unitsPerMetre,lo,hi);
                        g_heldCost.patch=true;g_heldCost.patchAge=now-patch.at;
                    }
                    world.world=&around;
                }
            }
        }
        world.gate=reach;
        const hc::WorldOutput worldOut=g_heldWorld.Step(world);
        g_heldStep.primed=true;g_heldStep.stamped=in.havePoseStamp;g_heldStep.stamp=in.poseStamp;g_heldStep.time=time;g_heldStep.clock=clock;
        for(int arm=0;arm<2;++arm) {
            hc::Vec push=out.push[arm];
            if(frame.ok)push=push+frame.Back(worldOut.push[arm]);
            const float length=hc::Length(push);
            if(length>hc::Cap)push=push*(hc::Cap/length);   // the hand never drawn farther than Cap off its controller
            g_heldStep.push[arm][0]=push.x;g_heldStep.push[arm][1]=push.y;g_heldStep.push[arm][2]=push.z;
        }
        // A clank: both hands when the two items met, the hand whose item struck the world when that did. The sound only
        // with the two items' hard knock (the solver's own rule and gap), or the world's from SoundSpeed; one not yet
        // played is kept.
        unsigned arms=out.clank?3u:0u;float strength=out.clank?out.strength:0.f;bool sound=out.sound;
        if(worldOut.clankArms){arms|=worldOut.clankArms;if(worldOut.strength>strength)strength=worldOut.strength;sound=sound||worldOut.speed>=hc::SoundSpeed;}
        if(arms)g_heldClank={true,strength,arms,sound||(g_heldClank.waiting&&g_heldClank.sound),now};
        HeldReport(gate,reach,now);
        LARGE_INTEGER done;QueryPerformanceCounter(&done);
        const uint64_t spent=uint64_t(done.QuadPart-counter.QuadPart);
        g_heldCost.ticks+=spent;g_heldCost.worst=std::max(g_heldCost.worst,spent);++g_heldCost.steps;
    }
    // The mirror world of left-handed bows and staves, and the game's own animation, take no push (never a pair there).
    const bool use=in.mode==2&&!in.leftHandedMirror;
    for(int arm=0;arm<2;++arm)for(int i=0;i<3;++i)in.heldPush[arm][i]=use?g_heldStep.push[arm][i]:0.f;
    ReleaseSRWLockExclusive(&g_heldLock);
}
#endif

#ifdef D2RVR_NATIVE_OPENXR
// ---- Where the hero's corpse lies (steamvr/corpse_beam.h) ----
std::atomic<bool> g_corpseWanted{false};
SRWLOCK g_corpseLock = SRWLOCK_INIT;
framevr::corpsebeam::Body g_corpse;   // g_corpseLock
// A player model lying down by the corpse's place: its hips as the game posed them, in the world.
// Read only. Not told apart by g_heroSelf: that may still be the body the hero died in.
void FindCorpse(Posed& posed, const Hero& h) {
    if (!g_corpseWanted.load(std::memory_order_relaxed) || h.form || h.head < 0 || size_t(h.head) >= h.bind.size()) return;
    const int hips = h.pelvis >= 0 ? h.pelvis : h.spine;
    if (hips < 0 || hips >= h.count) return;
    uintptr_t matrices = 0; Mat head, middle, place; float position[3]; HeroXform at;
    if (!Get(posed.worldPose + 4, &matrices) || !Get(matrices + uintptr_t(h.head) * 64, &head) ||
        !framevr::corpsebeam::Lying(head.m[13], h.bind[h.head].m[13]) || !Get(matrices + uintptr_t(hips) * 64, &middle) ||
        !ecs::CandidatePosition(posed.self, position, &at) || !PlacementOf(posed, at.entity, place.m)) return;
    const V3 p = Through(place, Pos(middle)), top = Through(place, Pos(head));
    AcquireSRWLockExclusive(&g_corpseLock);
    g_corpse.Offer(posed.self, {place.m[12], place.m[13], place.m[14]}, {p.x, p.y, p.z}, {top.x, top.y, top.z});
    ReleaseSRWLockExclusive(&g_corpseLock);
}
#endif

void Arms(Posed& posed) {
    const uintptr_t self = posed.self;

    // The hero is looked for even while nothing is done to him: his SkeletonInstance is what
    // vrcam's facing is found from (HeroTransform), and that is needed before the body can turn.
    if (!g_inActive.load(std::memory_order_relaxed) && !g_trackHero.load()) return;
    if (!Identify(posed)) return;
    const uintptr_t skel = posed.skeleton;
    const auto key = std::make_pair(self, skel);
    const ULONGLONG met = GetTickCount64();
    // Nearly every skeleton is not the hero's: this thread's note of that, no lock. The note is
    // for this skeleton (an instance address the game reuses for another model has another), and
    // void once any hero rig was forgotten - what it was taken from may be gone.
    Noted& note = *posed.note;
    const uint32_t forgot = g_heroesForgot.load(std::memory_order_acquire);
    std::shared_ptr<const Hero> rig;
    if (!(note.notHeroAt && note.skeleton == skel && note.forgot == forgot && met - note.notHeroAt < NotedFor)) {
        bool have = false;
        AcquireSRWLockShared(&g_heroLock);
        if (const auto* found = std::as_const(g_heroes).Find(key, met)) { rig = *found; have = true; }
        ReleaseSRWLockShared(&g_heroLock);
        if (!have) {
            SKELETON_IDENTIFYING;
            auto learned = std::make_shared<Hero>();
            if (Learn(self, learned.get()) && learned->count > 0) rig = std::move(learned);
            framevr::CacheSweep swept;
            AcquireSRWLockExclusive(&g_heroLock);
            g_heroes.Put(key, rig, met, &swept);
            if (swept.Dropped()) g_heroesForgot.fetch_add(1, std::memory_order_release);
            ReleaseSRWLockExclusive(&g_heroLock);
            hookstats::Forgot(hookstats::HeroRigs, swept, met);
        }
        if (!rig) { note.skeleton = skel; note.forgot = forgot; note.notHeroAt = met ? met : 1; }
        else note.notHeroAt = 0;
    }

    if (!rig) {
#ifdef D2RVR_DEVELOPER
        if (GetTickCount64() < g_partsUntil.load()) {   // room-scale diagnostics: a skeleton not taken as a body, at the hero?
            float playerPosition[3],eyeGround[2];bool eyeGroundOk;
            AcquireSRWLockShared(&g_inLock);memcpy(playerPosition,g_heroPos,sizeof playerPosition);
            memcpy(eyeGround,g_eyeGround,sizeof eyeGround);eyeGroundOk=g_eyeGroundOk;ReleaseSRWLockShared(&g_inLock);
            float position[3];uintptr_t world=0;int32_t bones=0;
            if (ecs::CandidatePosition(self, position) && Get(self + 0x20, &world) && Get(world, &bones)) {
                const float atHero=std::hypot(position[0]-playerPosition[0],position[2]-playerPosition[2]);
                const float atEye=eyeGroundOk?std::hypot(position[0]-eyeGround[0],position[2]-eyeGround[1]):-1.f;
                if (atHero < 3.f || (atEye >= 0 && atEye < 3.f)) {
                    PartSeen seen{self,bones,atHero,atEye};SkeletonFile(self,seen.name,sizeof seen.name);
                    AcquireSRWLockExclusive(&g_partsLock);NotePart(g_parts,g_partCount,seen);ReleaseSRWLockExclusive(&g_partsLock);
                }
            }
        }
#endif
        return;
    }
    // A hero's rig (a player model, or a form's): only now is the input copied.
    const Hero& hero = *rig;
    Input in;
    float playerPosition[3],eyeGround[2];bool eyeGroundOk;
    AcquireSRWLockShared(&g_inLock); in = g_in;memcpy(playerPosition,g_heroPos,sizeof playerPosition);
    memcpy(eyeGround,g_eyeGround,sizeof eyeGround);eyeGroundOk=g_eyeGroundOk; ReleaseSRWLockShared(&g_inLock);
    const bool active = InputActive(in);
    if (!active && !g_trackHero.load()) return;   // Set changed it since the look above

    if (hero.count <= 0) return;
#ifdef D2RVR_NATIVE_OPENXR
    FindCorpse(posed,hero);
    if(PoseRemoteUpper(self,hero,playerPosition))return;
#endif

    // A shapeshift form's rig (an enemy model) is the hero's only while the player is in that form -
    // or, as the game swaps the models, once the rig the state sample still names is no longer
    // drawn: the sample trails the swap, and the form's first frames were the game's own beast.
    bool ahead = false;
    if (hero.form && hero.form != in.shapeForm) {
#ifdef D2RVR_NATIVE_OPENXR
        // any class: a druid, or a hero shifted by an item (Beast, Wolfhowl)
        ahead = framevr::shapeshift::RigJustGone(GetTickCount64(), g_rigPosedAt[std::clamp(in.shapeForm, 0, 2)].load());
#endif
        if (!ahead) return;
    }
#ifdef D2RVR_NATIVE_OPENXR
    // Standing, not a corpse: by the head's height - a form's by its hips'. The game's own
    // werewolf bites low (its head under a third of its rest height through each attack),
    // and those frames were left to the game: its unscaled beast lunging out ahead of the eyes.
    const int stand=hero.form&&hero.pelvis>=0&&hero.pelvisY>2.0f?hero.pelvis:hero.head;
    float position[3],head[16];const uintptr_t pose=posed.worldPose;uintptr_t matrices=0;   // the world pose: read with the identity above
    if(hero.head<0||size_t(hero.head)>=hero.bind.size()||stand<0||size_t(stand)>=hero.bind.size()||
       !ecs::CandidatePosition(self,position,&posed.hero,posed.heroLocal)||
       !Get(pose+4,&matrices)||
       !SafeCopy(head,reinterpret_cast<const void*>(matrices+uintptr_t(stand)*64),sizeof head)){++g_neckWhy[WhyNoPosition];return;}
    // Standing at the hero's spot, or under your eyes: stepped away in the room the drawn body stands
    // under you, and past 3 units (about 0.7 m) it was refused and left to the game, the legs back at the
    // room's centre (owner, 2026-11-08: "my legs are staying attached to the center of the room").
    const bool atPlayer=framevr::LocalStandingBodyInRoom(position[0],position[2],playerPosition[0],playerPosition[2],eyeGroundOk,eyeGround[0],eyeGround[1],
                                                         head[13],hero.bind[stand].m[13]);
    const ULONGLONG stoodAt=g_heroStoodAt.load(),poseAt=GetTickCount64();
    if(!atPlayer&&!framevr::TrailingHero(!hero.form&&stoodAt&&self==g_heroSelf.load(),poseAt>stoodAt?poseAt-stoodAt:0,
                                         position[0],position[2],playerPosition[0],playerPosition[2],head[13],hero.bind[stand].m[13])) {
        ++g_neckWhy[WhyNotStanding];
        const float apart=std::hypot(position[0]-playerPosition[0],position[2]-playerPosition[2]);
        for(float was=g_neckApart.load();apart<was&&!g_neckApart.compare_exchange_weak(was,apart);){}
        ReportNeckFollow();
#ifdef D2RVR_DEVELOPER
        if(hero.form&&std::hypot(position[0]-playerPosition[0],position[2]-playerPosition[2])<=2.0f)++g_formUnstanding;
#endif
        return;
    }
    // and standing where the player does, not merely near: a summon can share the rig
    if(hero.form) {
        float apart=std::hypot(position[0]-playerPosition[0],position[2]-playerPosition[2]);
        if(eyeGroundOk)apart=std::min(apart,std::hypot(position[0]-eyeGround[0],position[2]-eyeGround[1]));   // room-scale, as above
#ifdef D2RVR_DEVELOPER
        static std::atomic<uint64_t> toldAt{0};
        if(apart>2.0f&&GetTickCount64()-toldAt.load()>5000) {
            toldAt=GetTickCount64();char line[160];
            snprintf(line,sizeof line,"Frame shapeshift body: %s rig %.2f units from the player - not the hero",framevr::shapeshift::Name(hero.form),apart);
            framevr::logging::Write(line);
        }
#endif
        if(apart>2.0f)return;
        const auto now=GetTickCount64();bool mine;
        AcquireSRWLockExclusive(&g_formLock);
        mine=self==g_formSelf;
        if(!mine&&(!framevr::shapeshift::RigDrawn(now,g_formSelfAt)||apart+.5f<g_formApart)){g_formSelf=self;mine=true;}
        if(mine){g_formSelfAt=now;g_formApart=apart;}
        ReleaseSRWLockExclusive(&g_formLock);
        if(!mine) {
#ifdef D2RVR_DEVELOPER
            ++g_formOther;ReportFormFrames();
#endif
            return;
        }
        g_formPosedAt.store(now);g_rigPosedAt[hero.form].store(now);
#ifdef D2RVR_DEVELOPER
        if(ahead)++g_formAhead;
        ReportFormFrames();
#endif
    }
    // in form, the druid's own model (should the game still pose it) is not the hero - while the
    // form's is still drawn: back from a form, the sample trails the swap as it did going in
    else if(in.shapeForm&&framevr::shapeshift::RigDrawn(GetTickCount64(),g_formPosedAt.load()))return;
    else g_rigPosedAt[0].store(GetTickCount64());
#endif
#ifdef D2RVR_NATIVE_OPENXR
    if(offlinedifficulty::ClientMode()>0){
        static upperbodyrender::LocalRig owner;
        const auto now=GetTickCount64(),session=gamestate::LocalPlayer();
        AcquireSRWLockExclusive(&g_remoteLock);
        bool ambiguous=false;
        if(now-g_remoteAt<=500)for(const auto& peer:g_remoteBodies){
            if(upperbodyrender::Distance(position,peer.worldPosition)<=16.f){ambiguous=true;break;}
        }
        const bool mine=owner.Accept(session,self,posed.hero.entity,hero.form,now,ambiguous);
        if(mine)NoteHero(self);
        ReleaseSRWLockExclusive(&g_remoteLock);
        if(!mine)return; // Leave an overlapping non-owner to its native pose, not local head/hands.
    }else
#endif
    NoteHero(self);
#ifdef D2RVR_NATIVE_OPENXR
    if(atPlayer)g_heroStoodAt.store(poseAt);   // only a pose at the player's spot renews it: a rig that stays away is let go
    // His transform, for this pose's helpers (HeroOf): the look-up above found it. HeroTransform
    // gives none without the game's base, nor does this.
    posed.heroPlaced = g_gameBase.load() ? 1 : -1;
#endif
    {   // room-scale diagnostics: the distinct hero bodies posed
        AcquireSRWLockExclusive(&g_partsLock);
        bool seen=false;for(int i=0;i<g_bodyCount;++i)seen=seen||g_bodies[i].self==self;
        ReleaseSRWLockExclusive(&g_partsLock);
        if(!seen){PartSeen body{self,hero.count};SkeletonFile(self,body.name,sizeof body.name);
                  AcquireSRWLockExclusive(&g_partsLock);NotePart(g_bodies,g_bodyCount,body);ReleaseSRWLockExclusive(&g_partsLock);}
    }
    if (!active) {++g_neckWhy[WhyInactive];ReportNeckFollow();return;}
    int why=in.followTrackedNeck?-1:WhyNotAsked;   // the first reason the body is not put under the neck this pose
    // The facing of this very frame, not of the last 10 ms tick - the hero only.
    if (in.haveYaw) if (const FreshFn f = g_fresh.load()) {
        float yaw = 0.0f, eye[3] = {}; bool eyeOk = false;
        if (f(&yaw, eye, &eyeOk)) {
            in.yawInModel = yaw;
            if (eyeOk) { memcpy(in.eyeModel, eye, sizeof eye); in.haveEye = true; }
            else {if(why<0&&in.followTrackedNeck)why=WhyNoEye;in.followTrackedNeck=false;}
        }
        else {if(why<0&&in.followTrackedNeck)why=WhyNoFacing;in.followTrackedNeck=false;}
    }
    if (in.mode == 2 || in.followTrackedNeck)
        if (const FreshHandsFn f = g_freshHands.load()) if(!f(&in)){if(why<0&&in.followTrackedNeck)why=WhyNoHands;in.followTrackedNeck=false;}
#ifdef D2RVR_NATIVE_OPENXR
    // A person's rig only: a form's paws hold nothing (and its gate says so; the pushes ease out meanwhile).
    if (!hero.form) HeldCollide(in, posed, hero);
    // Resolve frame availability here, after refreshing this pose's eye/head
    // sample. A timer tick between pairs must not disable just one eye's body.
    if(why<0&&in.followTrackedNeck&&!framevr::Active())why=WhyNoFrame;
    in.followTrackedNeck = in.followTrackedNeck && framevr::Active();
#endif
    if(why>=0)++g_neckWhy[why];
    // A form standing still: its legs and tail are held (the idle sways). Once per pair.
    float legHold = 1.0f;
    if (hero.form) {
        AcquireSRWLockExclusive(&g_formLock);
        if (in.havePoseStamp && g_legStamped && in.poseStamp == g_legStamp) legHold = g_legWeight;
        else {
            legHold = g_legHold.Step(GetTickCount64(), playerPosition[0], playerPosition[2]);
            g_legStamp = in.poseStamp; g_legStamped = in.havePoseStamp; g_legWeight = legHold;
        }
        ReleaseSRWLockExclusive(&g_formLock);
    }
    PoseBody(posed, hero, in, legHold);
}

#ifdef D2RVR_NATIVE_OPENXR
// ---- Bodies that give way (steamvr/limb_rig.h, [interactions] body_physics) ----
// Every pose of a monster or townsperson within reach of the player is posted
// for the physics with its limbs as posed; one the physics answers for is
// bent by that answer before it is drawn. The game's pose is what is posted,
// so the physics always works from the animation.
namespace bodies {
namespace limbs = framevr::limbs;
// Metres around the player: the bodies posted ([bodies] radius, SetLimbs). A body farther away
// costs only the look-up of its place (owner 2026-11-01: "limit the pushable bodies and physics
// to only a set radius around the player"; a player lost 10-15 fps to them with frame generation).
// 3 m: the hand's reach and the longest weapon, with a body's limbs out to the side.
constexpr float DefaultRadius = 3.0f, MinRadius = 1.5f, MaxRadius = 8.0f;
constexpr ULONGLONG Recheck = 250;     // ms between checks that an instance is still its entity's
constexpr size_t MaxModels = 256;
SRWLOCK g_lock = SRWLOCK_INIT;         // the models learned (g_models, g_unusable)
std::atomic<bool> g_live{false};       // known::g_bodiesOn, read without the lock: most poses stop here
// Every skeleton met, what it is: known::g_known, shared with look-at (KnownBody).
// Its farUntil: a body found beyond the radius is not looked at again before then (FarFor).
// How long a body found beyond the radius is left alone: the time it and the player, closing at
// ClosingSpeed, would need to bring it inside the radius; at most MaxFarFor. Each look costs about
// fifteen guarded reads, and natively each is a system call (framevr::ReadMemory): ~1 us apiece,
// 30-60 ms a second for a town's bodies when every one was looked at every frame (owner 2026-11-01).
constexpr float ClosingSpeed = 15.0f;   // m/s: a running player and a charging monster
constexpr ULONGLONG MaxFarFor = 2000;
ULONGLONG FarFor(float awayMetres, float radiusMetres) {
    const float gap = awayMetres - radiusMetres;
    return gap > 0 && std::isfinite(gap) ? std::min(MaxFarFor, ULONGLONG(gap / ClosingSpeed * 1000.0f)) : 0;
}
// Each model's limbs, learned once from its bones and meshes; never moved once made.
// Kept by the model's path: the game makes a model and skeleton for each monster.
struct Model {
    uint64_t key = 0;
    int bones = 0;
    std::array<int16_t, limbs::MaxBones> parents{};
    limbs::Layout layout{};
};
std::vector<std::unique_ptr<Model>> g_models;
std::set<uint64_t> g_unusable;
thread_local std::array<float, limbs::MaxBones * 16> t_pose, t_raw;
// Each instance's own pose from the game, kept across frames (limbs::GamePose): a body the
// game does not pose again (a corpse) still holds the pose bent for it last frame.
// g_keptLock guards the map only; a pose is taken, hashed and written back under its own
// instance's lock (the one lock for all of them made every worker wait on a 13 KB copy).
struct Kept { SRWLOCK lock = SRWLOCK_INIT; limbs::GamePose pose; std::atomic<ULONGLONG> seen{0}; };
SRWLOCK g_keptLock = SRWLOCK_INIT;
std::unordered_map<uintptr_t, std::shared_ptr<Kept>> g_kept;
std::atomic<ULONGLONG> g_keptPruned{0};
constexpr ULONGLONG KeptFor = 5000;   // ms an instance's kept pose outlives its last sight
std::shared_ptr<Kept> KeptOf(uintptr_t self, bool make) {
    std::shared_ptr<Kept> kept;
    AcquireSRWLockShared(&g_keptLock);
    if (const auto it = g_kept.find(self); it != g_kept.end()) kept = it->second;
    ReleaseSRWLockShared(&g_keptLock);
    if (!kept && make) {
        AcquireSRWLockExclusive(&g_keptLock);
        auto& slot = g_kept[self];
        if (!slot) slot = std::make_shared<Kept>();
        kept = slot;
        ReleaseSRWLockExclusive(&g_keptLock);
    }
    return kept;
}

// A model's limbs from its skeleton's bones: every mesh's per-bone boxes when
// the model has meshes; else (the game's characters load their skeleton from
// a file of its own, the body and parts are other models skinned to it) the
// bones' segments to their children as posed now.
bool Learn(uintptr_t model, uintptr_t skeleton, int count, const float* pose, Model& out, std::string* why, std::string* names) {
    uintptr_t bones = 0; int n = 0;
    if (!Get(skeleton + 8, &n) || n != count || !Get(skeleton + 0xC, &bones) || !bones) { *why = "the skeleton does not read"; return false; }
    std::map<std::string, int> index;
    std::vector<std::string> boneNames(static_cast<size_t>(n));
    std::array<bool, limbs::MaxBones> skip{};
    for (int i = 0; i < n; ++i) {
        uintptr_t name = 0; int32_t parent = -1;
        if (!Get(bones + uintptr_t(i) * 0xA4, &name) || !Get(bones + uintptr_t(i) * 0xA4 + 8, &parent) || parent >= i) { *why = "a bone does not read"; return false; }
        out.parents[size_t(i)] = int16_t(parent < 0 ? -1 : parent);
        boneNames[size_t(i)] = Str(name);
        skip[size_t(i)] = limbs::NotLimb(boneNames[size_t(i)]);
        index.emplace(boneNames[size_t(i)], i);
    }
    std::vector<limbs::Box> boxes(static_cast<size_t>(n), limbs::Box{});
    int bound = 0, meshes = 0; uintptr_t bindings = 0;
    if (!Get(model + 0x54, &meshes) || meshes < 1 || meshes > 64 || !Get(model + 0x58, &bindings) || !bindings) meshes = 0;
    for (int m = 0; m < meshes; ++m) {
        uintptr_t mesh = 0, list = 0; int count2 = 0;
        if (!Get(bindings + uintptr_t(m) * 8, &mesh) || !Get(mesh + 0x30, &count2) || count2 < 1 || count2 > limbs::MaxBones || !Get(mesh + 0x34, &list) || !list) continue;
        for (int b = 0; b < count2; ++b) {
            struct { uint64_t name; float low[3], high[3]; } binding;   // granny_bone_binding: name, OBBMin, OBBMax (packed to 4)
            if (!SafeCopy(&binding, reinterpret_cast<const void*>(list + uintptr_t(b) * 0x2C), 0x20)) break;
            const auto it = index.find(Str(uintptr_t(binding.name)));
            if (it == index.end()) continue;
            boxes[size_t(it->second)].Add({binding.low[0], binding.low[1], binding.low[2]}, {binding.high[0], binding.high[1], binding.high[2]});
            ++bound;
        }
    }
    *why = bound ? "mesh boxes" : "bone segments";
    if (!bound) limbs::SegmentBoxes(out.parents.data(), n, pose, skip.data(), boxes.data());
    out.bones = n;
    out.layout = limbs::Choose(out.parents.data(), n, boxes.data());
    for (int i = 0; i < out.layout.count; ++i) { if (i) *names += ", "; *names += boneNames[size_t(out.layout.bone[size_t(i)])]; }
    if (out.layout.count < 2) { *why = bound ? "fewer than two limbs in its meshes" : "fewer than two limbs in its bones"; return false; }
    return true;
}
const Model* ModelOf(uintptr_t self, uint64_t key, uintptr_t model, uintptr_t skeleton, int count, const float* pose) {
    AcquireSRWLockShared(&g_lock);
    const Model* found = nullptr;
    for (const auto& m : g_models) if (m->key == key && m->bones == count) { found = m.get(); break; }
    const bool unusable = g_unusable.count(key) > 0;
    ReleaseSRWLockShared(&g_lock);
    if (found || unusable) return found;
    auto learned = std::make_unique<Model>();
    std::string why, names;
    const bool ok = Learn(model, skeleton, count, pose, *learned, &why, &names);
    learned->key = key;
    uintptr_t nameObject = 0, namePointer = 0; Get(self, &nameObject); Get(nameObject + 8, &namePointer);
    char line[1024];
    if (ok) {
        const auto& l = learned->layout;
        std::snprintf(line, sizeof line, "Frame bodies: %s - %d limbs of %d bones, from its %s: %s", Str(namePointer).c_str(), l.count, count, why.c_str(), names.c_str());
    } else std::snprintf(line, sizeof line, "Frame bodies: %s - left as the game draws it (%s)", Str(namePointer).c_str(), why.c_str());
    AcquireSRWLockExclusive(&g_lock);
    const Model* result = nullptr;
    if (ok && g_models.size() < MaxModels) { g_models.push_back(std::move(learned)); result = g_models.back().get(); }
    else if (!ok) g_unusable.insert(key);
    ReleaseSRWLockExclusive(&g_lock);
    if (ok) ++limbs::Shared().learned;
    framevr::logging::Write(line);
    return result;
}

// A body bent here earlier and not bent this frame: its buffer goes back to the game's pose
// (a corpse is not posed again by the game, so it would keep the bend). The buffer as it is
// now is posed.held when look-at or Limbs has read it (with look-at's turn, should that not be
// written yet: the hash is of what the buffer is to hold), else it is read here.
bool Bent(uintptr_t self) {
    const auto kept = KeptOf(self, false);
    if (!kept) return false;
    AcquireSRWLockShared(&kept->lock);
    const bool bent = kept->pose.written != 0;
    ReleaseSRWLockShared(&kept->lock);
    return bent;
}
void PutBack(Posed& posed, uintptr_t matrices, int count) {
    const uintptr_t self = posed.self;
    if (!Bent(self)) return;
    const float* raw = posed.held;
    if (!raw) {
        if (!SafeCopy(t_raw.data(), reinterpret_cast<const void*>(matrices), size_t(count) * 64)) return;
        raw = t_raw.data();
    }
    const auto kept = KeptOf(self, false);
    if (!kept) return;
    AcquireSRWLockExclusive(&kept->lock);
    if (const float* game = kept->pose.Restore(raw, count))
        if (SafeWrite(reinterpret_cast<void*>(matrices), game, size_t(count) * 64)) {
            ++limbs::Shared().restored;
            // Written over look-at's turn: that write is not owed any more, and the head left in
            // the buffer is this pose's (looks::Finish).
            if (posed.owed) { std::copy(game, game + size_t(count) * 16, t_pose.begin()); posed.held = t_pose.data(); posed.owed = false; }
        }
    ReleaseSRWLockExclusive(&kept->lock);
}
// A skeleton instance's model, skeleton and pose buffer: false when they do not read. Read once
// a pose call (the identity's two reads, shared with Arms, and one for the buffer's header).
bool Buffer(Posed& p, uintptr_t& model, uintptr_t& skeleton, uintptr_t& matrices, int& count) {
    if (!p.buffer) {
        p.buffer = -1;
        unsigned char head[12];
        if (Identify(p) && p.worldPose > 0x10000 && SafeCopy(head, reinterpret_cast<const void*>(p.worldPose), sizeof head)) {
            memcpy(&p.count, head, 4); memcpy(&p.matrices, head + 4, 8);
            if (p.count >= 2 && p.count <= limbs::MaxBones && p.matrices) p.buffer = 1;
        }
    }
    if (p.buffer < 0) return false;
    model = p.model; skeleton = p.skeleton; matrices = p.matrices; count = p.count;
    return true;
}
float Away(const float placement[16], const float centre[3]) {
    const float dx = placement[12] - centre[0], dz = placement[14] - centre[2];
    return std::sqrt(dx * dx + dz * dz);
}

void Limbs(Posed& posed) {
    const uintptr_t self = posed.self;
    if (!g_live.load(std::memory_order_relaxed)) return;
    const ULONGLONG now = GetTickCount64();
    // Left alone until then, by this thread's note of what the look-up below last said.
    Noted& note = *posed.note;
    if (now < note.bodiesUntil) {
        if (note.bodiesFar && self != g_heroSelf.load(std::memory_order_relaxed)) { auto& b = limbs::Shared(); ++b.calls; ++b.outside; }
        return;
    }
    known::Shared(posed, now);   // the settings and what the instance is: look-at's look, when it took one
    const float* const centre = posed.centre; const float upm = posed.bodiesUpm, radius = posed.radius;
    const KnownBody& k = posed.body;
    if (!posed.bodiesOn || self == g_heroSelf.load(std::memory_order_relaxed)) return;
    if (posed.known && k.kind == limbs::Kind::None && now - k.at < known::OtherRecheck) { note.bodiesUntil = k.at + known::OtherRecheck; note.bodiesFar = false; return; }   // not a body (an item, a prop, a player)
    if (posed.known && k.kind != limbs::Kind::None && now < k.farUntil[ForBodies]) {   // far a moment ago (FarFor)
        note.bodiesUntil = k.farUntil[ForBodies]; note.bodiesFar = true;
        auto& b = limbs::Shared(); ++b.calls; ++b.outside; return;
    }
    // This hook's own cost, in the ten-second "Frame bodies:" line.
    auto& board = limbs::Shared();
    struct Timed {
        limbs::Board& board;
        std::chrono::steady_clock::time_point started = std::chrono::steady_clock::now();
        ~Timed() { board.micros += uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - started).count()); }
    } timed{board};
    ++board.calls;
    const float reach = radius * upm;
    // A known body beyond the radius stops here, before its identity is checked again or its pose
    // read: in a town most bodies are, and each would cost a look-up of its model and entity.
    float placement[16];
    bool placed = false;
    if (posed.known && k.kind != limbs::Kind::None && k.entity && PlacementOf(posed, k.entity, placement)) {
        placed = true;
        if (const float away = Away(placement, centre); !(away <= reach)) {
            ++board.outside;
            // Left alone for a while; its pose read only when it was bent here (a body pushed, then left).
            if (const ULONGLONG wait = FarFor(away / upm, radius)) known::Far(posed, ForBodies, now, wait);
            if (Bent(self)) {
                uintptr_t model = 0, skeleton = 0, matrices = 0; int count = 0;
                if (Buffer(posed, model, skeleton, matrices, count)) PutBack(posed, matrices, count);
            }
            return;
        }
    }
    // What the instance is, rechecked now and then (known::Recheck), its entity kept.
    if (known::Recheck(posed, now, Recheck)) placed = false;
    if (k.kind == limbs::Kind::None) return;
    uintptr_t model = 0, skeleton = 0, matrices = 0; int count = 0;
    if (!Buffer(posed, model, skeleton, matrices, count)) return;
    if (ULONGLONG pruned = g_keptPruned.load(std::memory_order_relaxed); now > pruned && now - pruned > 2000 && g_keptPruned.compare_exchange_strong(pruned, now)) {
        AcquireSRWLockExclusive(&g_keptLock);
        for (auto it = g_kept.begin(); it != g_kept.end();) {   // one seen by a thread whose clock read is later than this one's is not old
            const ULONGLONG seen = it->second->seen.load(std::memory_order_relaxed);
            it = now > seen && now - seen > KeptFor ? g_kept.erase(it) : std::next(it);
        }
        ReleaseSRWLockExclusive(&g_keptLock);
    }
    // Not bent this frame: a bent pose the game has not posed over goes back to the game's.
    auto putBack = [&] { PutBack(posed, matrices, count); };
    if (!placed && !PlacementOf(posed, k.entity, placement)) { putBack(); return; }
    const float away = Away(placement, centre);
    // Out of reach; or a druid's own form, drawn with a wolf's or bear's model where the player stands.
    if (!(away <= reach)) { ++board.outside; putBack(); return; }
    if (k.form && away < 0.3f * upm) { putBack(); return; }
    // The buffer as it is now - with the head turned, when look-at turned it: that is what was
    // bent, kept as "the game's pose" and hashed when Limbs read the buffer after look-at's write,
    // and it is the same floats. Look-at has read the buffer (posed.held) or it is read here.
    if (!posed.held) {
        if (!SafeCopy(t_raw.data(), reinterpret_cast<const void*>(matrices), size_t(count) * 64)) return;
        posed.held = t_raw.data();
    }
    const float* const raw = posed.held;
    // The game's own pose: what the buffer holds, unless it is the pose bent here last frame.
    auto& pose = t_pose;
    const auto kept = KeptOf(self, true);
    AcquireSRWLockExclusive(&kept->lock);
    kept->seen.store(now, std::memory_order_relaxed);
    const bool posedAgain = kept->pose.Take(raw, count, pose.data());
    ReleaseSRWLockExclusive(&kept->lock);
    if (!posedAgain) ++board.kept;
    const Model* shape = ModelOf(self, k.model, model, skeleton, count, pose.data());
    if (!shape) { putBack(); return; }
    limbs::Rig rig;
    rig.entity = k.entity; rig.kind = k.kind; rig.at = now;
    rig.layout = k.model;
    if (!limbs::Capture(shape->layout, pose.data(), count, placement, upm, rig)) { putBack(); return; }
    board.Pose(rig); ++board.posed;
    limbs::Reaction answer;
    if (!board.Answer(k.entity, rig.layout, now, answer)) { putBack(); return; }
    if (!limbs::Apply(shape->layout, shape->parents.data(), pose.data(), count, placement, upm, answer)) { ++board.refused; putBack(); return; }
    if (!SafeWrite(reinterpret_cast<void*>(matrices), pose.data(), size_t(count) * 64)) return;
    posed.held = pose.data(); posed.owed = false;   // the one write: look-at's turn is in it
    ++board.bent;
    AcquireSRWLockExclusive(&kept->lock);
    kept->pose.Wrote(pose.data(), count);
    ReleaseSRWLockExclusive(&kept->lock);
}
}  // namespace bodies

// ---- Where monsters' corpses are drawn (steamvr/corpse_bodies.h) ----
// Only while a hand aims a corpse skill down with corpses near: each monster body posed by one of
// them is offered with the middle of its bones, as the buffer is drawn. Read only.
namespace corpses {
namespace limbs = framevr::limbs;
constexpr ULONGLONG Recheck = 500, Again = 80;   // ms: what the instance is; between two reads of one body
void Offer(Posed& posed) {
    auto& board = framevr::corpsebodies::Shared();
    if (!board.Wanted()) return;
    const ULONGLONG now = GetTickCount64();
    Noted& note = *posed.note;
    if (now < note.corpseUntil) return;
    known::Shared(posed, now);
    known::Recheck(posed, now, Recheck);
    const KnownBody& k = posed.body;
    if (k.kind != limbs::Kind::Monster) { note.corpseUntil = now + known::OtherRecheck; return; }
    note.corpseUntil = now + Again;
    float placement[16];
    if (!k.entity || !PlacementOf(posed, k.entity, placement)) return;
    const framevr::math::Vec root{placement[12], placement[13], placement[14]};
    if (!board.Near(root)) return;
    uintptr_t model = 0, skeleton = 0, matrices = 0; int count = 0;
    thread_local std::array<float, limbs::MaxBones * 16> bones;
    if (!bodies::Buffer(posed, model, skeleton, matrices, count) ||
        !SafeCopy(bones.data(), reinterpret_cast<const void*>(matrices), size_t(count) * 64)) return;
    framevr::math::Vec sum{};
    uint64_t pose = 1469598103934665603ull;
    for (int i = 1; i < count; ++i) {   // not the first: the root, at the unit's place
        const float* at = bones.data() + size_t(i) * 16 + 12;
        sum = sum + framevr::math::Vec{at[0], at[1], at[2]};
        for (int axis = 0; axis < 3; ++axis) { uint32_t bits; memcpy(&bits, at + axis, 4); pose = (pose ^ bits) * 1099511628211ull; }
    }
    board.Offer(posed.self, root, limbs::Point(placement, sum * (1.f / float(count - 1))), pose, now);
}
}  // namespace corpses

// ---- Heads turn to you (steamvr/look_at.h, [gameplay] look_at_you) ----
// Every pose of a monster, mercenary, summon or townsperson near the player has its neck and
// head turned to the player's eyes before it is drawn (and before bodies::Limbs bends it).
// Which skeleton is whose comes from the model's path and the renderer's registry, as for the
// bodies above; the head from its bones' names and bind matrices (lookat::Learn). No unit of
// the game's is read, so a dying body is told only by its pose: one fallen over is left alone,
// and so is one the game has stopped posing (lookat::Posing: a corpse, its death played out).
namespace looks {
namespace lookat = framevr::lookat;
namespace limbs = framevr::limbs;
static_assert(lookat::MaxBones == limbs::MaxBones, "one pose buffer size");
constexpr ULONGLONG Recheck = 500, KeptFor = 5000, ReportEvery = 10000;
constexpr size_t MaxModels = 256;
constexpr float Margin = 1.5f;   // metres past the range a body is still looked at, so its head eases back
constexpr lookat::Limits g_limits{};
SRWLOCK g_lock = SRWLOCK_INIT;     // the models learned (g_models, g_unusable)
std::atomic<bool> g_live{false};   // known::g_headsOn, read without the lock: most poses stop here
// What each skeleton met is: known::g_known, shared with the bodies (KnownBody).
// Each model's head, learned once from its skeleton; kept by the model's path, never moved once made.
struct Model { uint64_t key = 0; int bones = 0; std::array<int16_t, lookat::MaxBones> parents{}; lookat::Rig rig; };
std::vector<std::unique_ptr<Model>> g_models;
std::set<uint64_t> g_unusable;
// Each instance's head: how far it is turned, the game's pose it was turned from, and the head's
// matrix as the buffer was left (a pose the game has not posed over still holds it: turned again
// from the game's own pose, never from the turned one).
// g_headLock guards the map only. A head's own fields are under its lock: the game's pose (13 KB
// for a large rig) was copied under the one lock for every head, which made the workers queue.
// kind, seen and turned are read by the report and the pruning without it.
struct Head {
    SRWLOCK lock = SRWLOCK_INIT;
    lookat::Eased eased;
    std::vector<float> game;
    float left[16] = {};
    bool mine = false;
    lookat::Posing posing;   // when the game was last seen to pose it again: a corpse it poses no more
    std::atomic<limbs::Kind> kind{limbs::Kind::None};
    std::atomic<bool> still{false};   // posing.Moving said no at the last look (for the report)
    std::atomic<ULONGLONG> seen{0}, turned{0};
    std::chrono::steady_clock::time_point at{};
    bool timed = false;
};
SRWLOCK g_headLock = SRWLOCK_INIT;
std::unordered_map<uintptr_t, std::shared_ptr<Head>> g_heads;
std::atomic<ULONGLONG> g_pruned{0};
std::shared_ptr<Head> HeadOf(uintptr_t self, bool make) {
    std::shared_ptr<Head> head;
    AcquireSRWLockShared(&g_headLock);
    if (const auto it = g_heads.find(self); it != g_heads.end()) head = it->second;
    ReleaseSRWLockShared(&g_headLock);
    if (!head && make) {
        AcquireSRWLockExclusive(&g_headLock);
        auto& slot = g_heads[self];
        if (!slot) slot = std::make_shared<Head>();
        head = slot;
        ReleaseSRWLockExclusive(&g_headLock);
    }
    return head;
}
std::atomic<ULONGLONG> g_reported{0};
std::atomic<unsigned> g_turns{0}, g_learned{0}, g_headless{0}, g_refused{0};
std::atomic<uint64_t> g_micros{0};   // this hook's own cost for bodies not known to be far, since the last report
std::atomic<float> g_widest{0}, g_nearest{1e9f};
thread_local std::array<float, lookat::MaxBones * 16> t_pose;
// A head turned in t_pose and not yet written (Turn), for Finish: kept by the hook's call.
struct Turned {
    std::shared_ptr<Head> head;
    lookat::Eased eased; lookat::Aim aim;
    int bone = -1;            // the head's bone
    bool posedAgain = true;   // the buffer held the game's own pose, not the head left here
    ULONGLONG now = 0;
};

bool Learn(uintptr_t skeleton, int count, Model& out, std::string* told) {
    uintptr_t bones = 0; int n = 0;
    if (!Get(skeleton + 8, &n) || n != count || !Get(skeleton + 0xC, &bones) || !bones) { *told = "left as the game poses it (the skeleton does not read)"; return false; }
    std::vector<unsigned char> raw(size_t(n) * 0xA4);
    if (!SafeCopy(raw.data(), reinterpret_cast<const void*>(bones), raw.size())) { *told = "left as the game poses it (its bones do not read)"; return false; }
    std::vector<std::string> names(static_cast<size_t>(n));
    std::vector<std::array<float, 16>> inverse(static_cast<size_t>(n));
    std::vector<lookat::Bone> list(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i) {
        const unsigned char* b = raw.data() + size_t(i) * 0xA4;
        uint64_t name = 0; int32_t parent = -1;
        memcpy(&name, b, 8); memcpy(&parent, b + 8, 4); memcpy(inverse[size_t(i)].data(), b + 0x50, 64);   // granny_bone: Name, ParentIndex, LocalTransform, InverseWorld4x4
        names[size_t(i)] = Str(uintptr_t(name));
        out.parents[size_t(i)] = int16_t(parent < 0 ? -1 : std::min(parent, n));
        list[size_t(i)] = {names[size_t(i)], parent < 0 ? -1 : parent, inverse[size_t(i)].data()};
    }
    const lookat::Refusal refused = lookat::Learn(list.data(), n, out.rig);
    out.bones = n;
    if (refused != lookat::Refusal::None) { *told = std::string("left as the game poses it (") + lookat::Name(refused) + ")"; return false; }
    *told = "head " + names[size_t(out.rig.head)] + (out.rig.root != out.rig.head ? ", neck from " + names[size_t(out.rig.root)] : std::string(", no neck")) +
            ", turns against " + (out.rig.body >= 0 ? names[size_t(out.rig.body)] : std::string("the model")) + " (" + std::to_string(n) + " bones)";
    return true;
}
const Model* ModelOf(uintptr_t self, uint64_t key, uintptr_t skeleton, int count) {
    const uint64_t unusableKey = key ^ (uint64_t(count) << 48);
    AcquireSRWLockShared(&g_lock);
    const Model* found = nullptr;
    for (const auto& m : g_models) if (m->key == key && m->bones == count) { found = m.get(); break; }
    const bool unusable = g_unusable.count(unusableKey) > 0;
    ReleaseSRWLockShared(&g_lock);
    if (found || unusable) return found;
    auto learned = std::make_unique<Model>();
    std::string told;
    const bool ok = Learn(skeleton, count, *learned, &told);
    learned->key = key;
    uintptr_t nameObject = 0, namePointer = 0; Get(self, &nameObject); Get(nameObject + 8, &namePointer);
    const Model* result = nullptr;
    bool fresh = false;
    AcquireSRWLockExclusive(&g_lock);
    for (const auto& m : g_models) if (m->key == key && m->bones == count) result = m.get();   // another thread learned it meanwhile
    if (!result) {
        if (ok && g_models.size() < MaxModels) { g_models.push_back(std::move(learned)); result = g_models.back().get(); fresh = true; }
        else if (!ok) fresh = g_unusable.insert(unusableKey).second;
    }
    ReleaseSRWLockExclusive(&g_lock);
    if (fresh) {
        if (ok) ++g_learned; else ++g_headless;
        char line[512];
        std::snprintf(line, sizeof line, "Frame look-at: %s - %s", Str(namePointer).c_str(), told.c_str());
        framevr::logging::Write(line);
    }
    return result;
}
// Every ten seconds a head was turned in: the session's proof that this ran.
void Report(ULONGLONG now) {
    ULONGLONG last = g_reported.load(std::memory_order_relaxed);
    if (now - last < ReportEvery || !g_reported.compare_exchange_strong(last, now)) return;
    const unsigned turns = g_turns.exchange(0), learned = g_learned.exchange(0), headless = g_headless.exchange(0), refused = g_refused.exchange(0);
    const float widest = g_widest.exchange(0), nearest = g_nearest.exchange(1e9f);
    const uint64_t micros = g_micros.exchange(0);
    unsigned monsters = 0, townsfolk = 0, still = 0;
    AcquireSRWLockShared(&g_headLock);
    for (const auto& [self, h] : g_heads) {
        if (const ULONGLONG turned = h->turned.load(std::memory_order_relaxed); turned && now - turned < 1000) ++(h->kind.load(std::memory_order_relaxed) == limbs::Kind::Townsfolk ? townsfolk : monsters);
        if (const ULONGLONG seen = h->seen.load(std::memory_order_relaxed); now >= seen && now - seen < 1000 && h->still.load(std::memory_order_relaxed)) ++still;
    }
    ReleaseSRWLockShared(&g_headLock);
    if (!turns && !learned && !headless && !refused && !still) return;
    char line[380];
    std::snprintf(line, sizeof line, "Frame look-at: ten seconds: head turns=%u, turned now: monsters=%u townsfolk=%u; widest %.0f deg, nearest %.1f m; "
        "still now (the game posing them no more: corpses)=%u; heads learned=%u, models without a head=%u, refused=%u; hook %.2f ms a second",
        turns, monsters, townsfolk, widest * 57.29578f, nearest < 1e8f ? nearest : 0.f, still, learned, headless, refused, double(micros) / double(ReportEvery));
    framevr::logging::Write(line);
}

// True when this pose's head was turned: in t_pose, which posed.held then is, the write owed
// (posed.owed). bodies::Limbs bends from that pose, and when it bends, its write is the one
// write of this pose; Finish makes the write otherwise, and notes the head as it was left.
// False: nothing is owed, and posed.held is the buffer as it is when the pose was read here.
bool Turn(Posed& posed, Turned& turned) {
    const uintptr_t self = posed.self;
    if (!g_live.load(std::memory_order_relaxed)) return false;
    const ULONGLONG now = GetTickCount64();
    // Left alone until then, by this thread's note of what the look-up below last said.
    Noted& note = *posed.note;
    if (now < note.headsUntil) return false;
    known::Shared(posed, now);   // the settings and what the instance is, for the bodies too
    const float* const eye = posed.eye; const float upm = posed.headsUpm;
    const KnownBody& k = posed.body;
    if (!posed.headsOn || self == g_heroSelf.load(std::memory_order_relaxed)) return false;
    if (posed.known && k.kind == limbs::Kind::None && now - k.at < known::OtherRecheck) { note.headsUntil = k.at + known::OtherRecheck; return false; }   // an item, a prop, a player
    if (posed.known && k.kind != limbs::Kind::None && now < k.farUntil[ForHeads]) { note.headsUntil = k.farUntil[ForHeads]; return false; }           // far a moment ago
    Report(now);
    struct Timed {
        std::chrono::steady_clock::time_point started = std::chrono::steady_clock::now();
        ~Timed() { g_micros += uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - started).count()); }
    } timed;
    const float reachMetres = g_limits.range + Margin, reach = reachMetres * upm;
    float placement[16];
    bool placed = false;
    auto leave = [&](float away) {
        if (const ULONGLONG wait = bodies::FarFor(away / upm, reachMetres)) known::Far(posed, ForHeads, now, wait);
    };
    if (posed.known && k.kind != limbs::Kind::None && k.entity && PlacementOf(posed, k.entity, placement)) {
        placed = true;
        if (const float away = bodies::Away(placement, eye); !(away <= reach)) { leave(away); return false; }
    }
    // What the instance is, rechecked now and then (known::Recheck), its entity kept.
    if (known::Recheck(posed, now, Recheck)) placed = false;
    if (k.kind == limbs::Kind::None) return false;
    uintptr_t model = 0, skeleton = 0, matrices = 0; int count = 0;
    if (!bodies::Buffer(posed, model, skeleton, matrices, count)) return false;
    if (!placed && !PlacementOf(posed, k.entity, placement)) return false;
    const float away = bodies::Away(placement, eye);
    if (!(away <= reach)) { leave(away); return false; }
    if (k.form && away < 0.5f * upm) return false;   // a druid's own form, drawn where the player stands
    const Model* shape = ModelOf(self, k.model, skeleton, count);
    if (!shape) return false;
    auto& pose = t_pose;
    if (!SafeCopy(pose.data(), reinterpret_cast<const void*>(matrices), size_t(count) * 64)) return false;
    const int head = shape->rig.head;
    const auto clock = std::chrono::steady_clock::now();
    // The game's own pose: what the buffer holds, unless its head is still the one left here.
    lookat::Eased eased; float seconds = 0; bool posedAgain = true, moving = false;
    if (ULONGLONG pruned = g_pruned.load(std::memory_order_relaxed); now > pruned && now - pruned > 2000 && g_pruned.compare_exchange_strong(pruned, now)) {
        AcquireSRWLockExclusive(&g_headLock);
        for (auto it = g_heads.begin(); it != g_heads.end();) {   // one seen by a thread whose clock read is later than this one's is not old
            const ULONGLONG seen = it->second->seen.load(std::memory_order_relaxed);
            it = now > seen && now - seen > KeptFor ? g_heads.erase(it) : std::next(it);
        }
        ReleaseSRWLockExclusive(&g_headLock);
    }
    const std::shared_ptr<Head> held = HeadOf(self, true);
    Head& h = *held;
    AcquireSRWLockExclusive(&h.lock);
    {
        if (h.mine && h.game.size() == size_t(count) * 16 && !memcmp(h.left, pose.data() + size_t(head) * 16, 64)) {
            std::copy(h.game.begin(), h.game.end(), pose.begin());
            posedAgain = false;
        } else {
            // Posed by the game again when the buffer is not the pose it held before - unless the
            // bodies' bend is in it, which is ours. The game's pose put back after a bend is one
            // change, which Posing does not count as moving.
            const bool changed = h.game.size() != size_t(count) * 16 || memcmp(h.game.data(), pose.data(), size_t(count) * 64) != 0;
            if (changed && !bodies::Bent(self)) h.posing.Changed(now);
            h.game.assign(pose.begin(), pose.begin() + size_t(count) * 16); h.mine = false;
        }
        moving = h.posing.Moving(now);
        h.still.store(!moving, std::memory_order_relaxed);
        // A head not seen for a while starts from the animation's, not from where it was left.
        const ULONGLONG seen = h.seen.load(std::memory_order_relaxed);
        if (h.timed && now - seen <= 500) seconds = std::chrono::duration<float>(clock - h.at).count(); else h.eased = {};
        h.at = clock; h.timed = true; h.seen.store(now, std::memory_order_relaxed); h.kind.store(k.kind, std::memory_order_relaxed);
        eased = h.eased;
    }
    ReleaseSRWLockExclusive(&h.lock);
    lookat::Aim aim;
    // A body the game poses no more (a corpse): its head eases back to the game's pose and stays.
    if (!moving || !lookat::Want(shape->rig, pose.data(), count, placement, {eye[0], eye[1], eye[2]}, upm, g_limits, aim)) aim = {};
    lookat::Step(eased, aim, seconds, g_limits);
    const bool tried = !lookat::Still(eased);   // a refused Apply leaves a pose that is not to be used
    const bool turn = tried &&
        lookat::Apply(shape->rig, shape->parents.data(), pose.data(), count, placement, eased, g_limits);
    if (!turn && tried) { ++g_refused; eased = {}; }
    if (turn) {
        posed.held = pose.data(); posed.owed = true;
        turned.head = held; turned.eased = eased; turned.aim = aim; turned.bone = head; turned.posedAgain = posedAgain; turned.now = now;
        return true;
    }
    const size_t floats = size_t(count) * 16;
    AcquireSRWLockExclusive(&h.lock);
    {
        h.eased = eased;
        bool holds = h.game.size() == floats;   // the buffer holds the game's pose, as h.game has it
        if (!posedAgain && holds) {
            // Not turned any more, and the buffer still holds the turn: back to the game's pose.
            if (SafeWrite(reinterpret_cast<void*>(matrices), h.game.data(), floats * 4)) h.mine = false; else holds = false;
        }
        // For bodies::Limbs, which read the buffer again here: the pose as the buffer has it.
        if (holds) {
            if (tried) std::copy(h.game.begin(), h.game.end(), pose.begin());
            posed.held = pose.data();
        }
    }
    ReleaseSRWLockExclusive(&h.lock);
    return false;
}
// After bodies::Limbs: the turned pose is in the buffer with what Limbs wrote, or is written now.
// What Turn did once its own write was made, with the head as the buffer was left - the bent one
// when Limbs wrote (read back from the buffer before; it is the pose that was written).
void Finish(Posed& posed, Turned& turned) {
    const auto started = std::chrono::steady_clock::now();
    Head& h = *turned.head;
    const size_t floats = size_t(posed.count) * 16;
    bool wrote = true;
    if (posed.owed) { wrote = SafeWrite(reinterpret_cast<void*>(posed.matrices), t_pose.data(), floats * 4); posed.owed = false; }
    AcquireSRWLockExclusive(&h.lock);
    {
        h.eased = turned.eased;
        if (wrote) { memcpy(h.left, posed.held + size_t(turned.bone) * 16, 64); h.mine = true; h.turned.store(turned.now, std::memory_order_relaxed); }
        else if (!turned.posedAgain && h.game.size() == floats) {
            // Not written, and the buffer still holds the turn left here before: back to the game's pose.
            if (SafeWrite(reinterpret_cast<void*>(posed.matrices), h.game.data(), floats * 4)) h.mine = false;
        }
    }
    ReleaseSRWLockExclusive(&h.lock);
    if (wrote) {
        ++g_turns;
        const float size = std::max(std::fabs(turned.eased.yaw), std::fabs(turned.eased.tilt));
        if (size > g_widest.load(std::memory_order_relaxed)) g_widest.store(size, std::memory_order_relaxed);
        if (turned.aim.weight > 0 && turned.aim.metres < g_nearest.load(std::memory_order_relaxed)) g_nearest.store(turned.aim.metres, std::memory_order_relaxed);
    }
    g_micros += uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - started).count());
}
}  // namespace looks
#endif

}  // namespace

#ifdef D2RVR_NATIVE_OPENXR
void SetLimbs(bool on, const float centre[3], float unitsPerMetre, float radiusMetres) {
    on = on && centre && std::isfinite(centre[0] + centre[1] + centre[2]) && unitsPerMetre >= 1 && unitsPerMetre <= 12;
    AcquireSRWLockExclusive(&known::g_lock);
    known::g_bodiesOn = on;
    if (on) {
        memcpy(known::g_centre, centre, sizeof known::g_centre); known::g_bodiesUpm = unitsPerMetre;
        known::g_radius = std::isfinite(radiusMetres) ? std::clamp(radiusMetres, bodies::MinRadius, bodies::MaxRadius) : bodies::DefaultRadius;
    }
    ReleaseSRWLockExclusive(&known::g_lock);
    bodies::g_live.store(on, std::memory_order_relaxed);
}
void SetLookAt(bool on, const float eye[3], float unitsPerMetre) {
    on = on && eye && std::isfinite(eye[0] + eye[1] + eye[2]) && unitsPerMetre >= 1 && unitsPerMetre <= 12;
    AcquireSRWLockExclusive(&known::g_lock);
    known::g_headsOn = on;
    if (on) { memcpy(known::g_eye, eye, sizeof known::g_eye); known::g_headsUpm = unitsPerMetre; }
    ReleaseSRWLockExclusive(&known::g_lock);
    looks::g_live.store(on, std::memory_order_relaxed);
}
void SetMotionBow(bool active,bool drawing,float draw,const float* stringHand,const float* bowHand,uint32_t stamp) {
    active=active&&std::isfinite(draw);
    AcquireSRWLockExclusive(&g_bowInputLock);
    g_motionBow={active,active&&drawing,std::clamp(draw,0.f,1.f),GetTickCount64()};
    g_motionBow.stamp=stamp;
    if(stringHand&&bowHand) {
        g_motionBow.stringHand={stringHand[0],stringHand[1],stringHand[2]};
        g_motionBow.bowHand={bowHand[0],bowHand[1],bowHand[2]};g_motionBow.anchors=true;
    }
    if(!active){g_bowPosedAt.store(0);g_bowHistory={};g_bowHistoryNext=0;}
    else {g_bowHistory[g_bowHistoryNext]=g_motionBow;g_bowHistoryNext=(g_bowHistoryNext+1)%g_bowHistory.size();}
    g_bowLive.store(active,std::memory_order_relaxed);
    ReleaseSRWLockExclusive(&g_bowInputLock);
}
bool MotionBowPosed() {
    const auto at=g_bowPosedAt.load();
    return at&&GetTickCount64()-at<150&&g_bowHeroGen.load()==HeroGen();
}
bool MotionBowAnchored() {
    const auto at=g_bowAnchoredAt.load();
    return MotionBowPosed()&&at&&GetTickCount64()-at<150;
}
#endif

// From vrcam, every 10 ms.
int LockState() { return g_lockState.load(); }

bool HeroEye(float* eyeY, float* lift, float* rawLift, float* settled, float* scaleEye) {
    if (GetTickCount64() - g_eyeAt.load() > 1000) return false;
    *eyeY = g_eyeY.load(); *lift = g_lift.load();
    if (rawLift) *rawLift = g_rawLift.load();
    if (settled) *settled = g_eyeSettled.load();
    if (scaleEye) *scaleEye = g_scaleEye.load();
    return *eyeY > 0.0f;
}
#if D2RVR_FIRST_PERSON
bool StaffAxis(float dir[3], float* handGap, bool* leftOn) {
    AcquireSRWLockShared(&g_staffLock);
    const StaffHold st = g_staff;
    ReleaseSRWLockShared(&g_staffLock);
    if (!st.at || GetTickCount64() - st.at > 300) return false;
    if (dir) memcpy(dir, st.dir, sizeof st.dir);
    if (handGap) *handGap = st.gap;
    if (leftOn) *leftOn = st.on;
    return true;
}

int GunAxis() { return g_gunAxis.load(); }
bool GrabLine(float a[3], float b[3]) {
    AcquireSRWLockShared(&g_gunBoneLock); const GrabLineOut g = g_grabLine; ReleaseSRWLockShared(&g_gunBoneLock);
    if (!g.at || GetTickCount64() - g.at > 300) return false;
    memcpy(a, g.a, sizeof g.a); memcpy(b, g.b, sizeof g.b);
    return true;
}
int GripHand(float scale[2]) {
    AcquireSRWLockShared(&g_gripLock); const Grip g = g_grip; ReleaseSRWLockShared(&g_gripLock);
    if (scale) { scale[0] = g.ok ? g.scale[0] : 0.0f; scale[1] = g.ok ? g.scale[1] : 0.0f; }
    return g.ok ? g.hand : -1;
}
bool GunBone(float origin[3], float axes[3][3], unsigned maxAgeMs) {
    AcquireSRWLockShared(&g_gunBoneLock); const GunBoneOut g = g_gunBone; ReleaseSRWLockShared(&g_gunBoneLock);
    if (!g.at || GetTickCount64() - g.at > maxAgeMs) return false;
    memcpy(origin, g.o, sizeof g.o); memcpy(axes, g.ax, sizeof g.ax);
    return true;
}
#ifdef D2RVR_NATIVE_OPENXR
bool MeleeWeapon(MeleeWeaponPose& out,int hand) {
    if(hand==1) {
        AcquireSRWLockShared(&g_gunBoneLock);const auto pose=g_offhandPose;const auto at=g_offhandAt;ReleaseSRWLockShared(&g_gunBoneLock);
        if(!at||GetTickCount64()-at>500||pose.heroGeneration!=HeroGen())return false;
        out=pose;return true;
    }
    if(hand!=0)return false;
    AcquireSRWLockShared(&g_gunBoneLock);const auto g=g_gunBone;ReleaseSRWLockShared(&g_gunBoneLock);
    if(!g.haveMelee||!g.at||GetTickCount64()-g.at>500||g.melee.heroGeneration!=HeroGen())return false;
    out=g.melee;return true;
}
void CrossbowRendered(uint32_t entity,uintptr_t component,uintptr_t matrix) {
    if(entity==UINT32_MAX||entity!=g_crossbowEntity.load(std::memory_order_relaxed))return;
    GunBoneOut attach;CrossbowRenderSource source;
    AcquireSRWLockShared(&g_gunBoneLock);attach=g_gunBone;source=g_crossbowRenderSource;
    const bool sameEntity=entity==g_crossbowEntity.load();ReleaseSRWLockShared(&g_gunBoneLock);
    const auto now=GetTickCount64();uint32_t parent=0;
    if(!sameEntity||!attach.crossbow||!attach.at||now-attach.at>100||!source.seen||now-source.seen>100||source.hero!=attach.hero||
       source.generation!=HeroGen()||source.generation!=attach.heroGeneration||source.equipment!=attach.equipment||
       !Get(component+0xC0,&parent)||parent!=source.parent)return;
    {
        AcquireSRWLockShared(&ecs::g_lock);uintptr_t existing=0;   // read only
        const bool owned=ecs::SkeletonOf(entity,&existing)&&existing==source.self;
        ReleaseSRWLockShared(&ecs::g_lock);if(!owned)return;
    }
    uintptr_t world=0,matrices=0;int count=0;Mat cog,itemWorld;
    if(!Get(source.self+0x20,&world)||!Get(world,&count)||count!=source.count||source.cog<0||source.cog>=count||
       !Get(world+4,&matrices)||!matrices||
       !SafeCopy(&cog,reinterpret_cast<void*>(matrices+uintptr_t(source.cog)*sizeof(Mat)),sizeof cog)||
       !SafeCopy(&itemWorld,reinterpret_cast<void*>(matrix),sizeof itemWorld))return;
    g_crossbowStages.fetch_or(64);
    const Mat model=Mul(source.relative,cog);
    bow::Mat boltInItem,rendered,wrist,boltWorld,local;
    memcpy(&boltInItem,&model,sizeof model);memcpy(&rendered,&itemWorld,sizeof rendered);
    memcpy(&wrist,&attach.crossbowWorld,sizeof wrist);
    if(!framevr::crossbow::RenderedGeometry(boltInItem,rendered,wrist,boltWorld,local))return;
    framevr::crossbow::Line line;if(!framevr::crossbow::FromBolt(boltWorld,line))return;
    framevr::crossbow::Pose pose;
    pose.muzzle=framevr::crossbow::Muzzle(line);pose.direction=line.direction;pose.scale=line.scale;
    pose.player={attach.melee.player[0],attach.melee.player[1],attach.melee.player[2]};
    pose.at=attach.at;pose.session=attach.session;pose.equipment=attach.equipment;pose.worldEpoch=attach.worldEpoch;
    pose.heroGeneration=attach.heroGeneration;pose.unitsPerMetre=attach.crossbowUpm;
    Mat localMatrix;memcpy(&localMatrix,&local,sizeof localMatrix);
    AcquireSRWLockExclusive(&g_gunBoneLock);
    if(g_gunBone.at==attach.at&&g_gunBone.heroGeneration==attach.heroGeneration&&g_crossbowEntity.load()==entity) {
        g_crossbowGeometry={localMatrix,attach.hero,attach.heroGeneration,attach.weaponKey,now};g_crossbowPose=pose;
        g_crossbowStages.fetch_or(128);
    }
    ReleaseSRWLockExclusive(&g_gunBoneLock);
    static std::atomic<uint32_t> reported{UINT32_MAX};
    if(reported.exchange(attach.heroGeneration)!=attach.heroGeneration) {
        Mat itemLocal;float correction=0,angle=0;
        if(SafeCopy(&itemLocal,reinterpret_cast<void*>(component),sizeof itemLocal)) {
            const Mat guessed=Mul(Mul(model,itemLocal),attach.crossbowWorld);
            correction=Len(Sub(Pos(itemWorld),Pos(Mul(itemLocal,attach.crossbowWorld))))/attach.crossbowUpm;
            angle=acosf(std::clamp(Dot(Norm({guessed.m[8],guessed.m[9],guessed.m[10]}),
                {line.direction.x,line.direction.y,line.direction.z}),-1.f,1.f))*57.2958f;
        }
        char message[200];std::snprintf(message,sizeof message,
            "Frame crossbow: rendered attachment captured; wrist approximation error %.3f m / %.1f deg, scale %.3f, hero generation %u",
            correction,angle,line.scale,attach.heroGeneration);framevr::logging::Write(message);
    }
}
void ShieldRendered(uint32_t entity,uintptr_t component,uintptr_t matrix) {
    if(entity==UINT32_MAX||entity!=g_shieldEntity.load(std::memory_order_relaxed))return;
    ShieldStage(1024);
    ShieldContext context;ShieldRenderSource source;
    AcquireSRWLockShared(&g_gunBoneLock);context=g_shieldContext;source=g_shieldRenderSource;ReleaseSRWLockShared(&g_gunBoneLock);
    const auto now=GetTickCount64();uint32_t parent=0;
    if(!context.pose.at||now<context.pose.at||now-context.pose.at>100||source.entity!=entity||source.hero!=context.hero||
       source.generation!=context.generation||source.generation!=HeroGen()||source.equipment!=context.equipment||source.session!=context.session||
       !Get(component+0xC0,&parent)||parent!=source.parent)return;
    {
        AcquireSRWLockShared(&ecs::g_lock);uintptr_t existing=0;   // read only
        const bool owned=ecs::SkeletonOf(entity,&existing)&&existing==source.self;
        ReleaseSRWLockShared(&ecs::g_lock);if(!owned)return;
    }
    uintptr_t model=0,world=0,matrices=0;int count=0;Mat itemWorld;
    if(!Get(source.self+8,&model)||model!=source.model||!Get(source.self+0x20,&world)||
       !Get(world,&count)||count!=source.count||!Get(world+4,&matrices)||!matrices||
       !SafeCopy(&itemWorld,reinterpret_cast<void*>(matrix),sizeof itemWorld))return;
    ShieldStage(2048);
    framevr::guard::Pose best;float largest=0;Mat bestFinal{};ShieldBound bestBound{};
    for(int i=0;i<source.boundCount;++i) {
        const auto& bound=source.bounds[i];Mat bone;
        if(bound.bone<0||bound.bone>=count||!SafeCopy(&bone,reinterpret_cast<void*>(matrices+uintptr_t(bound.bone)*sizeof(Mat)),sizeof bone))continue;
        const Mat final=Mul(bone,itemWorld);framevr::guard::Pose pose;
        if(!framevr::guard::FromBounds(final.m,bound.low,bound.high,
            {context.player.x,context.player.y,context.player.z},context.pose,pose))continue;
        const auto area=framevr::math::Cross(pose.halfRight,pose.halfUp);
        const float size=framevr::math::Dot(area,area);
        if(size>largest){best=pose;largest=size;bestFinal=final;bestBound=bound;}
    }
    if(!largest)return; // hidden/unsupported mesh keeps the attachment fallback
    ShieldStage(4096);
    // Held items collide: the same mesh as a box, its thickness too, in the frame of the attach bone it hangs on as
    // that pose drew it - rigid there, so later poses carry it with the bone (skeletons.cpp PoseBody).
    HeldPlate plate;
    {
        framevr::held::Plate world;
        if(framevr::held::PlateFromBounds(bestFinal.m,bestBound.low,bestBound.high,world)) {
            const Mat inverse=InvAffine(context.attach);const float* m=inverse.m;
            auto point=[&](framevr::math::Vec v){return framevr::math::Vec{v.x*m[0]+v.y*m[4]+v.z*m[8]+m[12],v.x*m[1]+v.y*m[5]+v.z*m[9]+m[13],v.x*m[2]+v.y*m[6]+v.z*m[10]+m[14]};};
            auto axis=[&](framevr::math::Vec v){return framevr::math::Vec{v.x*m[0]+v.y*m[4]+v.z*m[8],v.x*m[1]+v.y*m[5]+v.z*m[9],v.x*m[2]+v.y*m[6]+v.z*m[10]};};
            plate.plate={point(world.center),axis(world.right),axis(world.up),axis(world.out)};
            plate.ok=std::fabs(context.attach.m[15]-1)<.001f&&framevr::held::Finite(plate.plate.center)&&framevr::held::Finite(plate.plate.right)&&
                     framevr::held::Finite(plate.plate.up)&&framevr::held::Finite(plate.plate.out);
            plate.generation=context.generation;plate.equipment=context.equipment;
        }
    }
    AcquireSRWLockExclusive(&g_gunBoneLock);
    const bool current=g_shieldContext.pose.at==context.pose.at&&g_shieldContext.generation==context.generation&&
        g_shieldContext.equipment==context.equipment&&g_shieldEntity.load()==entity;
    if(current){g_renderedShieldContext=context;g_renderedShieldContext.pose=best;ShieldStage(8192);if(plate.ok)g_heldPlate=plate;}
    ReleaseSRWLockExclusive(&g_gunBoneLock);
    static std::atomic<uint32_t> reported{UINT32_MAX};
    if(current&&reported.exchange(context.generation)!=context.generation) {
        const auto delta=best.center-context.pose.center;
        char line[220];std::snprintf(line,sizeof line,
            "Frame shield surface: rendered mesh captured; %.3f x %.3f m, attachment offset %.3f m, angle %.1f deg, generation %u",
            2*std::sqrt(framevr::math::Dot(best.halfRight,best.halfRight)),2*std::sqrt(framevr::math::Dot(best.halfUp,best.halfUp)),
            std::sqrt(framevr::math::Dot(delta,delta)),acosf(std::clamp(std::fabs(framevr::math::Dot(best.normal,context.pose.normal)),0.f,1.f))*57.2958f,context.generation);
        framevr::logging::Write(line);
    }
}
bool CrossbowPose(framevr::crossbow::Pose& out) {
    AcquireSRWLockShared(&g_gunBoneLock);const auto pose=g_crossbowPose;ReleaseSRWLockShared(&g_gunBoneLock);
    if(!pose.at||GetTickCount64()-pose.at>100||pose.heroGeneration!=HeroGen()) {
        static std::atomic<uint64_t> nextReport{0};const auto now=GetTickCount64();auto next=nextReport.load();
        if(now>=next&&nextReport.compare_exchange_strong(next,now+5000)) {
            char message[128];std::snprintf(message,sizeof message,"Frame crossbow: no current held pose; capture stages=0x%X",g_crossbowStages.load());
            framevr::logging::Write(message);
        }
        return false;
    }
    out=pose;return true;
}
bool ShieldWeapon(MeleeWeaponPose& out) {
    AcquireSRWLockShared(&g_gunBoneLock);const auto pose=g_shieldPose;const auto at=g_shieldAt;ReleaseSRWLockShared(&g_gunBoneLock);
    if(!at||GetTickCount64()-at>100||pose.heroGeneration!=HeroGen())return false;
    out=pose;return true;
}
bool TakeHeldClank(float& strength,unsigned& arms,bool& sound) {
    AcquireSRWLockExclusive(&g_heldLock);const HeldClank clank=g_heldClank;g_heldClank={};ReleaseSRWLockExclusive(&g_heldLock);
    const auto now=GetTickCount64();
    if(!clank.waiting||now<clank.at||now-clank.at>150)return false;
    strength=clank.strength;arms=clank.arms;sound=clank.sound;return true;
}
bool ClawGuardPose(framevr::guard::Pose& out,bool& crossed,float& apart) {
    AcquireSRWLockShared(&g_gunBoneLock);const auto claw=g_clawGuard;ReleaseSRWLockShared(&g_gunBoneLock);
    const auto now=GetTickCount64();
    if(!claw.pose.at||now<claw.pose.at||now-claw.pose.at>100||claw.generation!=HeroGen())return false;
    out=claw.pose;crossed=claw.crossed;apart=claw.apart;return true;
}
bool ShieldGuardPose(framevr::guard::Pose& out) {
    AcquireSRWLockShared(&g_gunBoneLock);auto pose=g_shieldGuardPose;const auto generation=g_shieldPose.heroGeneration;
    const auto context=g_shieldContext,rendered=g_renderedShieldContext;
    ReleaseSRWLockShared(&g_gunBoneLock);
    const auto now=GetTickCount64();
    if(!pose.at||now<pose.at||now-pose.at>100||generation!=HeroGen())return false;
    if(rendered.hero==context.hero&&rendered.generation==context.generation&&rendered.equipment==context.equipment&&rendered.session==context.session&&
       rendered.pose.epoch==pose.epoch&&rendered.pose.at&&now>=rendered.pose.at&&now-rendered.pose.at<=100)pose=rendered.pose;
    if(devscenarios::DebugDraws()) {
        static std::atomic<uint64_t> nextReport{0};auto next=nextReport.load();
        if(now>=next&&nextReport.compare_exchange_strong(next,now+2000)) {
            char line[200];std::snprintf(line,sizeof line,
                "Frame shield debug: mesh=%d cumulative_stages=0x%X generation=%u equipment=%u",
                int(framevr::guard::Measured(pose)),g_shieldStages.load(),generation,context.equipment);
            framevr::logging::Write(line);
        }
    }
    out=pose;return true;
}
#endif

void ResetGrip() { AcquireSRWLockExclusive(&g_gripLock); g_grip.ok = false; ReleaseSRWLockExclusive(&g_gripLock); }
#endif

#if D2RVR_FIRST_PERSON
bool ForearmOnController(int side, float wrist[3], float elbow[3], float palm[3]) {
    AcquireSRWLockShared(&g_forearmLock);
    const auto f = g_forearm[side & 1];
    ReleaseSRWLockShared(&g_forearmLock);
    if (!f.at || GetTickCount64() - f.at > 250 || !f.handOk) return false;
    const float n = f.rot[0] * f.rot[0] + f.rot[1] * f.rot[1] + f.rot[2] * f.rot[2] + f.rot[3] * f.rot[3];
    if (!(n > 0.9f && n < 1.1f)) return false;
    // v in the head's frame -> the controller's: conjugate(rot) * v
    auto local = [&](const float v[3], bool point, float out[3]) {
        float d[3];
        for (int i = 0; i < 3; ++i) d[i] = point ? v[i] + f.offset[i] - f.hand[i] : v[i];   // as drawn
        const float x = -f.rot[0], y = -f.rot[1], z = -f.rot[2], w = f.rot[3];
        const float tx = 2 * (y * d[2] - z * d[1]), ty = 2 * (z * d[0] - x * d[2]), tz = 2 * (x * d[1] - y * d[0]);
        out[0] = d[0] + w * tx + (y * tz - z * ty);
        out[1] = d[1] + w * ty + (z * tx - x * tz);
        out[2] = d[2] + w * tz + (x * ty - y * tx);
    };
    local(f.wrist, true, wrist); local(f.elbow, true, elbow); local(f.across, false, palm);
    for (int i = 0; i < 3; ++i) if (!std::isfinite(wrist[i] + elbow[i] + palm[i])) return false;
    return true;
}
bool HeroForearm(int side, float elbow[3], float wrist[3], float across[3]) {
    AcquireSRWLockShared(&g_forearmLock);
    const auto f = g_forearm[side & 1];
    ReleaseSRWLockShared(&g_forearmLock);
    if (!f.at || GetTickCount64() - f.at > 250) return false;
    memcpy(elbow, f.elbow, sizeof f.elbow);
    memcpy(wrist, f.wrist, sizeof f.wrist);
    memcpy(across, f.across, sizeof f.across);
    return true;
}

#endif
int HeroClass() { return g_heroClass.load(); }
int PosedForm() {
#ifdef D2RVR_NATIVE_OPENXR
    const uint64_t at[3] = {g_rigPosedAt[0].load(), g_rigPosedAt[1].load(), g_rigPosedAt[2].load()};
    return framevr::shapeshift::PosedRig(GetTickCount64(), at);
#else
    return -1;
#endif
}
void AttachSizes(float out[2]) { out[0] = g_attachSize[0].load(); out[1] = g_attachSize[1].load(); }
#if D2RVR_FIRST_PERSON
std::string WeaponItemDiag() {
    std::string name;
    AcquireSRWLockShared(&g_itemNameLock); name = g_itemName; ReleaseSRWLockShared(&g_itemNameLock);
    char b[400];
    snprintf(b, sizeof b, "item skeletons met %u, held-weapon calls %u, remembered %u, held %u, calm %d | last item '%s' (%d bones)",
             g_itemNew.exchange(0), g_itemCalls.exchange(0), g_itemCaught.exchange(0), g_itemHeld.exchange(0), g_weaponCalm.load() ? 1 : 0,
             name.c_str(), g_itemBones.load());
    return b;
}
#endif
void WeaponDiag(float out[14]) { for (int i = 0; i < 14; ++i) out[i] = g_diag[i].load(); }
void PoseYaws(float out[3]) { for (int i = 0; i < 3; ++i) out[i] = g_poseYaw[i].load(); }

#ifdef D2RVR_NATIVE_OPENXR
bool ReadLocalResolved(upperbody::Resolved*out,uint32_t worldEpoch,int classId){
    if(!out)return false;*out={};
    const auto session=gamestate::LocalPlayer();const auto hands=gamestate::HandsKey();
    const auto generation=HeroGen();const auto now=GetTickCount64();
    AcquireSRWLockShared(&g_resolvedLock);
    const bool valid=session&&g_resolvedSession==session&&g_resolvedHands==hands&&
        g_resolvedEpoch==worldEpoch&&g_resolvedClass==classId&&g_resolvedGeneration==generation&&
        now-g_resolvedAt<=150&&g_resolved.mask==15;
    if(valid)*out=g_resolved;
    ReleaseSRWLockShared(&g_resolvedLock);return valid;
}
#endif
#ifdef D2RVR_NATIVE_OPENXR
void SetCorpse(const framevr::corpsebeam::Spot& corpse) {
    AcquireSRWLockExclusive(&g_corpseLock); g_corpse.Want(corpse); ReleaseSRWLockExclusive(&g_corpseLock);
    g_corpseWanted.store(corpse.found, std::memory_order_relaxed);
}
bool CorpseBody(uint32_t id, float middle[3], float head[3], float* floor) {
    AcquireSRWLockShared(&g_corpseLock); const auto body = g_corpse; ReleaseSRWLockShared(&g_corpseLock);
    if (!body.known || body.spot.id != id) return false;
    middle[0] = body.middle.x; middle[1] = body.middle.y; middle[2] = body.middle.z;
    head[0] = body.head.x; head[1] = body.head.y; head[2] = body.head.z;
    *floor = body.floor;
    return true;
}
bool CorpseMiddle(uint32_t id, float middle[3]) {
    float head[3], floor;
    return CorpseBody(id, middle, head, &floor);
}
#endif
void SetRemoteUpperBodies(const RemoteUpperBody* snapshots, size_t count) {
    std::vector<RemoteUpperBody> fresh;
    if (snapshots && count) {
        count = std::min<size_t>(count, 16);
        fresh.assign(snapshots, snapshots + count);
    }
    AcquireSRWLockExclusive(&g_remoteLock); g_remoteBodies.swap(fresh); g_remoteAt=GetTickCount64(); ReleaseSRWLockExclusive(&g_remoteLock);
}

void Set(const Input& in) {
    AcquireSRWLockExclusive(&g_inLock);
    g_in = in;
    g_inActive.store(InputActive(in), std::memory_order_relaxed);
#ifdef D2RVR_NATIVE_OPENXR
    g_flailLive.store(in.flailChain, std::memory_order_relaxed);
#endif
    ReleaseSRWLockExclusive(&g_inLock);
#ifdef D2RVR_NATIVE_OPENXR
    WatchFlails(in.flailChain);
#endif
}

using ComputeFn = void (*)(uintptr_t self, float a, float b, bool c);
ComputeFn g_orig = nullptr;

void __cdecl Hook(uintptr_t self, float a, float b, bool c) {
    { FRAME_PROFILE(SkeletonGame); g_orig(self, a, b, c); }
    FRAME_PROFILE(SkeletonMod);
#ifdef D2RVR_NATIVE_OPENXR
    hookstats::Call counted;   // adds to g_calls too, per thread and in batches: one counter shared by every worker was a contended line
#else
    g_calls++;
#endif
#if D2RVR_FIRST_PERSON
    // Off: holding the weapon's own skeleton changed nothing (09:50 log: held every frame, the axe still
    // turned) - the turn came from the body's two_hand_weapon_attach. Kept for the next weapon that needs it.
    // Off: the weapon's own skeleton never moved (10:10 log: still every frame, walking too); the turn and
    // squash came from the game laying a two-handed weapon from the right attach bone to the left one
    // (bothAttach, carry_axis). Kept for a weapon that turns out to animate its own bones.
    constexpr bool kHoldWeaponSkeleton = false;
    if (kHoldWeaponSkeleton) HoldWeaponItem(self);
#endif
    Posed posed(self);
    Arms(posed);
#ifdef D2RVR_NATIVE_OPENXR
    if (const ULONGLONG held = g_crossbowHeldAt.load(std::memory_order_relaxed); held && GetTickCount64() - held <= 100) CaptureCrossbow(posed);
    RefreshCrossbow(self);
    RefreshShield(posed);
    PoseMotionBow(posed);
    PoseFlailChain(posed);
    // Heads turn to you first: a body pushed aside is bent from the pose with its head already turned.
    // The two share the instance's identity, pose buffer header, placement and what it is known as
    // (Posed), and the pose too: Turn leaves the turned pose in posed.held and owes its write
    // (posed.owed); Limbs takes that pose where it read the buffer after Turn's write before - the
    // same floats - so what it bends, keeps as "the game's pose" and hashes is the turned pose,
    // and a bend's write (or the game's pose put back) is the pose's one write. Finish writes the
    // turned pose when Limbs wrote nothing, and notes the head as the buffer was left either way.
    looks::Turned turned;
    const bool looked = looks::Turn(posed, turned);
    bodies::Limbs(posed);
    if (looked) looks::Finish(posed, turned);
    corpses::Offer(posed);   // last: the pose as it is drawn
#endif
    if (GetTickCount64() < g_dumpUntil.load()) {
        AcquireSRWLockExclusive(&g_lock);
        DumpOne(self);
        ReleaseSRWLockExclusive(&g_lock);
    }
}

// Starts a one-second capture into outPath. Returns false if one is running.
bool Dump(const wchar_t* outPath) {
    AcquireSRWLockExclusive(&g_lock);
    if (g_out) fclose(g_out);
    g_out = nullptr;
    g_out = _wfsopen(outPath, L"a", _SH_DENYWR);   // appended (several presses compare), readable while the game runs
    g_seen.clear();
    if (g_out) fprintf(g_out, "skeleton dump - ComputeSelfWorldPose calls so far: %llu\n", (unsigned long long)g_calls.load());
    ReleaseSRWLockExclusive(&g_lock);
    g_dumpUntil.store(GetTickCount64() + 1000);
    return g_out != nullptr;
}

void SetGameBase(uintptr_t base) { g_gameBase.store(base); }
void TrackHero(bool on) { g_trackHero.store(on); }
uint32_t HeroGen() { return g_heroGen.load(); }

#if D2RVR_FIRST_PERSON
namespace {
using BloodMesh=framevr::weaponblood::Mesh;
struct BloodPart {
    uint32_t entity;
    uintptr_t self,model,bones;
    int bone;
    Mat inverseBind;
    std::shared_ptr<const BloodMesh> mesh;
    bool offhand=false;   // a shield's (weapon_surface.h Surface::offhand)
};

// Packed Granny rigid weapon layout. Reject unsupported vertex formats,
// missing CPU geometry and skinned pieces instead of painting a proxy.
std::shared_ptr<const BloodMesh> ReadBloodMesh(uintptr_t mesh) {
    uintptr_t vd=0,top=0,type=0,vertices=0,indices=0,extra=0;
    int nv=0,ni=0;
    float scale=0;
    if(!Get(mesh+8,&vd)||!vd||!Get(mesh+0x1c,&top)||!top||
       !Get(mesh+0x44,&extra)||!extra||!Get(extra+56,&scale)||!(scale>0&&scale<256)||
       !Get(vd,&type)||!type||!Get(vd+8,&nv)||nv<3||nv>65536||
       !Get(vd+12,&vertices)||!vertices||!Get(top+24,&ni)||ni<3||ni>393216||ni%3||
       !Get(top+28,&indices)||!indices)return {};
    constexpr int kinds[]={17,13,13,21,0},widths[]={4,4,4,2};
    for(int i=0;i<5;++i){
        int kind=0,width=0;
        if(!Get(type+i*44,&kind)||kind!=kinds[i]||
           (i<4&&(!Get(type+i*44+20,&width)||width!=widths[i])))return {};
    }
    struct Vertex {int16_t pos[4];uint8_t rest[12];};
    std::vector<Vertex> source(nv);
    auto result=std::make_shared<BloodMesh>();
    result->indices.resize(ni);
    if(!SafeCopy(source.data(),reinterpret_cast<const void*>(vertices),nv*sizeof(Vertex))||
       !SafeCopy(result->indices.data(),reinterpret_cast<const void*>(indices),ni*sizeof(uint16_t)))return {};
    for(auto index:result->indices)if(index>=nv)return {};
    result->vertices.reserve(nv);
    const float unit=scale/32767.f;
    for(const auto& v:source)result->AddVertex({v.pos[0]*unit,v.pos[1]*unit,v.pos[2]*unit});
    return result;
}
// Some game builds release the vertex/index streams once the GPU has them.
// Use the same named mesh from this installation, never a generic silhouette.
const std::filesystem::path& BloodFolder(){
    static const auto folder=[]()->std::filesystem::path{
        HMODULE module=nullptr;wchar_t path[32768]{};
        if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                reinterpret_cast<LPCWSTR>(&BloodFolder),&module)||!GetModuleFileNameW(module,path,32768))return {};
        return std::filesystem::path(path).parent_path()/L"d2r_vr_potions";
    }();
    return folder;
}
std::shared_ptr<const BloodMesh> CachedBloodMesh(std::string name,std::string* joint=nullptr) {
    for(char& c:name)if(c>='A'&&c<='Z')c+='a'-'A';
    // Weapon keys are mesh names. Whole shields use their asset folder.
    if((name.rfind("weapon_",0)!=0&&name.rfind("offhand_",0)!=0)||name.find_first_not_of("abcdefghijklmnopqrstuvwxyz_0123456789")!=std::string::npos)return {};
    const auto& folder=BloodFolder();
    if(folder.empty())return {};
    std::ifstream file(folder/(name+".wmesh"),std::ios::binary);
    uint32_t nv=0,ni=0;float scale=0;
    auto read=[&](void* p,size_t bytes){return bool(file.read(static_cast<char*>(p),bytes));};
    if(!read(&nv,4)||!read(&ni,4)||!read(&scale,4)||nv<3||nv>65536||ni<3||ni>393216||ni%3||!(scale>0&&scale<256))return {};
    std::vector<int16_t> xyz(nv*3);
    auto result=std::make_shared<BloodMesh>();
    result->indices.resize(ni);
    if(!read(xyz.data(),nv*6)||!read(result->indices.data(),ni*2))return {};
    if(joint){
        char label[96]{};
        if(!file.getline(label,sizeof label,'\0')||!label[0])return {};
        *joint=label;
    }
    for(auto index:result->indices)if(index>=nv)return {};
    const float unit=scale/32767.f;
    result->vertices.reserve(nv);
    for(size_t i=0;i<xyz.size();i+=3)result->AddVertex({xyz[i]*unit,xyz[i+1]*unit,xyz[i+2]*unit});
    return result;
}
void LearnBloodParts(std::vector<BloodPart>& parts,uint32_t entity,uintptr_t self) {
    uintptr_t model=0,rig=0,bones=0,bindings=0;
    int count=0,num=0;
    if(!self||!Get(self+8,&model)||!model||!Get(model+8,&rig)||!rig||
       !Get(rig+8,&count)||count<1||count>64||!Get(rig+12,&bones)||!bones)return;
    const auto before=parts.size();
    auto add=[&](int j,std::shared_ptr<const BloodMesh> geometry,bool offhand=false){
        Mat inverse{};
        if(!geometry||!SafeCopy(&inverse,reinterpret_cast<const void*>(bones+j*0xa4+0x50),sizeof inverse))return;
        parts.push_back({entity,self,model,bones,j,inverse,geometry,offhand});
    };
    // A shield is recognised as CaptureShield does: its item path, else its mesh's name.
    uintptr_t nameObject=0,pathPointer=0;
    const bool shieldPath=Get(self,&nameObject)&&nameObject&&Get(nameObject+8,&pathPointer)&&pathPointer&&
        Str(pathPointer).find("/items/armor/shield/")!=std::string::npos;
    // A rigid accessory must never suppress the whole skinned shield fallback.
    if(pathPointer&&Str(pathPointer).find("/items/armor/voodoo_head/")!=std::string::npos)return;
    if(!Get(model+0x54,&num)||num<1||num>16||!Get(model+0x58,&bindings)||!bindings)num=0;
    if(shieldPath&&num>1)return;
    for(int i=0;i<num;++i){
        uintptr_t mesh=0,bound=0,label=0,name=0;
        int n=0;
        if(!Get(bindings+i*8,&mesh)||!mesh||!Get(mesh+0x30,&n)||!Get(mesh,&name))continue;
        const auto meshName=Str(name);
        if(n>1&&meshName.find("flail")!=std::string::npos){
            std::string joint;
            auto geometry=CachedBloodMesh("weapon_joint_"+meshName,&joint);
            if(geometry)for(int j=0;j<count;++j){
                uintptr_t bone=0;
                if(Get(bones+j*0xa4,&bone)&&Str(bone)==joint){add(j,geometry);break;}
            }
            continue;
        }
        if(n!=1||!Get(mesh+0x34,&bound)||!bound||!Get(bound,&label)||!label)continue;
        const auto boneName=Str(label);
        const bool weapon=boneName.find("weapon_")!=std::string::npos||meshName.find("weapon_")!=std::string::npos;
        const bool shield=!weapon&&(shieldPath||framevr::guard::ShieldMesh(meshName));
        if(boneName.empty()||(!weapon&&!shield))continue;
        for(int j=0;j<count;++j){
            uintptr_t bone=0;
            if(!Get(bones+j*0xa4,&bone)||Str(bone)!=boneName)continue;
            auto geometry=ReadBloodMesh(mesh);
            if(!geometry&&!shield)geometry=CachedBloodMesh(meshName);
            add(j,geometry,shield);
            break;
        }
    }
    // A skeleton-only instance can retain the grip bone without MeshBindings.
    // The club and throwing knife use <bone>Shape for the rigid mesh.
    if(parts.size()==before){
        for(int j=0;j<count;++j){
            uintptr_t bone=0;
            if(!Get(bones+j*0xa4,&bone))continue;
            const auto label=Str(bone);
            if(label.rfind("weapon_",0)==0)add(j,CachedBloodMesh(label+"Shape"));
        }
    }
}
}

// Render thread only. Cache topology, never the pose. Revalidate the entity,
// its local parent and the skeleton before using this eye's bone transform.
static std::vector<framevr::weaponblood::Surface> EntitySurfaces(uint32_t equipment) {
    std::vector<framevr::weaponblood::Surface> out;
    HeroXform hero;
    if(!HeroTransform(&hero))return out;
    static uint32_t generation=0,key=0;
    static uint64_t retry=0;
    static std::vector<BloodPart> parts;
    const auto now=GetTickCount64();
    const auto gen=HeroGen();
    if(gen!=generation||key!=equipment){parts.clear();retry=0;generation=gen;key=equipment;}
    ecs::Locked lock(false);
    ecs::Header s,x;
    if(!ecs::HeaderOf(ecs::g_ss,ecs::g_vtS,&s)||!ecs::HeaderOf(ecs::g_xs,ecs::g_vtX,&x)||!x.components)return out;
    auto child=[&](uint32_t entity,uintptr_t& component){
        uint32_t index=0,parent=0;
        if(!ecs::Dense(x,entity,&index))return false;
        component=x.components+uintptr_t(index)*kTransformSize;
        return Get(component+0xc0,&parent)&&parent==hero.entity;
    };
    if(parts.empty()&&now>=retry&&s.packedEnd>s.packedBegin&&(s.packedEnd-s.packedBegin)/4<=32768){
        retry=now+1000;
        std::vector<uint32_t> entities((s.packedEnd-s.packedBegin)/4);
        if(!SafeCopy(entities.data(),reinterpret_cast<void*>(s.packedBegin),entities.size()*4))return out;
        for(auto e:entities){
            uintptr_t comp=0,self=0;
            if(child(e,comp)&&ecs::SkeletonOf(s,e,&self))LearnBloodParts(parts,e,self);
        }
    }
    for(const auto& part:parts){
        uintptr_t comp=0,self=0,model=0,rig=0,bones=0,pose=0,matrices=0;
        int count=0;Mat item{},bone{};
        if(!child(part.entity,comp)||!ecs::SkeletonOf(s,part.entity,&self)||self!=part.self||
           !Get(self+8,&model)||model!=part.model||!Get(model+8,&rig)||!rig||!Get(rig+12,&bones)||bones!=part.bones||
           !Get(self+0x20,&pose)||!pose||!Get(pose,&count)||count<=part.bone||count>64||
           !Get(pose+4,&matrices)||!matrices||
           !SafeCopy(&bone,reinterpret_cast<void*>(matrices+part.bone*sizeof(Mat)),sizeof bone)||
           !SafeCopy(&item,reinterpret_cast<void*>(comp+0x40),sizeof item))continue;
        auto final=Mul(Mul(part.inverseBind,bone),item);
        if(!std::all_of(final.m,final.m+16,[](float f){return std::isfinite(f);}))continue;
        framevr::weaponblood::Surface surface;
        surface.mesh=part.mesh;surface.offhand=part.offhand;
        std::copy_n(final.m,16,surface.world.data());
        const auto grip=Mul(bone,item);
        surface.attachment={grip.m[12],grip.m[13],grip.m[14]};
        out.push_back(std::move(surface));
    }
    if(out.empty())parts.clear();
    return out;
}

std::vector<framevr::weaponblood::Surface> WeaponSurfaces(uint32_t equipment) {
    auto parts=EntitySurfaces(equipment);
#ifdef D2RVR_NATIVE_OPENXR
    // A renderer-only held item need not have an ECS skeleton child. A shield
    // found there alone still takes the weapons from the posed grips.
    const bool weaponFound=std::any_of(parts.begin(),parts.end(),[](const auto& part){return !part.offhand;});
    const bool shieldFound=std::any_of(parts.begin(),parts.end(),[](const auto& part){return part.offhand;});
    AcquireSRWLockShared(&g_gunBoneLock);
    const auto pose=g_gunBone;
    const auto shield=g_shieldContext;
    const auto shieldAt=g_shieldAt;
    ReleaseSRWLockShared(&g_gunBoneLock);
    const auto now=GetTickCount64();
    const auto shieldCode=!shieldFound&&shieldAt&&now-shieldAt<=250&&shield.session==gamestate::LocalPlayer()&&
        shield.equipment==gamestate::HandsKey()?gamestate::ShieldCode():0;
    const bool needWeapon=!weaponFound&&pose.haveMelee&&now-pose.at<=250;
    if(!needWeapon&&!shieldCode)return parts;
    static const auto names=[]{
        std::map<std::string,std::string> entries;
        if(BloodFolder().empty())return entries;
        std::ifstream input(BloodFolder()/"weapon_index.txt");
        std::string code,name;
        while(input>>code>>name)if(code.size()==3&&name.size()<96)entries[code]=name;
        return entries;
    }();
    static const auto offsets=[]{
        std::map<std::pair<uint32_t,int>,Mat> entries;
        if(BloodFolder().empty())return entries;
        std::ifstream input(BloodFolder()/"weapon_pose.txt");
        std::string id;int cls;
        while(input>>id>>cls){
            Mat local{};local.m[15]=1;
            for(int i=0;i<12;++i)input>>local.m[(i/3)*4+i%3];
            if(input&&id.size()==3){
                const uint32_t key=uint32_t(id[0])|(uint32_t(id[1])<<8)|(uint32_t(id[2])<<16);
                entries[{key,cls}]=local;
            }
        }
        return entries;
    }();
    struct Cached {uint32_t code=0,variant=0,poseKey=0;std::shared_ptr<const BloodMesh> mesh;};
    static Cached cache[2];
    for(int h=0;h<2;++h){
        const bool plate=h==1&&shieldCode;
        const auto code=plate?shieldCode:needWeapon?pose.bloodCode[h]:0;
        if(!code)continue;
        auto& c=cache[h];
        const auto variant=plate?gamestate::ShieldVariant():0u;
        if(c.code!=code||c.variant!=variant){
            c={};c.code=code;c.variant=variant;
            for(auto key:{variant,code}){
                if(!key)continue;
                const char id[]={char(key),char(key>>8),char(key>>16),0};
                const auto found=names.find(id);
                if(found==names.end())continue;
                c.mesh=CachedBloodMesh(found->second);
                if(c.mesh){c.poseKey=key;break;}
            }
        }
        if(!c.mesh)continue;
        const auto offset=offsets.find({c.poseKey,pose.bloodClass});
        const auto& grip=plate?shield.attach:pose.bloodGrip[h];
        const auto world=offset==offsets.end()?grip:Mul(offset->second,grip);
        const auto* m=world.m;
        framevr::weaponblood::Surface part;part.mesh=c.mesh;part.hand=h;part.offhand=plate;
        std::copy_n(m,16,part.world.data());
        part.attachment={m[12],m[13],m[14]};
        parts.push_back(std::move(part));
    }
#endif
    return parts;
}

// [diag] the held weapons' entities whose parent is the hero's: their TransformComponent local
// (+0x00) and world (+0x40) - does the game change the weapon's own offset as he walks?
std::string WeaponEntityDiag() {
    HeroXform hx;
    const char* why = "";
    if (!HeroTransform(&hx, &why)) return std::string("no hero transform: ") + why;
    std::vector<uintptr_t> selves;
    {
        AcquireSRWLockShared(&g_itemSelfLock);
        const ULONGLONG now = GetTickCount64();
        for (const auto& [s, t] : g_itemSelves) if (now - t < 1000) selves.push_back(s);
        ReleaseSRWLockShared(&g_itemSelfLock);
    }
    ecs::Locked locked(false);   // read only
    std::string out;
    int children = 0;
    for (const uintptr_t s : selves) {
        uint32_t e = 0, i = 0; uintptr_t cb = 0;
        if (!ecs::EntityOf(s, &e) || !ecs::Dense(ecs::g_xs, e, &i) || !Get(ecs::g_xs + 0x38, &cb) || !cb) continue;
        const uintptr_t comp = cb + (uintptr_t)i * kTransformSize;
        uint32_t parent = 0xFFFFFFFFu; Get(comp + 0xC0, &parent);
        if ((parent & 0xFFFFF) != (hx.entity & 0xFFFFF)) continue;
        ++children;
        float l[16] = {}, w[16] = {};
        SafeCopy(l, (const void*)comp, 64); SafeCopy(w, (const void*)(comp + 0x40), 64);
        char b[300];
        snprintf(b, sizeof b, " [entity %u local t %.2f %.2f %.2f x %.2f %.2f %.2f y %.2f %.2f %.2f | world t %.1f %.1f %.1f]", e,
                 l[12], l[13], l[14], l[0], l[1], l[2], l[4], l[5], l[6], w[12], w[13], w[14]);
        out += b;
        // where it should be: its local x our R attach (model space) x the hero's matrix - the late
        // (+0x40, after the poses) and the early (+0x00, before them) one; against where it is
        Mat L, W, hl, hw, ra;
        memcpy(L.m, l, 64); memcpy(W.m, w, 64);
        SafeCopy(hl.m, (const void*)hx.comp, 64); SafeCopy(hw.m, (const void*)(hx.comp + 0x40), 64);
        AcquireSRWLockShared(&g_rAttachLock); ra = g_rAttach; ReleaseSRWLockShared(&g_rAttachLock);
        auto off = [&](const Mat& want, float* dist, float* deg) {
            *dist = Len(Sub(Pos(want), Pos(W)));
            const V3 a = Norm(V3{want.m[4], want.m[5], want.m[6]}), bb = Norm(V3{W.m[4], W.m[5], W.m[6]});
            *deg = acosf(std::clamp(Dot(a, bb), -1.0f, 1.0f)) * 57.2958f;
        };
        float d1, a1, d2, a2;
        off(Mul(Mul(L, ra), hw), &d1, &a1);
        off(Mul(Mul(L, ra), hl), &d2, &a2);
        snprintf(b, sizeof b, " | from our R attach x hero late: off %.2f units %.0f deg, x hero early: off %.2f units %.0f deg", d1, a1, d2, a2);
        out += b;
        {   // the third matrix at +0x80: what is it against W and against where we want it?
            Mat M2; SafeCopy(M2.m, (const void*)(comp + 0x80), 64);
            const Mat want = Mul(Mul(L, ra), hw);
            const V3 a = Norm(V3{M2.m[4], M2.m[5], M2.m[6]}), bb = Norm(V3{want.m[4], want.m[5], want.m[6]}), c = Norm(V3{W.m[4], W.m[5], W.m[6]});
            snprintf(b, sizeof b, " | +0x80 t %.1f %.1f %.1f (W t %.1f %.1f %.1f) y-axis vs want %.0f deg vs W %.0f deg, row3w %.2f", M2.m[12], M2.m[13], M2.m[14],
                     W.m[12], W.m[13], W.m[14], acosf(std::clamp(Dot(a, bb), -1.0f, 1.0f)) * 57.2958f, acosf(std::clamp(Dot(a, c), -1.0f, 1.0f)) * 57.2958f, M2.m[15]);
            out += b;
        }
        {   // the bone the game used, X = L^-1 W H^-1 (model space), against ours: X = F x R, F in R's own frame
            const Mat X = Mul(Mul(InvAffine(L), W), InvAffine(hw));
            const Mat F = Mul(X, InvAffine(ra));
            const float tr = F.m[0] + F.m[5] + F.m[10];
            const float ang = acosf(std::clamp((tr - 1.0f) * 0.5f, -1.0f, 1.0f)) * 57.2958f;
            V3 ax = {F.m[6] - F.m[9], F.m[8] - F.m[2], F.m[1] - F.m[4]};   // row-vector rotation: its axis (up to sign)
            ax = Len(ax) > 1e-5f ? Norm(ax) : V3{0, 0, 0};
            snprintf(b, sizeof b, " | F in R's frame: t %.3f %.3f %.3f turn %.1f deg about %.2f %.2f %.2f diag %.2f %.2f %.2f | row lengths X %.2f %.2f %.2f ours %.2f %.2f %.2f",
                     F.m[12], F.m[13], F.m[14], ang, ax.x, ax.y, ax.z, F.m[0], F.m[5], F.m[10],
                     Len(V3{X.m[0], X.m[1], X.m[2]}), Len(V3{X.m[4], X.m[5], X.m[6]}), Len(V3{X.m[8], X.m[9], X.m[10]}),
                     Len(V3{ra.m[0], ra.m[1], ra.m[2]}), Len(V3{ra.m[4], ra.m[5], ra.m[6]}), Len(V3{ra.m[8], ra.m[9], ra.m[10]}));
            out += b;
            std::vector<Mat> po; int at;
            AcquireSRWLockShared(&g_rAttachLock); po = g_diagOld; at = g_diagAttach; ReleaseSRWLockShared(&g_rAttachLock);
            if (at >= 0 && at < (int)po.size()) {
                const Mat& g = po[at];
                snprintf(b, sizeof b, " | game R attach rows %.2f %.2f %.2f", Len(V3{g.m[0], g.m[1], g.m[2]}), Len(V3{g.m[4], g.m[5], g.m[6]}), Len(V3{g.m[8], g.m[9], g.m[10]}));
                out += b;
            }
        }
        if (d1 > 0.05f || a1 > 3.0f) {   // which bone, in which pose, does it follow instead? the best three
            std::vector<Mat> po, pn; int wr, at; uintptr_t sk;
            AcquireSRWLockShared(&g_rAttachLock); po = g_diagOld; pn = g_diagNew; wr = g_diagWrist; at = g_diagAttach; sk = g_diagSkel; ReleaseSRWLockShared(&g_rAttachLock);
            std::vector<std::string> names;
            AcquireSRWLockShared(&g_namesLock);
            if (const auto it = g_boneNames.find(sk); it != g_boneNames.end()) names = it->second;
            ReleaseSRWLockShared(&g_namesLock);
            struct Hit { float score, dist, deg; int bone; const char* pose; };
            std::vector<Hit> hits;
            auto test = [&](const Mat& bone, int i, const char* pose) {
                float d, a; off(Mul(Mul(L, bone), hw), &d, &a);
                hits.push_back({d + a * 0.01f, d, a, i, pose});
            };
            for (int i = 0; i < (int)po.size() && i < (int)pn.size(); ++i) { test(po[i], i, "game"); test(pn[i], i, "ours"); }
            if (wr >= 0 && at >= 0 && at < (int)po.size())   // the game's attach-in-wrist on our wrist
                test(Mul(Mul(po[at], InvAffine(po[wr])), pn[wr]), at, "game-local-on-our-wrist");
            std::sort(hits.begin(), hits.end(), [](const Hit& x, const Hit& y) { return x.score < y.score; });
            for (size_t k = 0; k < hits.size() && k < 3; ++k) {
                snprintf(b, sizeof b, " | best %zu: %s %s (%d) off %.2f %.0f deg", k + 1, hits[k].pose,
                         hits[k].bone < (int)names.size() ? names[hits[k].bone].c_str() : "?", hits[k].bone, hits[k].dist, hits[k].deg);
                out += b;
            }
        }
    }
    char head[120];
    snprintf(head, sizeof head, "hero entity %u, %d held-weapon skeletons lately, %d of them his children:", hx.entity, (int)selves.size(), children);
    return head + out;
}
#endif

bool HeroTransform(HeroXform* out, const char** why) {
    static const char* const kNoHero = "the hero has not been posed in the last 2 s";
    const uintptr_t self = g_heroSelf.load();
    if (!g_gameBase.load() || !self || GetTickCount64() - g_heroSeen.load() > 2000) { if (why) *why = kNoHero; return false; }
    {   // Nothing to find: the storages are the ones known and his entity the one kept. Read under
        // the shared lock - the same checks as below, on each storage's header (ten guarded reads
        // for thirteen) - so the pose workers reading placements do not wait on this.
        ecs::Locked locked(false);
        ecs::Header x, s; uintptr_t held = 0; uint32_t i = 0;
        if (ecs::g_cachedSelf == self && ecs::HeaderOf(ecs::g_xs, ecs::g_vtX, &x) && ecs::HeaderOf(ecs::g_ss, ecs::g_vtS, &s) &&
            ecs::SkeletonOf(s, ecs::g_cachedEntity, &held) && held == self && ecs::Dense(x, ecs::g_cachedEntity, &i) && x.components) {
            out->self = self;
            out->entity = ecs::g_cachedEntity;
            out->comp = uintptr_t(x.components) + (uintptr_t)i * kTransformSize;
            out->parent = 0xFFFFFFFFu;
            Get(out->comp + 0xC0, &out->parent);
            return true;
        }
    }
    // The storages or his entity are to be found again (or do not read): exclusively, as it replaces them.
    ecs::Locked locked(true);
    if (!ecs::IsStorage(ecs::g_xs, ecs::g_vtX) || !ecs::IsStorage(ecs::g_ss, ecs::g_vtS)) {
        // looked for at most twice a second (a failed look reads ~200 pool entries)
        const ULONGLONG now = GetTickCount64();
        if (now - ecs::g_lastStorageLook < 500) { if (why) *why = ecs::g_why; return false; }
        ecs::g_lastStorageLook = now;
        if (!ecs::FindStorages()) { if (why) *why = ecs::g_why; return false; }
        ecs::g_cachedSelf = 0;
    }
    // The entity: kept while its SkeletonComponent still holds this instance, else looked up.
    uintptr_t held = 0;
    if (ecs::g_cachedSelf != self || !ecs::SkeletonOf(ecs::g_cachedEntity, &held) || held != self) {
        uint32_t e = 0;
        ecs::g_cachedSelf = 0;
        static uintptr_t failSelf = 0;
        static ULONGLONG failAt = 0;
        const ULONGLONG now = GetTickCount64();
        if (self == failSelf && now - failAt < 500) { if (why) *why = ecs::g_why; return false; }   // one pass per half second
        if (!ecs::EntityOf(self, &e)) {
            failSelf = self; failAt = now;
            ecs::g_why = "the hero's SkeletonInstance is in no SkeletonComponent"; if (why) *why = ecs::g_why; return false;
        }
        ecs::g_cachedSelf = self; ecs::g_cachedEntity = e;
    }
    uint32_t i = 0; uintptr_t cb = 0;
    if (!ecs::Dense(ecs::g_xs, ecs::g_cachedEntity, &i) || !Get(ecs::g_xs + 0x38, &cb) || !cb) {
        ecs::g_why = "the hero's entity has no TransformComponent"; if (why) *why = ecs::g_why; return false;
    }
    out->self = self;
    out->entity = ecs::g_cachedEntity;
    out->comp = cb + (uintptr_t)i * kTransformSize;
    out->parent = 0xFFFFFFFFu;
    Get(out->comp + 0xC0, &out->parent);
    return true;
}

// The game-drawn ceiling's units (vr/engine_units.cpp; these two adapted from natpoh/diablo2-vr-port, MIT, see
// THIRD_PARTY.md): any entity's TransformComponent, and the model instance its ModelComponent holds once the
// game has made it. type_seq<ModelComponent> (0x1DBE40) gives the model storage's place in the registry, as
// the other two; looked for at most twice a second.
constexpr uint64_t RVA_TYPE_SEQ_MODEL = 0x1DBE40;
constexpr uint32_t kModelCompSize = 0x88;   // ModelComponent: its model instance at +0
uintptr_t g_ms = 0, g_vtM = 0;              // the model storage and its vtable then (under ecs::g_lock)
ULONGLONG g_modelLook = 0;

bool EntityTransform(uint32_t entity, uintptr_t* comp) {
    {   // the storages known: read under the shared lock, whatever the answer
        ecs::Locked locked(false);
        ecs::Header x;
        if (ecs::HeaderOf(ecs::g_xs, ecs::g_vtX, &x) && ecs::IsStorage(ecs::g_ss, ecs::g_vtS)) {
            uint32_t i = 0;
            if (!ecs::Dense(x, entity, &i) || !x.components) return false;
            *comp = uintptr_t(x.components) + (uintptr_t)i * kTransformSize;
            return true;
        }
    }
    ecs::Locked locked(true);   // to be found again
    if (!ecs::IsStorage(ecs::g_xs, ecs::g_vtX) || !ecs::IsStorage(ecs::g_ss, ecs::g_vtS)) {
        const ULONGLONG now = GetTickCount64();
        if (now - ecs::g_lastStorageLook < 500) return false;
        ecs::g_lastStorageLook = now;
        if (!ecs::FindStorages()) return false;
        ecs::g_cachedSelf = 0;
    }
    uint32_t i = 0; uintptr_t cb = 0;
    if (!ecs::Dense(ecs::g_xs, entity, &i) || !Get(ecs::g_xs + 0x38, &cb) || !cb) return false;
    *comp = cb + (uintptr_t)i * kTransformSize;
    return true;
}

uintptr_t EntityModelInstance(uint32_t entity) {
    {   // the model storage known: read under the shared lock, whatever the answer
        ecs::Locked locked(false);
        ecs::Header m;
        if (ecs::HeaderOf(g_ms, g_vtM, &m)) {
            uint32_t i = 0; uintptr_t inst = 0;
            return ecs::Dense(m, entity, &i) && m.components && Get(uintptr_t(m.components) + (uintptr_t)i * kModelCompSize, &inst) ? inst : 0;
        }
    }
    ecs::Locked locked(true);   // g_ms and g_vtM are found, and replaced, below
    if (!ecs::IsStorage(g_ms, g_vtM)) {
        const ULONGLONG now = GetTickCount64();
        if (now - g_modelLook < 500) return 0;
        g_modelLook = now;
        g_ms = g_vtM = 0;
        const uintptr_t reg = d2rsig::Addr(RVA_ECS_REGISTRY), seq = d2rsig::Addr(RVA_TYPE_SEQ_MODEL);
        uintptr_t b = 0, e = 0, st = 0, vt = 0;
        if (!reg || !seq || !Get(reg, &b) || !Get(reg + 8, &e) || e <= b || (e - b) % 0x28 || (e - b) / 0x28 > 4096) return 0;
        const uint32_t ix = (uint32_t)((int (*)())seq)();
        if (ix >= (e - b) / 0x28 || !Get(b + ix * 0x28 + 0x20, &st) || !st || !Get(st, &vt) || !vt) return 0;
        g_ms = st; g_vtM = vt;
    }
    uint32_t i = 0; uintptr_t cb = 0, inst = 0;
    return ecs::Dense(g_ms, entity, &i) && Get(g_ms + 0x38, &cb) && cb && Get(cb + (uintptr_t)i * kModelCompSize, &inst) ? inst : 0;
}

void SetFresh(FreshFn fn) { g_fresh.store(fn); }
void SetFreshHands(FreshHandsFn fn) { g_freshHands.store(fn); }

void SetEyeGround(float x, float z, bool valid) {
    AcquireSRWLockExclusive(&g_inLock);g_eyeGround[0]=x;g_eyeGround[1]=z;g_eyeGroundOk=valid;ReleaseSRWLockExclusive(&g_inLock);
}
void SetHeroPos(float x, float y, float z) {
    AcquireSRWLockExclusive(&g_inLock);g_heroPos[0]=x;g_heroPos[1]=y;g_heroPos[2]=z;ReleaseSRWLockExclusive(&g_inLock);
}

void** OrigSlot() { return (void**)&g_orig; }
void* Detour() { return (void*)&Hook; }

}  // namespace skel
