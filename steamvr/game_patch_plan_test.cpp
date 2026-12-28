// [game_patches]: fingerprints with bytes left out, and the bytes the transparent filter patch writes.
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include "game_patch_plan.h"
#include "../vr/game_patch_signatures.h"

using namespace gamepatch;

static int32_t At(const uint8_t* p) { int32_t v; std::memcpy(&v, p, 4); return v; }

static void Signatures() {
    const uint8_t live[] = {0x48, 0x8B, 0x86, 0xA8, 0x00, 0x00, 0x00, 0x48};
    const uint16_t same[] = {0x48, 0x8B, 0x86, 0xA8, 0x00, 0x00, 0x00, 0x48};
    const uint16_t holes[] = {0x48, Any, 0x86, Any, Any, 0x00, 0x00, 0x48};
    const uint16_t other[] = {0x48, 0x8B, 0x86, 0xA8, 0x00, 0x00, 0x00, 0x49};   // the last byte differs
    const uint16_t first[] = {0x49, Any, Any, Any, Any, Any, Any, Any};          // only the first is compared, and differs
    const uint16_t bad[] = {0x48, 0x8B, 0x200, 0xA8, 0x00, 0x00, 0x00, 0x48};    // not a byte and not Any
    assert(SigMatches(live, same, 8));
    assert(SigMatches(live, holes, 8));
    assert(!SigMatches(live, other, 8));
    assert(SigMatches(live, other, 7));      // the differing byte is past what was asked
    assert(!SigMatches(live, first, 8));
    assert(!SigMatches(live, bad, 8));
    assert(!SigMatches(live, same, 0));      // nothing compared proves nothing
    assert(!SigMatches(nullptr, same, 8));
    assert(!SigMatches(live, nullptr, 8));

    // The game's fingerprints against themselves, and with any one byte changed: each byte is compared.
    using namespace gamepatches::abi;
    const struct { const uint16_t* sig; size_t size; } all[] = {
        {FilterHeadSig, sizeof FilterHeadSig / 2}, {FilterLoopSig, sizeof FilterLoopSig / 2}, {FilterSkipSig, sizeof FilterSkipSig / 2},
        {AccountCallSig, sizeof AccountCallSig / 2}, {AccountSig, sizeof AccountSig / 2},
        {LevelGetSig, sizeof LevelGetSig / 2}, {LevelSetSig, sizeof LevelSetSig / 2}, {DrawNameBeginSig, sizeof DrawNameBeginSig / 2},
        {DrawNameEndSig, sizeof DrawNameEndSig / 2}, {EventBeginSig, sizeof EventBeginSig / 2}, {EventEndSig, sizeof EventEndSig / 2},
        {SelectionCallSig, sizeof SelectionCallSig / 2},
        {ShadowUpdateSig, sizeof ShadowUpdateSig / 2}, {ShadowSpotCallSig, sizeof ShadowSpotCallSig / 2}, {ShadowSpotSig, sizeof ShadowSpotSig / 2},
        {ShadowFitCentreSig, sizeof ShadowFitCentreSig / 2}, {ShadowFitExtentSig, sizeof ShadowFitExtentSig / 2},
        {ShadowCollectSig, sizeof ShadowCollectSig / 2}, {ShadowBucketsSig, sizeof ShadowBucketsSig / 2}, {ShadowBucketLookupSig, sizeof ShadowBucketLookupSig / 2},
        {ShadowRenderSig, sizeof ShadowRenderSig / 2}, {ShadowRenderPassSig, sizeof ShadowRenderPassSig / 2}, {ShadowRenderEndSig, sizeof ShadowRenderEndSig / 2},
        {ShadowRenderSunCallSig, sizeof ShadowRenderSunCallSig / 2}, {ShadowRenderNegativeCallSig, sizeof ShadowRenderNegativeCallSig / 2},
        {ShadowKickCallSig, sizeof ShadowKickCallSig / 2}, {ShadowWaitSig, sizeof ShadowWaitSig / 2},
        {CullKickSig, sizeof CullKickSig / 2}, {CullKickCallSig, sizeof CullKickCallSig / 2}, {CullWaitSig, sizeof CullWaitSig / 2},
        {CullJobSig, sizeof CullJobSig / 2}, {CullJobCopySig, sizeof CullJobCopySig / 2}, {CullFrustumCopySig, sizeof CullFrustumCopySig / 2},
        {CullJobTestSig, sizeof CullJobTestSig / 2}, {CullBoxSig, sizeof CullBoxSig / 2}, {CullBoxFrontSig, sizeof CullBoxFrontSig / 2},
        {CullBoxEndSig, sizeof CullBoxEndSig / 2},
        {PresentSig, sizeof PresentSig / 2}, {PresentQueueSig, sizeof PresentQueueSig / 2}, {PresentCallSig, sizeof PresentCallSig / 2},
        {PresentTargetSig, sizeof PresentTargetSig / 2},
        {EndedSig, sizeof EndedSig / 2}, {EndedSiblingSig, sizeof EndedSiblingSig / 2}, {EndedTellSig, sizeof EndedTellSig / 2},
        {EndedCallerSig, sizeof EndedCallerSig / 2},
        {PoolAdvanceSig, sizeof PoolAdvanceSig / 2}, {PoolGetPageSig, sizeof PoolGetPageSig / 2}, {PoolMakeSig, sizeof PoolMakeSig / 2},
        {PoolPageEndSig, sizeof PoolPageEndSig / 2},
        {PaletteStretchSig, sizeof PaletteStretchSig / 2},
        {MeshLoopSig, sizeof MeshLoopSig / 2}, {MeshLatchSig, sizeof MeshLatchSig / 2},
        {PopcornSimSig, sizeof PopcornSimSig / 2}, {PopcornSimCallSig, sizeof PopcornSimCallSig / 2},
        {PopcornUpdateSig, sizeof PopcornUpdateSig / 2}, {PopcornUpdateCallSig, sizeof PopcornUpdateCallSig / 2},
    };
    for (const auto& s : all) {
        uint8_t bytes[160];
        assert(s.size <= sizeof bytes);
        for (size_t i = 0; i < s.size; ++i) { assert(s.sig[i] <= 0xFF); bytes[i] = uint8_t(s.sig[i]); }
        assert(SigMatches(bytes, s.sig, s.size));
        for (size_t i = 0; i < s.size; ++i) {
            bytes[i] ^= 0x01;
            assert(!SigMatches(bytes, s.sig, s.size));
            bytes[i] ^= 0x01;
        }
    }
    // The loop's fingerprint begins with the load the jump replaces, then the byte that is kept.
    const uint8_t load[] = {0x48, 0x8B, 0x86, 0xA8, 0x00, 0x00, 0x00};
    for (size_t i = 0; i < sizeof load; ++i) assert(FilterLoopSig[i] == load[i]);
    assert(FilterLoopRva - FilterHeadRva == sizeof FilterHeadSig / 2);   // the head runs up to the loop: one stretch
    assert(FilterLoopRva % 8 == 0);                                      // the 8 bytes written are one aligned word
}

static void Displacements() {
    int32_t d = 0;
    assert(Rel32(0x1000, 0x1000, d) && d == 0);
    assert(Rel32(0x1000, 0x0FFB, d) && d == -5);
    assert(Rel32(0x100000000ull, 0x100000000ull + 0x7FFFFFFF, d) && d == INT32_MAX);
    assert(!Rel32(0x100000000ull, 0x100000000ull + 0x80000000ull, d));
    assert(Rel32(0x100000000ull, 0x100000000ull - 0x80000000ull, d) && d == INT32_MIN);
    assert(!Rel32(0x100000000ull, 0x100000000ull - 0x80000001ull, d));
}

