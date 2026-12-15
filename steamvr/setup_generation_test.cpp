#include "setup_generation.h"
#include <cassert>
#include <cstdio>
using namespace framevr::setupgen;

int main() {
    static_assert(Current >= 1);
    assert(Recorded("", false) == -1);   // no record: Setup never ran here
    assert(Recorded("{\n  \"game\": \"C:\\\\Games\\\\D2R\",\n  \"snapshots\": []\n}\n", true) == 0);   // before generations
    assert(Recorded("{\n  \"game\": \"x\",\n  \"setup_generation\": 1\n}\n", true) == 1);
    assert(Recorded("{\"setup_generation\":12,\"store\":\"steam\"}", true) == 12);
    assert(Recorded("{\"setup_generation\": \"x\"}", true) == 0);   // not a number: treated as older
    assert(Recorded("{\"setup_generation\": 1", true) == 1);
    std::puts("setup generation: ok");
    return 0;
}
