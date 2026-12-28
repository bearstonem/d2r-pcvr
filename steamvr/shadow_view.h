#pragma once
// [game_patches] shadow_view: only the shadow casters whose shadow can fall in the picture (vr/game_patches.cpp,
// steamvr/PERFORMANCE.md "shadow_view"). Pure arithmetic, tested in shadow_view_test.cpp.
//
// The game keeps every caster inside the sun's shadow map, all round the hero, also behind you. A caster and the
// place its shadow falls on have the same x and y in the sun's view: they differ only along the light. So a caster
// can matter only if its x and y are among those of something in the picture. Crop finds the rectangle of the map
// that holds all such places and gives back the sun's cull matrix with its x and y sides moved in to it. The map
// itself, its fit and the shading are untouched, and the rectangle never reaches past the game's own.
//
// Matrices as in cull_volume.h: row-major, row vectors (clip = p * M), a box kept by the test there (BoxKept).
#include "cull_volume.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <initializer_list>

namespace shadowview {

struct Rect { double lo[2] = {1, 1}, hi[2] = {-1, -1}; };   // in clip x, y; empty until something is added

inline constexpr double Margin = 0.04;      // each side of the rectangle, in clip units (the map is 2 wide): soft shadow edges
inline constexpr double SideMargin = 0.05;  // the picture's sides taken wider by this share
inline constexpr double Depth = 1.25;       // things in the picture are looked for this far along the light (the map's own reach is 1)
inline constexpr double Worth = 0.9;        // a rectangle larger than this share of the map is not worth another matrix

namespace detail {
using Point = std::array<double, 4>;
inline void Add(Rect& r, double x, double y) {
    r.lo[0] = std::fmin(r.lo[0], x); r.hi[0] = std::fmax(r.hi[0], x);
    r.lo[1] = std::fmin(r.lo[1], y); r.hi[1] = std::fmax(r.hi[1], y);
}
inline bool Holds(const Rect& r) { return r.lo[0] <= r.hi[0] && r.lo[1] <= r.hi[1]; }
inline Point Times(const Point& p, const double m[16]) {
    Point q{};
    for (int j = 0; j < 4; ++j) q[j] = p[0] * m[j] + p[1] * m[4 + j] + p[2] * m[8 + j] + p[3] * m[12 + j];
    return q;
}
// How far a point of the eye's clip space is inside side `k` of the picture (negative: outside).
inline double Inside(const Point& eye, int k) {
    const double v = eye[k / 2], w = eye[3] * (1.0 + SideMargin);
    return k % 2 ? w - v : w + v;
}
}  // namespace detail

// A sun's view: x, y and z do not depend on a perspective divide. Anything else is left to the game.
inline bool Parallel(const float m[16]) {
    if (!m) return false;
    for (int i = 0; i < 16; ++i) if (!std::isfinite(m[i])) return false;
    return std::fabs(m[3]) < 1e-6 && std::fabs(m[7]) < 1e-6 && std::fabs(m[11]) < 1e-6 && std::fabs(m[15] - 1.0f) < 1e-4;
}

// The rectangle of `sun`'s map that holds everything in the picture of `eye`, cut to the map: the corners of the
// solid the map's box and the picture's pyramid have in common. False when that could not be worked out or is empty.
inline bool Seen(const float sun[16], const float eye[16], Rect& out) {
    using namespace detail;
    const cullvolume::Pyramid pyramid = cullvolume::Decompose(eye);
    double toEye[16];   // from the sun's clip space to the eye's
    if (!pyramid.ok || !Parallel(sun) || !cullvolume::Relation(sun, eye, toEye)) return false;
    Rect r;
    constexpr size_t Most = 12;   // a face's four corners, one more at most for each of the four sides
    for (int face = 0; face < 6; ++face) {
        const int axis = face / 2, a = (axis + 1) % 3, b = (axis + 2) % 3;
        const double size[3] = {1, 1, Depth};
        std::array<Point, Most> poly{}, next{};
        size_t n = 4;
        for (int c = 0; c < 4; ++c) {   // round the face
            poly[c][axis] = face % 2 ? size[axis] : -size[axis];
            poly[c][a] = c == 1 || c == 2 ? size[a] : -size[a];
            poly[c][b] = c >= 2 ? size[b] : -size[b];
            poly[c][3] = 1;
        }
        for (int side = 0; side < 4 && n; ++side) {
            size_t kept = 0;
            for (size_t i = 0; i < n; ++i) {
                const Point &p = poly[i], &q = poly[(i + 1) % n];
                const double dp = Inside(Times(p, toEye), side), dq = Inside(Times(q, toEye), side);
                if (!std::isfinite(dp) || !std::isfinite(dq) || kept + 2 > Most) return false;
                if (dp >= 0) next[kept++] = p;
                if ((dp >= 0) != (dq >= 0)) {
                    const double t = dp / (dp - dq);
                    for (int j = 0; j < 4; ++j) next[kept][j] = p[j] + t * (q[j] - p[j]);
                    ++kept;
                }
            }
            poly = next;
            n = kept;
        }
        for (size_t i = 0; i < n; ++i) Add(r, poly[i][0], poly[i][1]);
    }
    double s[16];
    for (int i = 0; i < 16; ++i) s[i] = sun[i];
    const Point apex = Times({pyramid.apex[0], pyramid.apex[1], pyramid.apex[2], 1}, s);   // the one corner that can be inside the box
    if (std::fabs(apex[0]) <= 1 && std::fabs(apex[1]) <= 1 && std::fabs(apex[2]) <= Depth) Add(r, apex[0], apex[1]);
    if (!Holds(r)) return false;
    out = r;
    return true;
}

// Adds to `r` where the corners of a box of `from`'s clip space (its x and y `part`, all of its depth) lie in `sun`'s.
inline bool Through(const float from[16], const Rect& part, const float sun[16], Rect& r) {
    double m[16];
    if (!Parallel(from) || !cullvolume::Relation(from, sun, m)) return false;
    for (int c = 0; c < 8; ++c) {
        const detail::Point p = detail::Times({c & 1 ? part.hi[0] : part.lo[0], c & 2 ? part.hi[1] : part.lo[1], c & 4 ? Depth : -Depth, 1}, m);
        if (!std::isfinite(p[0]) || !std::isfinite(p[1])) return false;
        detail::Add(r, p[0], p[1]);
    }
    return true;
}

// The sun's cull matrix with its sides moved in, or false (out untouched): then the game's own is used.
//   sun:    the sun's cull matrix.
//   other:  the second light's (the "negative" one), null when it is off. Its casters are taken from the same cull,
//           so what it needs is kept as well.
//   eye:    this pass's own cull matrix.
//   around: everything within this many units of the eye is kept, in the picture or not.
//   used:   where the rectangle goes, if wanted (untouched when false).
//   also:   another eye's matrix whose picture the rectangle has to hold too, or null.
//   pad:    each side wider by this much more.
inline bool Crop(const float sun[16], const float* other, const float eye[16], double around, float out[16],
                 Rect* used = nullptr, const float* also = nullptr, double pad = 0) {
    if (!sun || !eye || !out || !(around >= 0) || !(pad >= 0)) return false;
    Rect r;
    for (const float* picture : {eye, also}) {
        if (!picture) continue;
        Rect part;
        if (!Seen(sun, picture, part)) return false;
        detail::Add(r, part.lo[0], part.lo[1]);
        detail::Add(r, part.hi[0], part.hi[1]);
        if (other && (!Seen(other, picture, part) || !Through(other, part, sun, r))) return false;
    }
    const cullvolume::Pyramid pyramid = cullvolume::Decompose(eye);
    for (int c = 0; c < 8; ++c) {
        double p[3];
        for (int i = 0; i < 3; ++i) p[i] = pyramid.apex[i] + (c >> i & 1 ? around : -around);
        double at[2];
        for (int k = 0; k < 2; ++k) at[k] = p[0] * sun[k] + p[1] * sun[4 + k] + p[2] * sun[8 + k] + sun[12 + k];
        if (!std::isfinite(at[0]) || !std::isfinite(at[1])) return false;
        detail::Add(r, at[0], at[1]);
    }
    double share = 1;
    for (int k = 0; k < 2; ++k) {
        r.lo[k] = std::fmax(-1.0, r.lo[k] - Margin - pad);
        r.hi[k] = std::fmin(1.0, r.hi[k] + Margin + pad);
        if (!(r.hi[k] - r.lo[k] > 1e-3)) return false;
        share *= 0.5 * (r.hi[k] - r.lo[k]);
    }
    if (share > Worth) return false;
    float m[16];
    for (int i = 0; i < 4; ++i) {
        for (int j = 0; j < 4; ++j) m[i * 4 + j] = sun[i * 4 + j];
        for (int k = 0; k < 2; ++k) {   // x' = (2 x - (hi + lo) w) / (hi - lo)
            m[i * 4 + k] = float((2.0 * sun[i * 4 + k] - (r.hi[k] + r.lo[k]) * sun[i * 4 + 3]) / (r.hi[k] - r.lo[k]));
            if (!std::isfinite(m[i * 4 + k])) return false;
        }
    }
    std::copy(m, m + 16, out);
    if (used) *used = r;
    return true;
}

// The rectangle of a map drawn with every caster the game has for it.
inline constexpr Rect Whole{{-1, -1}, {1, 1}};
// A map drawn for `drawn` has every caster that `need` asks for. An empty rectangle holds nothing and is held by none.
inline bool Covers(const Rect& drawn, const Rect& need) {
    return detail::Holds(drawn) && detail::Holds(need) && drawn.lo[0] <= need.lo[0] && drawn.lo[1] <= need.lo[1] &&
           drawn.hi[0] >= need.hi[0] && drawn.hi[1] >= need.hi[1];
}

// How far the light's view has moved: the most any corner of what `before` sees lies elsewhere in `now`, in clip
// units (the map is 2 wide). Infinite when that cannot be told.
inline double Moved(const float before[16], const float now[16]) {
    double m[16];
    if (!Parallel(before) || !Parallel(now) || !cullvolume::Relation(before, now, m)) return INFINITY;
    double most = 0;
    for (int c = 0; c < 8; ++c) {
        const detail::Point at = {c & 1 ? 1.0 : -1.0, c & 2 ? 1.0 : -1.0, c & 4 ? 1.0 : 0.0, 1};
        const detail::Point p = detail::Times(at, m);
        for (int k = 0; k < 3; ++k) most = std::fmax(most, std::isfinite(p[k]) ? std::fabs(p[k] - at[k]) : INFINITY);
    }
    return most;
}

}  // namespace shadowview