static void Branches() {
    // 0x1000: jne back to 0x1000 (near) ; jmp +2 (short) ; call 0x2000 ; nops
    uint8_t code[32] = {};
    std::memset(code, 0x90, sizeof code);
    code[0] = 0x0F; code[1] = 0x85; const int32_t back = -6; std::memcpy(code + 2, &back, 4);   // -> 0x1000
    code[6] = 0xEB; code[7] = 0x02;                                                             // -> 0x100A
    code[8] = 0xE8; const int32_t call = 0x2000 - (0x1008 + 5); std::memcpy(code + 9, &call, 4);   // -> 0x2000
    code[13] = 0x74; code[14] = 0xF8;                                                           // je -> 0x1007
    assert(BranchesInto(code, sizeof code, 0x1000, 0x1000, 0x1000) == 1);
    assert(BranchesInto(code, sizeof code, 0x1000, 0x100A, 0x100A) == 1);
    assert(BranchesInto(code, sizeof code, 0x1000, 0x2000, 0x2000) == 1);
    assert(BranchesInto(code, sizeof code, 0x1000, 0x1001, 0x1006) == 0);   // nothing lands inside the first instruction
    assert(BranchesInto(code, sizeof code, 0x1000, 0x1001, 0x1007) == 1);   // the je does, into the short jump's second byte
    assert(BranchesInto(code, sizeof code, 0x1000, 0x1000, 0x2000) == 4);
    assert(BranchesInto(code, 6, 0x1000, 0x100A, 0x100A) == 0);             // only what is given is read
    assert(BranchesInto(code, 7, 0x1000, 0x100A, 0x100A) == 0);             // a short jump cut off after its first byte
    assert(BranchesInto(nullptr, 8, 0x1000, 0, ~0ull) == 0);
    // The game's loop: from the skip stretch, the way back lands on the load's first byte and nowhere inside it.
    using namespace gamepatches::abi;
    uint8_t skip[sizeof FilterSkipSig / 2];
    for (size_t i = 0; i < sizeof skip; ++i) skip[i] = uint8_t(FilterSkipSig[i]);
    assert(BranchesInto(skip, sizeof skip, FilterSkipRva, FilterLoopRva, FilterLoopRva) == 1);
    assert(BranchesInto(skip, sizeof skip, FilterSkipRva, FilterLoopRva + 1, FilterLoopRva + 6) == 0);
    // ... and the loop's own flag test leaves for the skip stretch's first byte.
    uint8_t loop[sizeof FilterLoopSig / 2];
    for (size_t i = 0; i < sizeof loop; ++i) loop[i] = uint8_t(FilterLoopSig[i]);
    assert(BranchesInto(loop, sizeof loop, FilterLoopRva, FilterSkipRva, FilterSkipRva) == 1);
    assert(BranchesInto(loop, sizeof loop, FilterLoopRva, FilterLoopRva + 1, FilterLoopRva + 6) == 0);
    assert(FilterFunctionRva < FilterHeadRva && FilterSkipRva + sizeof skip < FilterFunctionEnd);
}

// The profiler accounting call: what the fingerprint itself proves about the jump that is changed.
static void Accounting() {
    using namespace gamepatches::abi;
    uint8_t call[sizeof AccountCallSig / 2];
    for (size_t i = 0; i < sizeof call; ++i) call[i] = uint8_t(AccountCallSig[i]);
    assert(call[AccountJumpAt] == 0x74);                                   // je, one byte of distance
    const uint64_t target = AccountCallRva + AccountJumpAt + 2 + call[AccountJumpAt + 1];
    assert(target == AccountCallRva + 25);                                 // past both calls ...
    const uint8_t end[] = {0x48, 0x8B, 0x5C, 0x24, 0x30, 0x48, 0x83, 0xC4, 0x20, 0x5F, 0xC3};   // ... at the function's end: restore, return
    assert(sizeof call == 25 + sizeof end && !std::memcmp(call + 25, end, sizeof end));
    assert(call[AccountSecondCallAt] == 0xE8);
    assert(AccountCallRva + AccountSecondCallAt + 5 + At(call + AccountSecondCallAt + 1) == AccountRva);   // the call skipped is the function proven
    assert(AccountJumpAlways == 0xEB);                                     // jmp rel8: same length, same distance
}

// The debug event level: the fingerprints' own distances lead to the one int and to its reader.
static void DebugNames() {
    using namespace gamepatches::abi;
    const auto bytes = [](const uint16_t* sig, size_t n, uint8_t* out) { for (size_t i = 0; i < n; ++i) out[i] = uint8_t(sig[i]); };
    uint8_t get[7], set[7], begin[14], end[27], eventBegin[9], eventEnd[9];
    bytes(LevelGetSig, 7, get); bytes(LevelSetSig, 7, set); bytes(DrawNameBeginSig, 14, begin); bytes(DrawNameEndSig, 27, end);
    bytes(EventBeginSig, 9, eventBegin); bytes(EventEndSig, 9, eventEnd);
    // mov eax, [rip + d] ; ret   and   mov [rip + d], ecx ; ret: both at the level's int
    assert(get[0] == 0x8B && get[1] == 0x05 && get[6] == 0xC3 && LevelGetRva + 6 + At(get + 2) == LevelRva);
    assert(set[0] == 0x89 && set[1] == 0x0D && set[6] == 0xC3 && LevelSetRva + 6 + At(set + 2) == LevelRva);
    // the four tests call that reader ...
    assert(DrawNameBeginRva + 5 + At(begin + 1) == LevelGetRva && DrawNameEndRva + 5 + At(end + 1) == LevelGetRva);
    assert(EventBeginRva + 5 + At(eventBegin + 1) == LevelGetRva && EventEndRva + 5 + At(eventEnd + 1) == LevelGetRva);
    // ... a draw's name on both sides against 1 (cmp eax, 1 ; jle), an event's begin and end against 0 (test eax, eax ; jle)
    const uint8_t above1[] = {0x83, 0xF8, 0x01}, above0[] = {0x85, 0xC0};
    assert(!std::memcmp(begin + 5, above1, 3) && begin[8] == 0x0F && begin[9] == 0x8E);
    assert(!std::memcmp(end + 5, above1, 3) && end[8] == 0x7E);
    assert(!std::memcmp(eventBegin + 5, above0, 2) && eventBegin[7] == 0x7E && !std::memcmp(eventEnd + 5, above0, 2) && eventEnd[7] == 0x7E);
    // the draw's end event is the event end proven (its test is 9 bytes into that function)
    assert(end[13] == 0xE8 && DrawNameEndRva + 18 + At(end + 14) == EventEndRva - 9);
    // so the level written keeps the passes' events and drops the draws' names
    assert(LevelWithoutDrawNames > 0 && !(LevelWithoutDrawNames > 1));
}

