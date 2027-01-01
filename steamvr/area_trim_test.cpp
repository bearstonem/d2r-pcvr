// [render] area_unload: when the game is told a lower graphics memory limit, and which (vr/area_trim.h).
#include "../vr/area_trim.h"
#include <cassert>
using namespace areatrim;

int main() {
    constexpr uint64_t GB = 1024 * MB;
    // Full from four fifths of the limit; over it too, as a 4 GB card is.
    assert(!Full(2 * GB, 3 * GB) && Full(5 * GB / 2, 3 * GB) && Full(9 * GB / 2, 3 * GB) && !Full(GB, 0));
    // A quarter less than what is in use, or than the limit when more is in use; never below the least, never above the real one.
    assert(Told(4 * GB, 8 * GB) == 3 * GB && Told(5 * GB, 4 * GB) == 3 * GB);
    assert(Told(GB, 3 * GB / 2) == LeastBudget && Told(GB, GB) == 0 && Told(GB / 2, GB / 2) == 0);

    // Nothing before an area changed.
    Plan plan;
    assert(!plan.Due(1000000) && plan.Next(1000000, 4 * GB, 3 * GB) == Step::None);

    // A full card: the new area settles, the lower limit, the real one, the last look, then rest.
    uint64_t t = 5000;
    assert(!plan.Changed(t) && !plan.Due(t + SettleMs - 1));
    assert(plan.Next(t + SettleMs - 1, 4 * GB, 3 * GB) == Step::None);
    assert(plan.Next(t += SettleMs, 4 * GB, 3 * GB) == Step::Lower);
    assert(!plan.Due(t + HoldMs - 1) && plan.Next(t += HoldMs, 3 * GB, 3 * GB) == Step::Lift);
    assert(!plan.Due(t + AfterMs - 1) && plan.Next(t += AfterMs, 3 * GB, 3 * GB) == Step::After);
    assert(!plan.Due(t + 1000000));

    // A card with room: said once, nothing told.
    plan.Changed(t);
    assert(plan.Next(t += SettleMs, 2 * GB, 8 * GB) == Step::Room && !plan.Due(t + 1000000));
    // So does one whose limit is at the least already.
    plan.Changed(t);
    assert(plan.Next(t += SettleMs, GB, GB) == Step::Room);

    // Another area while the last one settles waits anew; during the lower limit it is lifted first.
    plan.Changed(t);
    assert(!plan.Changed(t + 2000) && !plan.Due(t + SettleMs));
    assert(plan.Next(t += 2000 + SettleMs, 4 * GB, 3 * GB) == Step::Lower);
    assert(plan.Changed(t + 1000) && !plan.Due(t + 1000 + SettleMs - 1));
    // Switched off: rest.
    plan.Stop();
    assert(!plan.Due(t + 1000000));
    return 0;
}
