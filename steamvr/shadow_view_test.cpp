// [game_patches] shadow_view: the casters kept for one eye's picture (shadow_view.h).
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "shadow_view.h"

using namespace shadowview;
using cullvolume::BoxKept;

namespace {
struct Rng {
    uint32_t s;
    double Next() { s = s * 1664525u + 1013904223u; return (s >> 8) / double(1u << 24); }   // [0, 1)
    double In(double lo, double hi) { return lo + (hi - lo) * Next(); }
};

struct Axes { double right[3], up[3], back[3]; };
Axes Turned(double yaw, double pitch) {
    const double cy = std::cos(yaw), sy = std::sin(yaw), cp = std::cos(pitch), sp = std::sin(pitch);
    return {{cy, 0, -sy}, {-sy * sp, cp, -cy * sp}, {sy * cp, sp, cy * cp}};
}
// Row vectors, looking along -back: an eye with an infinite far side, reverse Z.
void Eye(const double at[3], const Axes& a, double left, double right, double down, double up, float out[16]) {
    const double* const axis[3] = {a.right, a.up, a.back};
    double v[4][4] = {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 1}};
    for (int j = 0; j < 3; ++j) {
        for (int i = 0; i < 3; ++i) v[i][j] = axis[j][i];
        v[3][j] = -(at[0] * axis[j][0] + at[1] * axis[j][1] + at[2] * axis[j][2]);
    }
    for (int i = 0; i < 4; ++i) {
        out[i * 4 + 0] = float(v[i][0] * 2 / (right - left) + v[i][2] * (right + left) / (right - left));
        out[i * 4 + 1] = float(v[i][1] * 2 / (up - down) + v[i][2] * (up + down) / (up - down));
        out[i * 4 + 2] = float(v[i][3] * 0.1);
        out[i * 4 + 3] = float(-v[i][2]);
    }
}
// A light's view: a box round `at`, `half` to each side, `deep` along the light, z from 0 to 1.
void Light(const double at[3], const Axes& a, double half, double deep, float out[16]) {
    const double* const axis[3] = {a.right, a.up, a.back};
    const double by[3] = {1 / half, 1 / half, 0.5 / deep};
    for (int j = 0; j < 3; ++j) {
        for (int i = 0; i < 3; ++i) out[i * 4 + j] = float(axis[j][i] * by[j]);
        out[12 + j] = float(-(at[0] * axis[j][0] + at[1] * axis[j][1] + at[2] * axis[j][2]) * by[j] + (j == 2 ? 0.5 : 0));
    }
    out[3] = out[7] = out[11] = 0; out[15] = 1;
}
void Clip(const float m[16], const double p[3], double c[4]) {
    for (int j = 0; j < 4; ++j) c[j] = p[0] * m[j] + p[1] * m[4 + j] + p[2] * m[8 + j] + m[12 + j];
}
bool InPicture(const float m[16], const double p[3]) {
    double c[4]; Clip(m, p, c);
    return c[3] > 0 && std::fabs(c[0]) < c[3] && std::fabs(c[1]) < c[3];
}
bool InMap(const float m[16], const double p[3]) {
    double c[4]; Clip(m, p, c);
    return std::fabs(c[0]) < 1 && std::fabs(c[1]) < 1 && c[2] > 0 && c[2] < 1;
}