static void Filter() {
    // The game at 0x7FF6'0000'0000, the cave 0x10000 below it.
    const uint64_t base = 0x7FF600000000ull, site = base + 0xFDC740, skip = base + 0xFDCAAD, cave = base - 0x10000;
    const FilterPlan p = PlanFilter(site, skip, cave, 0x48);
    assert(p.ok);
    // cave: test dword ptr [rsi+8], 0x21800000 / jz skip / mov rax,[rsi+0xA8] / jmp site+7
    const uint8_t test[] = {0xF7, 0x46, 0x08, 0x00, 0x00, 0x80, 0x21};
    assert(!std::memcmp(p.cave, test, 7));
    assert(p.cave[7] == 0x0F && p.cave[8] == 0x84);
    assert(cave + 13 + At(p.cave + 9) == skip);
    assert(At(p.cave + 9) == int32_t(0xFDCAAD + 0x10000 - 13));
    const uint8_t load[] = {0x48, 0x8B, 0x86, 0xA8, 0x00, 0x00, 0x00};
    assert(!std::memcmp(p.cave + 13, load, 7));
    assert(p.cave[20] == 0xE9);
    assert(cave + 25 + At(p.cave + 21) == site + 7);
    // site: jmp cave, a two-byte nop, the eighth byte as it was
    assert(p.site[0] == 0xE9);
    assert(site + 5 + At(p.site + 1) == cave);
    assert(At(p.site + 1) == -int32_t(0xFDC740 + 0x10000 + 5));
    assert(p.site[5] == 0x66 && p.site[6] == 0x90 && p.site[7] == 0x48);
    // The exact bytes for these addresses.
    const uint8_t wantCave[25] = {0xF7, 0x46, 0x08, 0x00, 0x00, 0x80, 0x21, 0x0F, 0x84, 0xA0, 0xCA, 0xFE, 0x00,
                                  0x48, 0x8B, 0x86, 0xA8, 0x00, 0x00, 0x00, 0xE9, 0x2E, 0xC7, 0xFE, 0x00};
    const uint8_t wantSite[8] = {0xE9, 0xBB, 0x38, 0x01, 0xFF, 0x66, 0x90, 0x48};
    assert(!std::memcmp(p.cave, wantCave, sizeof wantCave));
    assert(!std::memcmp(p.site, wantSite, sizeof wantSite));

    // A cave above the game works the same.
    const FilterPlan up = PlanFilter(site, skip, base + 0x40000000, 0x48);
    assert(up.ok && site + 5 + At(up.site + 1) == base + 0x40000000 && base + 0x40000000 + 13 + At(up.cave + 9) == skip);

    // Out of a relative jump's reach, either way: no plan, nothing to write.
    const FilterPlan farUp = PlanFilter(site, skip, site + 0x80000010ull, 0x48);
    const FilterPlan farDown = PlanFilter(site, skip, site - 0x80000010ull, 0x48);
    assert(!farUp.ok && !farDown.ok);
    for (uint8_t b : farUp.site) assert(b == 0);
    for (uint8_t b : farUp.cave) assert(b == 0);
    // The very edge: the jump to the cave reaches, the way back does not (the cave's end is 20 bytes farther).
    const FilterPlan edge = PlanFilter(site, skip, site + 5 + 0x7FFFFFFFull, 0x48);
    assert(!edge.ok);
    // No address, no plan.
    assert(!PlanFilter(0, skip, cave, 0x48).ok && !PlanFilter(site, 0, cave, 0x48).ok && !PlanFilter(site, skip, 0, 0x48).ok);
}

static void Levels() {
    assert(LevelDecision(0) == Level::Leave && LevelDecision(1) == Level::Leave);
    assert(LevelDecision(2) == Level::Lower && LevelDecision(3) == Level::Lower && LevelDecision(16) == Level::Lower);
    assert(LevelDecision(17) == Level::Refuse && LevelDecision(-1) == Level::Refuse && LevelDecision(0x3F800000) == Level::Refuse);
    assert(LevelWithoutDrawNames == 1);
}

// selection_walk: the call's five bytes become one instruction that does nothing; anything but a call is refused.
static void SelectionWalk() {
    using namespace gamepatches::abi;
    uint8_t live[sizeof SelectionCallSig / 2];
    for (size_t i = 0; i < sizeof live; ++i) live[i] = uint8_t(SelectionCallSig[i]);
    assert(SelectionCallAt + CallBytes <= sizeof live);
    assert(live[SelectionCallAt] == 0xE8);
    // the call goes to the walk, 0xFA8EE0, and what follows it is the test of the window's byte through r15
    const uint64_t next = SelectionCallRva + SelectionCallAt + CallBytes;
    assert(next + int64_t(At(live + SelectionCallAt + 1)) == 0xfa8ee0);
    assert(live[SelectionCallAt + 5] == 0x41 && live[SelectionCallAt + 6] == 0x80 && live[SelectionCallAt + 7] == 0x3F && live[SelectionCallAt + 8] == 0x00);
    assert(SelectionCallRva >= SelectionFunctionRva && next < SelectionFunctionEnd);
    {
        // D2RLoader 1.4.0: its jump and five NOPs after the call (the bytes in the owner's log, 2026-12-03). The same
        // arguments and call, so the same patch; the game's own signature does not match it.
        const uint8_t loader[] = {0x49,0x8B,0x02,0x48,0x8D,0x55,0xB8,0x48,0x89,0x45,0xE8,0x48,0x8D,0x4D,0xC8,0x48,0x8D,0x45,0x50,0x4C,0x89,0x7D,
            0xB8,0x48,0x89,0x45,0xC0,0xE8,0x98,0x76,0xFF,0xFF,0xE9,0x03,0xD8,0xE7,0x02,0x90,0x90,0x90,0x90,0x90};
        static_assert(sizeof loader == sizeof SelectionCallSigLoader / 2);
        assert(SigMatches(loader, SelectionCallSigLoader, sizeof loader) && !SigMatches(loader, SelectionCallSig, sizeof loader));
        for (size_t i = 0; i < SelectionCallAt + CallBytes; ++i) assert(SelectionCallSigLoader[i] == SelectionCallSig[i]);
        for (size_t i = 0; i < sizeof loader; ++i) {   // every compared byte is compared
            if (SelectionCallSigLoader[i] == Any) continue;
            uint8_t changed[sizeof loader];std::memcpy(changed, loader, sizeof loader);changed[i] ^= 0x01;
            assert(!SigMatches(changed, SelectionCallSigLoader, sizeof loader));
        }
        static_assert(Any == 0x100);
    }
    const CallNop plan = PlanCallNop(live + SelectionCallAt);
    const uint8_t nop[] = {0x0F, 0x1F, 0x44, 0x00, 0x00};
    assert(plan.ok && !std::memcmp(plan.bytes, nop, sizeof nop) && sizeof plan.bytes == CallBytes);
    assert(!PlanCallNop(live).ok);           // not a call
    assert(!PlanCallNop(nullptr).ok);
    const uint8_t jump[] = {0xE9, 0, 0, 0, 0};
    assert(!PlanCallNop(jump).ok);
    // The stretch holds no jump into the middle of the call. Read as jumps, the call's own distance (76 FF) is
    // one that lands in the call: its bytes are left out of the search, and a jump before or after is still found.
    assert(BranchesInto(live, sizeof live, SelectionCallRva, SelectionCallRva + SelectionCallAt + 1, SelectionCallRva + SelectionCallAt + 4) == 1);
    assert(BranchesIntoInstruction(live, sizeof live, SelectionCallRva, SelectionCallAt, CallBytes) == 0);
    uint8_t jumps[sizeof live];
    std::memcpy(jumps, live, sizeof live);
    jumps[0] = 0xEB; jumps[1] = uint8_t(SelectionCallAt + 2 - 2);          // jmp to the call's third byte, from the stretch's start
    assert(BranchesIntoInstruction(jumps, sizeof jumps, SelectionCallRva, SelectionCallAt, CallBytes) == 1);
    jumps[1] = uint8_t(SelectionCallAt - 2);                                // to the call's first byte: that is no jump into its middle
    assert(BranchesIntoInstruction(jumps, sizeof jumps, SelectionCallRva, SelectionCallAt, CallBytes) == 0);
    std::memcpy(jumps, live, sizeof live);
    jumps[sizeof live - 2] = 0xEB; jumps[sizeof live - 1] = uint8_t(-int(sizeof live - SelectionCallAt - 1));   // back to the call's second byte, from the stretch's end
    assert(BranchesIntoInstruction(jumps, sizeof jumps, SelectionCallRva, SelectionCallAt, CallBytes) == 1);
    assert(BranchesIntoInstruction(live, sizeof live, SelectionCallRva, sizeof live, CallBytes) == 0);      // an instruction past the code: nothing to find
    assert(BranchesIntoInstruction(nullptr, sizeof live, SelectionCallRva, SelectionCallAt, CallBytes) == 0);
}

