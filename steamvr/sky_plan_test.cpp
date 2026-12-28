// [render] sky_memory: which sky pictures are kept where (vr/sky_plan.h).
#include "../vr/sky_plan.h"
#include <cassert>
#include <initializer_list>
using namespace skyplan;

int main() {
    Have all;
    for (int a = 1; a <= 6; ++a) all.band[a] = true;
    for (int a = 2; a <= 5; ++a) all.front[a] = true;   // as installed: the menu's act 1 has no panorama
    all.campfire = true;
    const auto world = [](int act) { Place p; p.world = true; p.act = act; return p; };
    const auto menu = [](int act) { Place p; p.menu = p.frontend = true; p.act = act; return p; };
    Place campfire;
    campfire.menu = true;

    // In a game: the act's own, no panorama. Act 5 and its snow together, whichever one stands in.
    for (int act = 1; act <= 4; ++act) assert((For(world(act), all) == Plan{act, None, None}));
    assert((For(world(5), all) == Plan{5, 6, None}) && For(world(6), all) == For(world(5), all));
    // An area of no known act keeps the act's pictures; between areas everything stays.
    assert((For(world(0), all) == Plan{Keep, Keep, None}));
    assert((For(Place{}, all) == Plan{Keep, Keep, Keep}));
    // The menu: every panorama, and act 1's band, the same at each act, so that no act there waits for a picture.
    for (int act = 0; act <= 5; ++act) assert((For(menu(act), all) == Plan{1, None, 1}));
    assert((For(campfire, all) == Plan{Keep, None, 1}));
    // Without its panorama a scene has the band of its act, the campfire act 5's.
    Have bare = all;
    bare.front[3] = false;
    bare.campfire = false;
    assert(For(menu(3), bare).a == 3 && For(menu(4), bare).a == 1 && For(campfire, bare).a == 5);
    // An act without pictures: nothing to load.
    Have less = all;
    less.band[2] = less.band[6] = false;
    assert((For(world(2), less) == Plan{None, None, None}) && (For(world(6), less) == Plan{5, None, None}));
    // No sky at all: nothing kept, wherever.
    for (Place p : {world(3), menu(2), campfire, Place{}}) {
        p.sky = false;
        assert((For(p, all) == Plan{None, None, None}));
    }

    // Its own when loaded, the last act's until then, the drawn sky when there is none or its own cannot be read.
    assert(Shown(2, 2, 0, false) == 2 && Shown(6, 5, 6, false) == 6 && Shown(5, 5, 6, false) == 5);
    assert(Shown(2, 1, 0, false) == 1 && Shown(6, 5, 0, false) == 5 && Shown(1, 0, 6, false) == 6);
    assert(Shown(2, 0, 0, false) == 0 && Shown(2, 1, 0, true) == 0);
    return 0;
}