// Every place in the picture keeps every caster between it and either light; nothing the game left out comes in.
void Casters() {
    Rng rng{20261226};
    int cropped = 0, places = 0, dropped = 0, boxes = 0;
    for (int n = 0; n < 600; ++n) {
        const double hero[3] = {rng.In(-3000, 3000), rng.In(-20, 40), rng.In(-3000, 3000)};
        const double at[3] = {hero[0] + rng.In(-2, 2), hero[1] + rng.In(3, 9), hero[2] + rng.In(-2, 2)};
        const double half = rng.In(35, 90), deep = rng.In(40, 150);
        const Axes sunAxes = Turned(rng.In(-3.1, 3.1), rng.In(0.5, 1.4)), otherAxes = Turned(rng.In(-3.1, 3.1), rng.In(0.8, 1.5));
        float eye[16], sun[16], other[16], crop[16];
        Eye(at, Turned(rng.In(-3.1, 3.1), rng.In(-0.9, 0.9)), -rng.In(0.8, 1.4), rng.In(0.8, 1.4), -rng.In(0.8, 1.4), rng.In(0.7, 1.2), eye);
        if(n%2){
            const double lo[]={-1,-1},hi[]={.71,.78};
            assert(cullvolume::Crop(eye,lo,hi,eye));
        }
        Light(hero, sunAxes, half, deep, sun);
        Light(hero, otherAxes, half * 0.6, deep, other);
        const bool two = n % 3 == 0;
        const double around = 16;
        if (!Crop(sun, two ? other : nullptr, eye, around, crop)) continue;
        ++cropped;
        for (int k = 0; k < 400; ++k) {
            const double p[3] = {hero[0] + rng.In(-half, half), hero[1] + rng.In(-15, 15), hero[2] + rng.In(-half, half)};
            const double size = rng.In(0.05, 6);
            for (int light = 0; light < (two ? 2 : 1); ++light) {
                if (!InPicture(eye, p) || !InMap(light ? other : sun, p)) continue;
                ++places;
                const double along = rng.In(0, deep);   // toward the light
                float lo[3], hi[3];
                double where[3];
                for (int i = 0; i < 3; ++i) {
                    const double c = p[i] + along * (light ? otherAxes : sunAxes).back[i];
                    where[i] = c;
                    lo[i] = float(c - size); hi[i] = float(c + size);
                }
                if (light && !InMap(other, where)) continue;   // outside its map it casts nothing there
                if (BoxKept(sun, lo, hi)) assert(BoxKept(crop, lo, hi));
            }
            const float lo[3] = {float(p[0] - size), float(p[1] - size), float(p[2] - size)}, hi[3] = {float(p[0] + size), float(p[1] + size), float(p[2] + size)};
            const bool game = BoxKept(sun, lo, hi), kept = BoxKept(crop, lo, hi);
            // Kept beyond the game's own only by the width of a rounding: the sides are never outside its own.
            if (kept && !game) {
                double c[4]; Clip(sun, p, c);
                const double reach = 1 + 2 * size / half * 1.8 + 1e-3;
                assert(std::fabs(c[0]) <= reach && std::fabs(c[1]) <= reach);
            }
            boxes += game;
            dropped += game && !kept;
            // Beside the eye everything is kept, behind it too.
            const double near[3] = {at[0] + rng.In(-around, around), at[1] + rng.In(-around, around), at[2] + rng.In(-around, around)};
            const float nlo[3] = {float(near[0] - size), float(near[1] - size), float(near[2] - size)}, nhi[3] = {float(near[0] + size), float(near[1] + size), float(near[2] + size)};
            if (BoxKept(sun, nlo, nhi)) assert(BoxKept(crop, nlo, nhi));
        }
    }
    assert(cropped > 300 && places > 5000 && dropped > boxes / 20);
}

void Refusals() {
    const double at[3] = {0, 5, 0};
    float eye[16], sun[16], out[16] = {9};
    Eye(at, Turned(0.4, -0.1), -1, 1, -1, 1, eye);
    Light(at, Turned(0.2, 0.9), 60, 80, sun);
    assert(Parallel(sun) && !Parallel(eye) && !Parallel(nullptr));
    assert(!Crop(eye, nullptr, eye, 4, out));    // a light with a perspective
    assert(!Crop(sun, eye, eye, 4, out));        // ... the second light
    assert(!Crop(sun, nullptr, sun, 4, out));    // no eye
    assert(!Crop(sun, nullptr, eye, -1, out) && !Crop(sun, nullptr, eye, NAN, out));
    assert(!Crop(sun, nullptr, eye, 500, out));  // everything round the eye wanted: the whole map
    const float zero[16] = {};
    assert(!Crop(zero, nullptr, eye, 4, out) && !Crop(nullptr, nullptr, eye, 4, out) && !Crop(sun, nullptr, zero, 4, out));
    float bad[16];
    std::memcpy(bad, sun, sizeof bad);
    bad[5] = NAN;
    assert(!Crop(bad, nullptr, eye, 4, out));
    assert(out[0] == 9);                         // none of them wrote
    // Along the light the picture is every place of the map there is: nothing to leave out.
    const double high[3] = {0, 400, 0};
    Eye(high, Turned(0, 1.5), -1, 1, -1, 1, eye);
    Light(at, Turned(0, 1.5), 60, 80, sun);
    assert(!Crop(sun, nullptr, eye, 4, out));
}
}  // namespace

int main() {
    Casters();
    Refusals();
    std::puts("shadow view: every caster whose shadow can fall in the picture kept, others left out, and refusals passed");
    return 0;
}