// Once per pair: what a second eye pass may keep of the first's shadows.
static void ShadowPasses() {
    SunFrame sun{1,5,7,100,12,1.f};
    for(int i=0;i<4;++i)sun.fit[i*5]=i<3?1/60.f:1.f;
    sun.fit[12]=20;   // a hero 1200 units out
    sun.area={{-.8,-.5},{.6,.9}};
    auto next=sun;
    next.serial=2;next.at=140;next.casters=9;next.area={{-.7,-.5},{.6,.8}};   // the other eye: fewer casters, a smaller part
    assert(SameSun(sun,next) && SunHeld(sun,next));
    auto changed=next;changed.serial=3;assert(!SameSun(sun,changed) && !SunHeld(sun,changed));
    changed=next;changed.at=201;assert(!SameSun(sun,changed));
    changed=next;changed.at=99;assert(!SameSun(sun,changed));
    changed=next;changed.session++;assert(!SameSun(sun,changed));
    changed=next;changed.view++;assert(!SameSun(sun,changed));
    changed=next;changed.casters=0;assert(!SameSun(sun,changed));
    changed=next;changed.light=0;assert(!SameSun(sun,changed));
    changed=next;changed.light=.9f;assert(!SameSun(sun,changed));
    changed=next;changed.fit[12]+=.001f;assert(!SameSun(sun,changed));    // the light's view moved
    changed=next;changed.fit[12]+=.00002f;assert(SameSun(sun,changed));   // a rounding
    changed=next;changed.area.hi[0]=.61;assert(!SameSun(sun,changed) && SunHeld(sun,changed));   // casters the map does not have
    changed=next;changed.area={};assert(!SameSun(sun,changed));
    ShadowPair pair;
    const uint64_t passes = 0x1000, other = 0x2000;
    // a pair: the first fits, the second keeps
    assert(ShadowUpdate(true, Pass::First, passes, true, pair) == Shadow::Fit && pair.fitted && pair.passes == passes);
    assert(ShadowUpdate(true, Pass::Second, passes, true, pair) == Shadow::Keep);
    // ... once: a second update of the same pass fits (nothing is left)
    assert(!pair.fitted && ShadowUpdate(true, Pass::Second, passes, true, pair) == Shadow::Fit);
    // off, or a draw that stands alone: always the game's own, and nothing is left for a later pass
    pair = {true, passes};
    assert(ShadowUpdate(false, Pass::Second, passes, true, pair) == Shadow::Fit && !pair.fitted);
    pair = {true, passes};
    assert(ShadowUpdate(true, Pass::Alone, passes, true, pair) == Shadow::Fit && !pair.fitted);
    assert(ShadowUpdate(true, Pass::Second, passes, true, pair) == Shadow::Fit);
    // a second pass with no first seen (the first was not drawn, or drew no world)
    pair = {};
    assert(ShadowUpdate(true, Pass::Second, passes, true, pair) == Shadow::Fit);
    // a first pass whose fit went by the visible set (no look-at point): the second fits its own
    assert(ShadowUpdate(true, Pass::First, passes, false, pair) == Shadow::Fit && !pair.fitted);
    assert(ShadowUpdate(true, Pass::Second, passes, true, pair) == Shadow::Fit);
    // the look-at point gone in the second pass, or another object
    assert(ShadowUpdate(true, Pass::First, passes, true, pair) == Shadow::Fit);
    assert(ShadowUpdate(true, Pass::Second, passes, false, pair) == Shadow::Fit);
    assert(ShadowUpdate(true, Pass::First, passes, true, pair) == Shadow::Fit);
    assert(ShadowUpdate(true, Pass::Second, other, true, pair) == Shadow::Fit);
    assert(ShadowUpdate(true, Pass::First, 0, true, pair) == Shadow::Fit && !pair.fitted);
    // a first pass drawn again (a new pair) replaces what the one before left
    assert(ShadowUpdate(true, Pass::First, other, true, pair) == Shadow::Fit);
    assert(ShadowUpdate(true, Pass::First, passes, true, pair) == Shadow::Fit);
    assert(ShadowUpdate(true, Pass::Second, passes, true, pair) == Shadow::Keep);
    // the offsets the hooks use, against the fingerprints that prove them
    using namespace gamepatches::abi;
    assert(ShadowSpotCallSig[8] == 0x70 && ShadowSpotCallSig[9] == 0x05 && ShadowSpotOffset == 0x570);          // lea rcx, [rbx + 0x570]
    assert(ShadowRenderNegativeCallSig[31] == 0x90 && ShadowRenderNegativeCallSig[32] == 0x02 && ShadowViewSize == 0x290);   // lea rcx, [r13 + 0x290]
    assert(ShadowFitCentreSig[10] == 0x28 && ShadowFitCentreSig[11] == 0x01 && CameraHasLookAt == 0x128);
    assert(ShadowBucketsSig[58] == 0x08 && ShadowBucketsSig[62] == 0x08 && ShadowBucketCount == 8);            // mov [rdi + 8], rax / mov [rbx + 8], rax
    // where the stretches' own displacements go: the two bucket names, the lookup, the spot lights' update, the two kicks
    const auto to = [](uint64_t rva, const uint16_t* sig, size_t at, size_t size) {
        uint8_t d[4];
        for (int i = 0; i < 4; ++i) d[i] = uint8_t(sig[at + size - 4 + i]);
        return rva + at + size + int64_t(At(d));
    };
    assert(to(ShadowBucketsRva, ShadowBucketsSig, 0, 7) == ShadowBucketNameRva[0]);
    assert(to(ShadowBucketsRva, ShadowBucketsSig, 24, 7) == ShadowBucketNameRva[1]);
    assert(to(ShadowBucketsRva, ShadowBucketsSig, 19, 5) == ShadowBucketLookupRva && to(ShadowBucketsRva, ShadowBucketsSig, 37, 5) == ShadowBucketLookupRva);
    assert(to(ShadowSpotCallRva, ShadowSpotCallSig, 18, 5) == ShadowSpotRva);
    assert(to(ShadowKickCallRva, ShadowKickCallSig, 75, 5) == ShadowKickRva);
    assert(to(CullKickCallRva, CullKickCallSig, 67, 5) == CullKickRva);
    assert(to(ShadowRenderSunCallRva, ShadowRenderSunCallSig, 54, 5) == ShadowRenderRva);
    assert(to(ShadowRenderNegativeCallRva, ShadowRenderNegativeCallSig, 58, 5) == ShadowRenderRva);
    assert(to(CullJobTestRva, CullJobTestSig, 26, 5) == CullBoxRva);
    assert(to(CullJobCopyRva, CullJobCopySig, 71, 5) == CullFrustumCopyRva);
    // the hooks sit on whole instructions inside their fingerprints
    assert(ShadowUpdateHookBytes <= sizeof ShadowUpdateSig / 2 && ShadowCollectHookBytes <= sizeof ShadowCollectSig / 2 &&
           ShadowRenderHookBytes <= sizeof ShadowRenderSig / 2 && CullKickHookBytes <= sizeof CullKickSig / 2);
}

