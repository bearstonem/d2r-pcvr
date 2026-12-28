#pragma once
// [render] sky_memory: which sky pictures are kept on the graphics card (sky_memory.h loads and frees them).
// No game or D3D types: steamvr/sky_plan_test.cpp checks it.
//
// The pictures of an act (day and night, band and cap) are 32 MB, a menu act's panorama 43 MB, the campfire's
// 171 MB. Off, the effect loads all of them, about 530 MB, and they stay.
namespace skyplan {

inline constexpr int None = 0, Keep = -1;   // Keep: whatever is there stays (a loading screen, an area of no known act)

// Which pictures are installed and switched on. Acts 1 to 6, 6 is act 5's snow; the menu's acts 1 to 5.
struct Have {
    bool band[7]{};
    bool front[6]{};
    bool campfire = false;
    bool operator==(const Have&) const = default;
};
struct Place {
    bool sky = true;        // [sky] enabled
    bool menu = false;      // the main menu's act scenes, or the campfire
    bool frontend = false;  // ... the main menu's
    bool world = false;     // in a game, caves too
    int act = 0;            // the area's act 1 to 6, or the menu's 1 to 5; 0 unknown
    bool operator==(const Place&) const = default;
};
// Two places for acts: act 5 and its snow lie side by side, so both are kept there and walking across changes nothing.
struct Plan {
    int a = Keep;       // act 1 to 5
    int b = Keep;       // act 6
    int panos = Keep;   // the menu's and the campfire's panoramas: Keep, None or 1 (all that are installed)
    bool operator==(const Plan&) const = default;
};

inline Plan For(const Place& at, const Have& have) {
    if (!at.sky) return {None, None, None};
    Plan plan;
    if (at.menu) {
        // All of them, so that going through the menu's acts loads nothing. An act without a panorama has its band.
        plan.panos = 1;
        plan.b = None;
        const int act = !at.frontend ? 5 : at.act >= 1 && at.act <= 5 ? at.act : 1;
        const bool panorama = at.frontend ? have.front[act] : have.campfire;
        if (!panorama) plan.a = act;
        else if (at.frontend && !have.front[1]) plan.a = 1;
    } else if (at.world) {
        plan.panos = None;
        if (at.act >= 1 && at.act <= 6) {
            plan.a = at.act == 6 ? 5 : at.act;
            plan.b = at.act >= 5 ? 6 : None;
        }
    }
    if (plan.a > 0 && !have.band[plan.a]) plan.a = None;
    if (plan.b > 0 && !have.band[plan.b]) plan.b = None;
    return plan;
}

// The act whose pictures are drawn where act `want` is due, with a and b loaded (0 none): its own, else the one still
// there until its own are ready, else 0 (the shader draws the sky itself). failed: its pictures could not be loaded.
inline int Shown(int want, int a, int b, bool failed) {
    if (want == a || want == b) return want;
    return failed ? None : a ? a : b;
}

}  // namespace skyplan