// One present a pair: which Present is held back, and which of the game's waits for the swap chain goes with it.
static void PresentOnce() {
    PresentPair pair;
    // a pair: the first pass's present is held, the wait before the second's target is left out, the second's is made
    PresentPass(true, Pass::First, pair);
    assert(PresentWaits(pair));                                   // the first pass's own wait
    assert(PresentCalled(pair) == Present::Hold && pair.waitOwed);
    PresentPass(true, Pass::Alone, pair);                         // between the two draws
    PresentPass(true, Pass::Second, pair);
    assert(!PresentWaits(pair) && !pair.waitOwed);                // left out, once
    assert(PresentWaits(pair));
    assert(PresentCalled(pair) == Present::Make);
    PresentPass(true, Pass::Alone, pair);
    assert(PresentCalled(pair) == Present::Make && PresentWaits(pair));
    // over many pairs: as many waits made as presents made, and every pair presents once
    int waits = 0, made = 0, held = 0;
    for (int i = 0; i < 100; ++i) {
        for (const Pass pass : {Pass::First, Pass::Second}) {
            PresentPass(true, pass, pair);
            waits += PresentWaits(pair);
            (PresentCalled(pair) == Present::Make ? made : held)++;
            PresentPass(true, Pass::Alone, pair);
        }
    }
    assert(waits == 100 && made == 100 && held == 100);
    // off, or a draw that stands alone (a menu, an eye by turns, a draw inside a pass): the game's own
    for (const Pass pass : {Pass::Alone, Pass::First, Pass::Second}) {
        PresentPass(false, pass, pair);
        assert(PresentWaits(pair) && PresentCalled(pair) == Present::Make && !pair.waitOwed);
    }
    for (const Pass pass : {Pass::Alone, Pass::Second}) {
        PresentPass(true, pass, pair);
        assert(PresentWaits(pair) && PresentCalled(pair) == Present::Make && !pair.waitOwed);
    }
    // a first pass presents twice (a draw the mod did not see): only one is held
    PresentPass(true, Pass::First, pair);
    assert(PresentCalled(pair) == Present::Hold && PresentCalled(pair) == Present::Make);
    assert(!PresentWaits(pair) && PresentWaits(pair));
    // a draw inside the first pass (Alone before the present): nothing is held
    PresentPass(true, Pass::First, pair);
    PresentPass(true, Pass::Alone, pair);
    assert(PresentCalled(pair) == Present::Make && PresentWaits(pair));
    // switched off between a held present and the next wait: the wait is still left out, then all is the game's
    PresentPass(true, Pass::First, pair);
    assert(PresentCalled(pair) == Present::Hold);
    PresentPass(false, Pass::Second, pair);
    assert(!PresentWaits(pair) && PresentCalled(pair) == Present::Make && PresentWaits(pair));
    // a first pass with no second (the pair was not finished): the next frame's wait is the one left out
    PresentPass(true, Pass::First, pair);
    assert(PresentCalled(pair) == Present::Hold);
    PresentPass(true, Pass::Alone, pair);
    PresentPass(true, Pass::First, pair);
    assert(!PresentWaits(pair) && PresentCalled(pair) == Present::Hold);
    PresentPass(true, Pass::Second, pair);
    assert(!PresentWaits(pair) && PresentCalled(pair) == Present::Make);

    // the swap chain's table with Present replaced
    uintptr_t copied[TableBefore + SwapChainSlots], out[TableBefore + SwapChainSlots] = {}, original = 0;
    for (size_t i = 0; i < std::size(copied); ++i) copied[i] = 0x7000 + i * 8;
    const uintptr_t shim = 0x123456;
    assert(ShimTable(copied, TableBefore, SwapChainSlots, PresentSlot, shim, out, original));
    assert(original == copied[TableBefore + PresentSlot] && out[TableBefore + PresentSlot] == shim);
    for (size_t i = 0; i < std::size(copied); ++i) assert(i == TableBefore + PresentSlot || out[i] == copied[i]);
    assert(!ShimTable(copied, TableBefore, PresentSlot, PresentSlot, shim, out, original));     // a table that ends before the slot
    assert(!ShimTable(nullptr, TableBefore, SwapChainSlots, PresentSlot, shim, out, original));
    assert(!ShimTable(copied, TableBefore, SwapChainSlots, PresentSlot, 0, out, original));
    copied[TableBefore + PresentSlot] = 0;
    assert(!ShimTable(copied, TableBefore, SwapChainSlots, PresentSlot, shim, out, original));  // an empty entry
    copied[TableBefore + PresentSlot] = shim;
    assert(!ShimTable(copied, TableBefore, SwapChainSlots, PresentSlot, shim, out, original));  // already ours

    // the fingerprints against what the hooks rely on
    using namespace gamepatches::abi;
    const size_t n = sizeof PresentSig / 2;
    assert(PresentSig[n - 3] == 0xff && PresentSig[n - 2] == 0x50 && PresentSig[n - 1] == PresentSlot * 8);   // call [rax + 0x40]
    const size_t call = 21;                                                                             // the call in PresentCallSig
    uint8_t d[4];
    for (int i = 0; i < 4; ++i) d[i] = uint8_t(PresentCallSig[call + 1 + i]);
    assert(PresentCallSig[call] == 0xe8 && PresentCallRva + call + 5 + int64_t(At(d)) == PresentRva);
    for (int i = 0; i < 4; ++i) d[i] = uint8_t(PresentQueueSig[10 + i]);
    assert(PresentQueueRva + 14 + int64_t(At(d)) == PresentCallRva);                                    // "no other presenter" goes to the call
    assert(PresentTargetSig[10] == 0x49 && PresentTargetSig[11] == 0x8b && PresentTargetSig[12] == 0x48 &&
           PresentTargetSig[13] == PresentChainLatencyHandle);                                          // mov rcx, [r8 + 0x40]
    assert(PresentTargetSig[20] == 0x48 && PresentTargetSig[21] == 0x85 && PresentTargetSig[22] == 0xc9 && PresentTargetSig[23] == 0x74);   // test rcx, rcx / je
    assert(PresentTargetHookBytes == 17 && PresentTargetHookBytes <= sizeof PresentTargetSig / 2 && PresentTargetSig[PresentTargetHookBytes] == 0x48);
}

// effect_listener_guard: what the fingerprints prove, and when the game's listener is called.
static void EffectEnded() {
    using namespace gamepatches::abi;
    const size_t n = sizeof EndedSig / 2;
    const auto bytes = [](const uint16_t* sig, size_t count, uint8_t* out) { for (size_t i = 0; i < count; ++i) out[i] = uint8_t(sig[i]); };
    uint8_t ended[sizeof EndedSig / 2], sibling[sizeof EndedSiblingSig / 2], caller[sizeof EndedCallerSig / 2];
    bytes(EndedSig, n, ended);
    bytes(EndedSiblingSig, sizeof sibling, sibling);
    bytes(EndedCallerSig, sizeof caller, caller);
    // The function names itself where the listener looks for its own entry on the list: the fingerprint begins at its first byte.
    assert(LeaSelf(EndedSig, n, EndedSelfAt));
    assert(!LeaSelf(EndedSig, n, EndedSelfAt - 1) && !LeaSelf(EndedSig, n, n - 6) && !LeaSelf(nullptr, n, EndedSelfAt));
    uint16_t moved[sizeof EndedSig / 2];
    std::memcpy(moved, EndedSig, sizeof moved);
    moved[EndedSelfAt + 3] = 0xD0;                                          // another distance: another place
    assert(!LeaSelf(moved, n, EndedSelfAt));
    moved[EndedSelfAt + 3] = Any;                                           // a byte not compared proves nothing
    assert(!LeaSelf(moved, n, EndedSelfAt));
    // The hooked bytes: mov [rsp+10],rbx / push rdi / sub rsp,20 / mov rdi,[rcx+EndedEffectAt] - whole, with no
    // branch or address in them, and nothing in the proven bytes jumps into them.
    const uint8_t prologue[] = {0x48, 0x89, 0x5C, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x79, uint8_t(EndedEffectAt)};
    assert(EndedHookBytes == sizeof prologue && !std::memcmp(ended, prologue, sizeof prologue));
    assert(BranchesInto(ended, n, EndedRva, EndedRva + 1, EndedRva + EndedHookBytes - 1) == 0);
    // ... then the lock guard on effect + 0x20: lea rdx,[rdi+0x20] and the call - address 0x20 when the handle holds none.
    assert(ended[22] == 0x48 && ended[23] == 0x8D && ended[24] == 0x57 && ended[25] == 0x20 && ended[26] == 0xE8);
    assert(EndedRva + 31 + int64_t(At(ended + 27)) == 0xa46950);
    assert(EndedRva < EndedEnd && EndedEnd - EndedRva > n);
    // The sibling tests the same pointer and returns without one: mov rcx,[rcx+0x10] / test rcx,rcx / jne / ret.
    assert(sibling[3] == EndedEffectAt && sibling[4] == 0x48 && sibling[5] == 0x85 && sibling[6] == 0xC9 && sibling[13] == 0xC3);
    assert(EndedSiblingRva + 2 + sizeof sibling == EndedRva);               // right before it: two int3 between
    // The tell hands rcx = the handle and rdx = r13; the caller's call reaches the tell's function with rdx = &effect.
    assert(EndedTellSig[0] == 0x49 && EndedTellSig[1] == 0x8B && EndedTellSig[2] == 0xD5);
    assert(EndedTellSig[7] == 0xFF && EndedTellSig[8] == 0x55);
    assert(caller[18] == 0x48 && caller[19] == 0x8D && caller[20] == 0x54 && caller[21] == 0x24 && caller[22] == 0x28 && caller[23] == 0xE8);
    const uint64_t tell = EndedCallerRva + 28 + int64_t(At(caller + 24));
    assert(tell == 0xa470f0 && tell < EndedTellRva && EndedTellRva - tell < 0x300);
    // Called only for a handle read that holds an effect; the log's "another effect" never changes that.
    assert(EndedCall(true, 0x1234) == Ended::Call);
    assert(EndedCall(true, 0) == Ended::Skip);
    assert(EndedCall(false, 0x1234) == Ended::Skip && EndedCall(false, 0) == Ended::Skip);
    assert(!EndedOther(0x1234, 0x1234) && EndedOther(0x1234, 0x5678));
    assert(!EndedOther(0, 0x5678) && !EndedOther(0x1234, 0));
}

// upload_pool_keep: the hook's two instructions, the layout it reads, and the number of spares it keeps.
static void PoolKeep() {
    using namespace gamepatches::abi;
    // The hook covers push rsi; sub rsp, 0x20 - two whole instructions, six bytes.
    const uint16_t prologue[] = {0x40, 0x56, 0x48, 0x83, 0xec, 0x20};
    static_assert(PoolAdvanceHookBytes == sizeof prologue / 2);
    for (size_t i = 0; i < std::size(prologue); ++i) assert(PoolAdvanceSig[i] == prologue[i]);
    // The fields read come from the fingerprint itself: the lists (lea r8, [rcx+0x28]), the spare count
    // (mov eax, [rcx+0x20]) and the cap compare (cmp eax, [rsi+0x64]) that the jump past the destroying loop follows.
    auto has = [](std::initializer_list<uint16_t> bytes) {
        const size_t n = bytes.size(), size = sizeof PoolAdvanceSig / 2;
        for (size_t at = 0; at + n <= size; ++at)
            if (std::equal(bytes.begin(), bytes.end(), PoolAdvanceSig + at)) return true;
        return false;
    };
    assert(PoolInFlight == 0x28 && has({0x4c, 0x8d, 0x41, 0x28}));
    assert(PoolSpareCount == 0x20 && has({0x8b, 0x41, 0x20}) && has({0xff, 0x46, 0x20}));
    assert(PoolSpareCap == 0x64 && PoolAdvanceSig[PoolCapCompareAt] == 0x3b && PoolAdvanceSig[PoolCapCompareAt + 1] == 0x46 &&
           PoolAdvanceSig[PoolCapCompareAt + 2] == 0x64 && PoolAdvanceSig[PoolCapCompareAt + 3] == 0x0f && PoolAdvanceSig[PoolCapCompareAt + 4] == 0x86);
    assert(has({0x44, 0x8b, 0x41, 0x58}));   // the frame index the three lists turn on
    // Calm (2 pages a frame) keeps the game's 8; a fight of 47 pages a frame keeps two frames' and a quarter, 107.
    assert(PoolKeepFor(8, 2) == 8 && PoolKeepFor(8, 0) == 8 && PoolKeepFor(8, 47) == 107 && PoolKeepFor(20, 6) == 20 && PoolKeepFor(10, 6) == 15);
    // Busy: at least 8 pages and half the busiest pool's frame.
    assert(PoolBusy(35, 70) && PoolBusy(70, 70) && !PoolBusy(34, 70) && !PoolBusy(7, 10) && PoolBusy(8, 0));
    // The page call: rcx is the pool (mov rdi, rcx); the spare list's first node (+0x10) against its sentinel
    // (lea rax, [rdi+0x10]); the count it takes one from (dec [rdi+0x20]); the jump to the common end.
    auto in = [](const uint16_t* sig, size_t size, std::initializer_list<uint16_t> bytes) {
        for (size_t at = 0; at + bytes.size() <= size; ++at)
            if (std::equal(bytes.begin(), bytes.end(), sig + at)) return true;
        return false;
    };
    const size_t getSize = sizeof PoolGetPageSig / 2, makeSize = sizeof PoolMakeSig / 2, endSize = sizeof PoolPageEndSig / 2;
    assert(in(PoolGetPageSig, getSize, {0x48, 0x8b, 0xf9}) && in(PoolGetPageSig, getSize, {0x48, 0x8b, 0x5f, 0x10}) &&
           in(PoolGetPageSig, getSize, {0x48, 0x8d, 0x47, 0x10}) && in(PoolGetPageSig, getSize, {0xff, 0x4f, 0x20}) && PoolSpares == 0x10);
    uint8_t g[sizeof PoolGetPageSig / 2];
    for (size_t i = 0; i < getSize; ++i) g[i] = uint8_t(PoolGetPageSig[i]);
    assert(g[getSize - 5] == 0xE9 && PoolGetPageRva + getSize + At(g + getSize - 4) == PoolPageEndRva);
    // The new page: a node linked to itself, +0x10/+0x18/+0x20 cleared, one more live page; the end sets +0x18 to 0
    // (r12d is 0: xor r12d, r12d in the call's head) and returns the node.
    assert(in(PoolMakeSig, makeSize, {0x48, 0x89, 0x00, 0x48, 0x89, 0x40, 0x08}) && in(PoolMakeSig, makeSize, {0xff, 0x47, 0x60}) &&
           PoolLivePages == 0x60 && in(PoolGetPageSig, getSize, {0x45, 0x33, 0xe4}));
    assert(PoolPageEndSig[0] == 0x44 && PoolPageEndSig[1] == 0x89 && PoolPageEndSig[2] == 0x63 && PoolPageEndSig[3] == 0x18 &&
           in(PoolPageEndSig, endSize, {0x48, 0x8b, 0xc3}) && PoolPageEndSig[endSize - 1] == 0xc3);
    assert(PoolMakeRva > PoolGetPageRva && PoolMakeRva < PoolPageEndRva);
    // Up at once, down a few pages an advance, never below what is wanted.
    assert(PoolKeptNext(8, 60, 4) == 60 && PoolKeptNext(60, 8, 4) == 56 && PoolKeptNext(10, 8, 4) == 8 && PoolKeptNext(60, 60, 4) == 60);
    uint32_t kept = 60, advances = 0;
    while (kept > 8) { kept = PoolKeptNext(kept, 8, 4); ++advances; }
    assert(advances == 13);
    // The peak holds for its time after it was last reached, then follows the frames.
    PoolPeak peak;
    assert(PoolPeakNow(peak, 47, 1000, 4000) == 47 && PoolPeakNow(peak, 30, 3000, 4000) == 47 && PoolPeakNow(peak, 47, 4500, 4000) == 47);
    assert(PoolPeakNow(peak, 30, 8000, 4000) == 47 && PoolPeakNow(peak, 2, 8501, 4000) == 2 && PoolPeakNow(peak, 3, 8600, 4000) == 3);
}

// palette_once: the stretch's two calls, the registers the cave reads, and the cave and calls it writes.
static void PaletteOnce() {
    using namespace gamepatches::abi;
    uint8_t s[sizeof PaletteStretchSig / 2];
    for (size_t i = 0; i < sizeof s; ++i) s[i] = uint8_t(PaletteStretchSig[i]);
    // Both are relative calls whose displacements land on the allocation and the fill.
    assert(s[PaletteAllocAt] == 0xE8 && s[PaletteFillAt] == 0xE8 && PaletteFillAt + CallBytes == sizeof s);
    assert(PaletteStretchRva + PaletteAllocAt + CallBytes + At(s + PaletteAllocAt + 1) == PaletteAllocRva);
    assert(PaletteStretchRva + PaletteFillAt + CallBytes + At(s + PaletteFillAt + 1) == PaletteFillRva);
    // The allocation's fixed size and alignment (what the cave's stub replaces with the object and bone set) ...
    const uint8_t sizeAlign[] = {0x41, 0xB9, 0x00, 0x01, 0x00, 0x00, 0x89, 0x74, 0x24, 0x20, 0x41, 0xB8, 0x00, 0x60, 0x00, 0x00};
    assert(std::memcmp(s + 12, sizeAlign, sizeof sizeAlign) == 0 && PaletteBytes == 0x6000 && PaletteAlign == 0x100);
    // ... and the fill's object and bone set, from r13 and r15d, just before its call.
    const uint8_t fillArgs[] = {0x41, 0x8B, 0xD7, 0x49, 0x8B, 0xCD};   // mov edx, r15d; mov rcx, r13
    assert(std::memcmp(s + PaletteFillAt - sizeof fillArgs, fillArgs, sizeof fillArgs) == 0);
    // No write to r13 or r15 in between: no instruction in the stretch has them as a destination (REX.B with
    // reg 5 or 7 in a mov's r/m, or REX.R with an lea/mov load into them).
    for (size_t i = 0; i + 2 < PaletteFillAt; ++i) {
        const uint8_t rex = s[i], op = s[i + 1], modrm = s[i + 2];
        if ((rex & 0xF0) != 0x40) continue;
        const bool loadInto = (op == 0x8B || op == 0x8D) && (rex & 4) && (((modrm >> 3) & 7) == 5 || ((modrm >> 3) & 7) == 7);
        const bool movTo = op == 0x89 && (rex & 1) && (modrm >> 6) == 3 && ((modrm & 7) == 5 || (modrm & 7) == 7);
        assert(!loadInto && !movTo);
    }
    // The plan: two stubs and two calls of the same length.
    const uint64_t allocSite = 0x141036F67, fillSite = 0x141036FE3, cave = 0x141100000, allocate = 0x7FF812340000, fill = 0x7FF812350000;
    const PalettePlan p = PlanPalette(allocSite, fillSite, cave, allocate, fill);
    assert(p.ok);
    const uint8_t head[] = {0x4D, 0x89, 0xE8, 0x45, 0x89, 0xF9, 0x48, 0xB8};   // mov r8, r13; mov r9d, r15d; mov rax, imm64
    assert(std::memcmp(p.cave, head, sizeof head) == 0);
    uint64_t imm = 0;
    std::memcpy(&imm, p.cave + 8, 8);
    assert(imm == allocate && p.cave[16] == 0xFF && p.cave[17] == 0xE0 && p.cave[18] == 0xCC);
    assert(p.cave[PaletteFillStub] == 0x48 && p.cave[PaletteFillStub + 1] == 0xB8);
    std::memcpy(&imm, p.cave + PaletteFillStub + 2, 8);
    assert(imm == fill && p.cave[PaletteFillStub + 10] == 0xFF && p.cave[PaletteFillStub + 11] == 0xE0);
    assert(p.allocCall[0] == 0xE8 && allocSite + CallBytes + At(p.allocCall + 1) == cave);
    assert(p.fillCall[0] == 0xE8 && fillSite + CallBytes + At(p.fillCall + 1) == cave + PaletteFillStub);
    // Out of a relative call's reach: nothing.
    assert(!PlanPalette(allocSite, fillSite, allocSite + 0x90000000ull, allocate, fill).ok);
    // The table's key: the object and the bone set in one word, distinct for distinct pairs; 0 (not kept) when either
    // does not fit.
    const uint64_t object = 0x7FF812345670ull;
    assert(PaletteKey(object, 3) == ((object << 16) | 3) && PaletteKey(object, 3) != PaletteKey(object, 4));
    assert(PaletteKey(object, 3) != PaletteKey(object + 0x10, 3) && PaletteKey(object, 0) != 0 && PaletteKey(object, 0xFFFF) != 0);
    assert(PaletteKey(0, 1) == 0 && PaletteKey(uint64_t(1) << 47, 1) == 0 && PaletteKey(object, 0x10000) == 0);
    // A slot is claimable when its state is another pair's, written or still marked busy; never this pair's.
    assert(!PaletteClaimable(5, 5) && !PaletteClaimable(5 | PaletteBusy, 5));
    assert(PaletteClaimable(4, 5) && PaletteClaimable(4 | PaletteBusy, 5) && PaletteClaimable(0, 5));
}

// particle_mesh_guard: the loop's head and latch as the fingerprints hold them, and the jump and cave it writes.
// popcorn_sim_once / popcorn_update_once: each call site loads the particle singleton, reads the frame time and calls
// its system; each hook covers whole instructions of a prologue with no branch and no address in it.
static void PopcornOnce() {
    using namespace gamepatches::abi;
    uint8_t s[sizeof PopcornSimCallSig / 2], u[sizeof PopcornUpdateCallSig / 2];
    for (size_t i = 0; i < sizeof s; ++i) s[i] = uint8_t(PopcornSimCallSig[i]);
    for (size_t i = 0; i < sizeof u; ++i) u[i] = uint8_t(PopcornUpdateCallSig[i]);
    auto rel = [](uint64_t siteRva, const uint8_t* bytes, size_t at, size_t len) { return siteRva + at + len + At(bytes + at + len - 4); };
    // The simulation's call: the frame time first, then mov rcx, [singleton] (48 8b 0d) and the call, the call's own last bytes.
    assert(s[0] == 0xE8 && rel(PopcornSimCallRva, s, 0, 5) == FrameTimeRva);
    assert(s[36] == 0x48 && s[37] == 0x8B && s[38] == 0x0D && rel(PopcornSimCallRva, s, 36, 7) == PopcornSingletonRva);
    assert(s[43] == 0xE8 && 43 + 5 == sizeof s && rel(PopcornSimCallRva, s, 43, 5) == PopcornSimRva);
    const uint8_t stepInXmm1[] = {0x0F, 0x28, 0xC8};   // movaps xmm1, xmm0: the step goes in as the second argument
    assert(std::memcmp(s + 33, stepInXmm1, sizeof stepInXmm1) == 0);
    // The update's call: mov rbx, [singleton] (48 8b 1d), the frame time and the raw frame time, the call.
    assert(u[0] == 0x48 && u[1] == 0x8B && u[2] == 0x1D && rel(PopcornUpdateCallRva, u, 0, 7) == PopcornSingletonRva);
    assert(u[7] == 0xE8 && rel(PopcornUpdateCallRva, u, 7, 5) == FrameTimeRva);
    assert(u[15] == 0xE8 && rel(PopcornUpdateCallRva, u, 15, 5) == RawFrameTimeRva);
    assert(u[38] == 0xE8 && rel(PopcornUpdateCallRva, u, 38, 5) == PopcornUpdateRva);
    // The hooks' bytes: whole instructions (the instruction after them starts where the hook ends).
    const uint16_t simHead[] = {0x48, 0x8b, 0xc4, 0x53, 0x56, 0x57, 0x41, 0x55, 0x48, 0x83, 0xec, 0x58};
    static_assert(PopcornSimHookBytes == sizeof simHead / 2);
    for (size_t i = 0; i < std::size(simHead); ++i) assert(PopcornSimSig[i] == simHead[i]);
    assert(PopcornSimSig[PopcornSimHookBytes] == 0x48 && PopcornSimSig[PopcornSimHookBytes + 1] == 0x89);   // mov [rax+0x10], rbp
    const uint16_t updateHead[] = {0x48, 0x8b, 0xc4, 0x48, 0x89, 0x58, 0x10, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57};
    static_assert(PopcornUpdateHookBytes == sizeof updateHead / 2);
    for (size_t i = 0; i < std::size(updateHead); ++i) assert(PopcornUpdateSig[i] == updateHead[i]);
    assert(PopcornUpdateSig[PopcornUpdateHookBytes] == 0x48 && PopcornUpdateSig[PopcornUpdateHookBytes + 1] == 0x8d);   // lea rbp, [rsp-0x70]
    // The simulation keeps its step from xmm1 (movaps xmm6, xmm1) and its byte from r8b (movzx r14d, r8b).
    const uint16_t keeps[] = {0x45, 0x0f, 0xb6, 0xf0, 0x0f, 0x29, 0x70, 0xb8, 0x0f, 0x28, 0xf1};
    for (size_t i = 0; i < std::size(keeps); ++i) assert(PopcornSimSig[27 + i] == keeps[i]);
}

static void MeshGuard() {
    using namespace gamepatches::abi;
    uint8_t h[sizeof MeshLoopSig / 2], l[sizeof MeshLatchSig / 2];
    for (size_t i = 0; i < sizeof h; ++i) h[i] = uint8_t(MeshLoopSig[i]);
    for (size_t i = 0; i < sizeof l; ++i) l[i] = uint8_t(MeshLatchSig[i]);
    // The bounds check: cmp rdi, [rbp+0x3a8]; jb past the failing branch, to the read of the list.
    const uint8_t check[] = {0x48, 0x3B, 0xBD, 0xA8, 0x03, 0x00, 0x00, 0x72};
    assert(std::memcmp(h + MeshGuardFailAt - 9, check, sizeof check) == 0);
    const uint32_t read = MeshGuardFailAt + int8_t(h[MeshGuardFailAt - 1]);
    const uint8_t load[] = {0x48, 0x8B, 0x85, 0xA0, 0x03, 0x00, 0x00, 0x48, 0x8B, 0x0C, 0xC8};   // mov rax, [rbp+0x3a0]; mov rcx, [rax+rcx*8]
    assert(read + 5 + sizeof load <= sizeof h && std::memcmp(h + read + 5, load, sizeof load) == 0);
    // The failing branch begins with the 5-byte lea the jump replaces, and the game's assertion call follows it.
    const uint8_t lea[] = {0x48, 0x8D, 0x44, 0x24, 0x58};
    static_assert(MeshGuardFailBytes == sizeof lea && MeshGuardFailBytes == CallBytes);
    assert(std::memcmp(h + MeshGuardFailAt, lea, sizeof lea) == 0 && h[read - 10] == 0xE8 && h[read - 1] == 0xCC);
    // Only the jb and the je over int3 land in the branch's stretch; nothing lands inside the lea.
    assert(BranchesIntoInstruction(h, sizeof h, MeshLoopRva, MeshGuardFailAt, MeshGuardFailBytes) == 0);
    // The latch compares the index with [r14+0x1c8] and goes back to the head; the exit follows it.
    const uint8_t latch[] = {0x49, 0x3B, 0xBE, 0xC8, 0x01, 0x00, 0x00, 0x0F, 0x82};
    assert(std::memcmp(l + MeshExitAt - 6 - 7, latch, sizeof latch) == 0);
    assert(MeshLatchRva + MeshExitAt + At(l + MeshExitAt - 4) == MeshLoopRva);
    assert(l[MeshExitAt] == 0x44 && l[MeshExitAt + 1] == 0x0F && l[MeshExitAt + 2] == 0x28);   // movaps xmm9, ...
    // The plan: the site jumps to the cave; the cave counts and jumps to the exit.
    const uint64_t site = 0x141036750 + MeshGuardFailAt, exit = 0x1410372C1 + MeshExitAt, cave = 0x141100000, counter = 0x7FF812340040;
    const MeshGuardPlan p = PlanMeshGuard(site, exit, cave, counter);
    assert(p.ok && p.site[0] == 0xE9 && site + CallBytes + At(p.site + 1) == cave);
    uint64_t imm = 0;
    std::memcpy(&imm, p.cave + 2, 8);
    assert(p.cave[0] == 0x48 && p.cave[1] == 0xB8 && imm == counter);
    assert(p.cave[10] == 0xF0 && p.cave[11] == 0xFF && p.cave[12] == 0x00);
    assert(p.cave[MeshGuardJumpAt] == 0xE9 && cave + MeshGuardJumpAt + 5 + At(p.cave + MeshGuardJumpAt + 1) == exit);
    assert(p.cave[MeshGuardJumpAt + 5] == 0xCC && p.cave[MeshGuardCaveBytes - 1] == 0xCC);
    // Out of a relative jump's reach: nothing.
    assert(!PlanMeshGuard(site, exit, site + 0x90000000ull, counter).ok);
}

int main() {
    Signatures();
    PoolKeep();
    PaletteOnce();
    MeshGuard();
    PopcornOnce();
    EffectEnded();
    SelectionWalk();
    ShadowPasses();
    PresentOnce();
    Displacements();
    Branches();
    Accounting();
    DebugNames();
    Filter();
    Levels();
    std::puts("game patch plan: fingerprints, displacements, jumps into a place, the filter's cave and jump, out-of-reach refusal, levels, "
              "the call that is no longer made, the shadows a second pass keeps, the one present a pair and the effect-ended guard passed");
    return 0;
}
