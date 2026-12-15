#pragma once
#include "atlas_dirty.h"
#include "latest_worker.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <vector>

// Arcane Decay: Low Mana Visual Warning.
// A subtle, gothic, spectral visual warning that progressively appears around the
// edges of the player's vision when their mana falls below a configurable percentage.
//
// Purely visual: does not modify game mechanics, original game tables, mana
// calculations, spell behavior, or character attributes.
namespace framevr::arcane {

constexpr int Size = 512;
constexpr float DefaultThreshold = 50.0f; // percent (5..90)
constexpr float DefaultIntensity = 1.0f;  // 0..1 (from 0..100 percent)
constexpr float DefaultHysteresis = 3.0f; // percentage points
constexpr float FadeInRate = 2.5f;        // per second
constexpr float FadeOutRate = 1.5f;       // per second

struct Config {
    bool enabled = true;
    float threshold = DefaultThreshold;
    float intensity = DefaultIntensity;
    float hysteresis = DefaultHysteresis;
    bool fadeAnimation = true;
    float fadeInRate = FadeInRate;
    float fadeOutRate = FadeOutRate;
};

struct Input {
    double time = 0.0;
    uint64_t session = 0;
    float mana = 0.0f;
    float maxMana = 0.0f;
    bool vitalsKnown = false;
    Config config{};
};

struct Output {
    float manaPercent = 100.0f;
    float depletion = 0.0f;
    float intensity = 0.0f;
    float pulse = 0.0f;
    bool active = false;
    bool visible = false;
};

// Computes normalized depletion given mana percentage and threshold:
// depletion = clamp((threshold - manaPercent) / threshold, 0.0f, 1.0f)
inline float CalculateDepletion(float manaPercent, float threshold) {
    if (!std::isfinite(manaPercent) || !std::isfinite(threshold) || threshold <= 0.0f) {
        return 0.0f;
    }
    return std::clamp((threshold - manaPercent) / threshold, 0.0f, 1.0f);
}

// Arcane Decay Controller: manages activation state, hysteresis, and smoothed intensity.
class Controller {
    bool active_ = false;
    float manaPercent_ = 100.0f;
    float depletion_ = 0.0f;
    float targetIntensity_ = 0.0f;
    float currentIntensity_ = 0.0f;
    double lastTime_ = 0.0;
    uint64_t session_ = 0;

public:
    void Reset() {
        active_ = false;
        manaPercent_ = 100.0f;
        depletion_ = 0.0f;
        targetIntensity_ = 0.0f;
        currentIntensity_ = 0.0f;
        lastTime_ = 0.0;
        session_ = 0;
    }

    Output Step(const Input& in) {
        Output out;
        if (in.session != session_) {
            Reset();
            session_ = in.session;
        }

        const double dtRaw = (lastTime_ > 0.0 && in.time >= lastTime_) ? (in.time - lastTime_) : 0.0;
        const float dt = (dtRaw > 0.0 && dtRaw <= 0.5) ? static_cast<float>(dtRaw) : 0.0f;
        lastTime_ = in.time;

        const auto& cfg = in.config;

        // Mana data validation: safe handling for zero maximum mana, negative or non-finite values
        const bool validMana = in.vitalsKnown &&
                               std::isfinite(in.mana) &&
                               std::isfinite(in.maxMana) &&
                               in.maxMana > 0.0f &&
                               in.mana >= 0.0f;

        if (!cfg.enabled || cfg.intensity <= 0.0f || !validMana) {
            targetIntensity_ = 0.0f;
            depletion_ = 0.0f;
            active_ = false;
            if (validMana) {
                const float clamped = std::clamp(in.mana, 0.0f, in.maxMana);
                manaPercent_ = 100.0f * (clamped / in.maxMana);
            } else {
                manaPercent_ = 100.0f;
            }
        } else {
            const float clampedMana = std::clamp(in.mana, 0.0f, in.maxMana);
            manaPercent_ = 100.0f * (clampedMana / in.maxMana);

            // Hysteresis logic:
            // - Activate when mana falls strictly below threshold
            // - Deactivate when mana rises to or above threshold + hysteresis
            constexpr float Epsilon = 1e-4f;
            if (manaPercent_ < cfg.threshold) {
                active_ = true;
            } else if (manaPercent_ >= (cfg.threshold + cfg.hysteresis - Epsilon)) {
                active_ = false;
            }

            if (active_) {
                depletion_ = CalculateDepletion(manaPercent_, cfg.threshold);
                const float scale = std::clamp(cfg.intensity, 0.0f, 1.0f);
                targetIntensity_ = depletion_ * scale;
            } else {
                depletion_ = 0.0f;
                targetIntensity_ = 0.0f;
            }
        }

        // Transitions: delta-time-based exponential smoothing
        if (!cfg.enabled) {
            // Disabling immediately targets zero intensity
            currentIntensity_ = 0.0f;
        } else if (!cfg.fadeAnimation || dt <= 0.0f) {
            currentIntensity_ = targetIntensity_;
        } else {
            const float rate = (targetIntensity_ > currentIntensity_) ? cfg.fadeInRate : cfg.fadeOutRate;
            currentIntensity_ += (targetIntensity_ - currentIntensity_) * (1.0f - std::exp(-rate * dt));
            if (std::fabs(currentIntensity_ - targetIntensity_) < 0.001f) {
                currentIntensity_ = targetIntensity_;
            }
        }
        currentIntensity_ = std::clamp(currentIntensity_, 0.0f, 1.0f);

        // Atmospheric pulse: subtle, slow sinusoidal modulation (~0.6 Hz)
        constexpr double PulseFrequency = 0.60; // Hz
        const double phase = in.time * (2.0 * 3.14159265358979323846 * PulseFrequency);
        const float pulseVal = static_cast<float>(0.5 + 0.5 * std::sin(phase));

        out.manaPercent = manaPercent_;
        out.depletion = depletion_;
        out.intensity = currentIntensity_;
        out.pulse = pulseVal;
        out.active = active_;
        out.visible = (currentIntensity_ > 0.004f);

        return out;
    }
};

// Per-pixel geometry of the overlay, built once: everything in Compose that
// depends only on the pixel, never on time, intensity or depletion. Pixels in
// the clear centre (r <= 0.32) are left out. The time-dependent angles are
// split with the sum formulas (sin(a+b) = sin a cos b + cos a sin b), so a
// repaint needs no sqrt, atan2, sin, cos or pow per pixel: the same picture,
// at the same size and rate, for a fraction of the CPU.
struct Geometry {
    // One array per field: the repaint loop streams them and vectorizes.
    std::vector<uint32_t> index;                 // y * Size + x
    std::vector<float> vigCurve, mistBand, filBand;
    std::vector<float> s3, c3;    // sin/cos(3 theta)
    std::vector<float> s5, c5;    // sin/cos(5 theta + 3 r)
    std::vector<float> s6, c6;    // sin/cos(6 theta)
    std::vector<float> s10, c10;  // sin/cos(10 theta + 4 r)
    Geometry() {
        for (int y = 0; y < Size; ++y) {
            const float v = ((y + 0.5f) / static_cast<float>(Size) * 2.0f - 1.0f);
            for (int x = 0; x < Size; ++x) {
                const float u = ((x + 0.5f) / static_cast<float>(Size) * 2.0f - 1.0f);
                // Elliptical radius matching the visor aspect ratio: keeps the central viewing area unobstructed
                const float r = std::sqrt(u * u * 0.85f + v * v);
                if (r <= 0.32f) continue; // Clear central viewing area (crosshair / character target)
                const float theta = std::atan2(v, u * 0.92f);
                index.push_back(static_cast<uint32_t>(y * Size + x));
                // Layer 1: starts at r = 0.32, reaches full at r = 0.72
                const float vigT = std::clamp((r - 0.32f) / 0.40f, 0.0f, 1.0f);
                vigCurve.push_back(vigT * vigT * (3.0f - 2.0f * vigT));
                // Layer 2: starts at r = 0.36, reaches full at r = 0.72
                mistBand.push_back(std::clamp((r - 0.36f) / 0.36f, 0.0f, 1.0f));
                // Layer 3: starts at r = 0.42, reaches full at r = 0.72
                filBand.push_back(std::clamp((r - 0.42f) / 0.32f, 0.0f, 1.0f));
                s3.push_back(std::sin(theta * 3.0f));   c3.push_back(std::cos(theta * 3.0f));
                s5.push_back(std::sin(theta * 5.0f + r * 3.0f));   c5.push_back(std::cos(theta * 5.0f + r * 3.0f));
                s6.push_back(std::sin(theta * 6.0f));   c6.push_back(std::cos(theta * 6.0f));
                s10.push_back(std::sin(theta * 10.0f + r * 4.0f)); c10.push_back(std::cos(theta * 10.0f + r * 4.0f));
            }
        }
    }
    static const Geometry& Get() {
        static const Geometry geometry; // built on first use (the painter's thread), thread-safe
        return geometry;
    }
};

// Generates 512x512 straight-RGBA overlay image containing the 4 visual layers:
// 1. Spectral Vignette (deep midnight sapphire blue)
// 2. Arcane Mist (translucent blue/cyan drift)
// 3. Spectral Filaments (thin glowing strands)
// 4. Arcane Pulse (subtle atmospheric pulse that deepens with depletion)
inline std::vector<uint8_t> Compose(float intensity, float depletion, double time) {
    std::vector<uint8_t> rgba(static_cast<size_t>(Size) * Size * 4, 0);
    if (!std::isfinite(intensity) || !std::isfinite(depletion) || intensity <= 0.004f) {
        return rgba;
    }

    intensity = std::clamp(intensity, 0.0f, 1.0f);
    depletion = std::clamp(depletion, 0.0f, 1.0f);

    // Subtle atmospheric pulse factor: at critically low mana, breathing amplitude increases
    constexpr double PulseFreq = 0.60;
    const float pulseCycle = static_cast<float>(0.5 + 0.5 * std::sin(time * (2.0 * 3.14159265358979323846 * PulseFreq)));
    const float pulseMod = 1.0f + 0.25f * depletion * pulseCycle;

    // Wrap time to avoid floating point precision degradation over long uptime
    const float t = static_cast<float>(std::fmod(time, 3600.0));

    // The time terms of the four drifting angles, once per repaint.
    const float a = t * 0.40f, b = t * 0.25f, c = t * 0.20f, e = t * 0.15f;
    const float sa = std::sin(a), ca = std::cos(a);
    const float sb = std::sin(b), cb = std::cos(b);
    const float sc = std::sin(c), cc = std::cos(c);
    const float se = std::sin(e), ce = std::cos(e);

    const float a1 = 0.70f * intensity;
    const float a2 = 0.55f * intensity * pulseMod;
    const float a3 = 0.50f * intensity * (1.0f + 0.30f * depletion * pulseCycle);

    const auto& g = Geometry::Get();
    const size_t count = g.index.size();
    for (size_t i = 0; i < count; ++i) {
        // Layer 1: Spectral Vignette (deep midnight sapphire blue)
        const float alpha1 = a1 * g.vigCurve[i];

        // Layer 2: Arcane Mist (translucent blue/cyan drift around peripheral rim)
        const float drift1 = g.s3[i] * ca + g.c3[i] * sa;  // sin(3 theta + 0.40 t)
        const float drift2 = g.c5[i] * cb + g.s5[i] * sb;  // cos(5 theta - 0.25 t + 3 r)
        const float mistNoise = 0.5f + 0.28f * drift1 + 0.22f * drift2;
        const float alpha2 = a2 * g.mistBand[i] * mistNoise;

        // Layer 3: Spectral Filaments (occasional glowing strands within mist)
        const float strandOsc = (g.s6[i] * cc + g.c6[i] * sc) *   // sin(6 theta + 0.20 t)
                                (g.c10[i] * ce + g.s10[i] * se);  // cos(10 theta - 0.15 t + 4 r)
        float strand = strandOsc > 0.0f ? strandOsc : 0.0f;
        strand *= strand;
        const float alpha3 = a3 * g.filBand[i] * (strand * strand); // pow(strand, 4)

        // Layer 4: Combine layers into straight RGBA with Gothic Diablo I/II tones
        const float sum = alpha1 + alpha2 + alpha3;
        const float totalAlpha = std::min(std::max(sum, 0.0f), 0.92f);
        const bool shown = totalAlpha > 0.004f;

        // Weighted color blend between:
        // Vignette: deep spectral sapphire (16, 48, 105)
        // Mist:     arcane cyan drift (35, 130, 205)
        // Filament: bright spectral filament (95, 200, 255)
        // Every term is non-negative and at most 255, so +0.5 and truncation
        // round exactly as std::lround did.
        const float inv = 1.0f / std::max(0.001f, sum);
        const float cr = (16.0f * alpha1 + 35.0f * alpha2 + 95.0f * alpha3) * inv;
        const float cg = (48.0f * alpha1 + 130.0f * alpha2 + 200.0f * alpha3) * inv;
        const float cbl = (105.0f * alpha1 + 205.0f * alpha2 + 255.0f * alpha3) * inv;

        auto* p = &rgba[static_cast<size_t>(g.index[i]) * 4];
        p[0] = shown ? static_cast<uint8_t>(std::min(cr + 0.5f, 255.0f)) : 0;
        p[1] = shown ? static_cast<uint8_t>(std::min(cg + 0.5f, 255.0f)) : 0;
        p[2] = shown ? static_cast<uint8_t>(std::min(cbl + 0.5f, 255.0f)) : 0;
        p[3] = shown ? static_cast<uint8_t>(std::min(255.0f * totalAlpha + 0.5f, 255.0f)) : 0;
    }
    return rgba;
}

// Generates repaint key: only triggers a worker repaint when intensity, depletion,
// or procedural animation phase has visibly changed.
inline uint64_t PaintKey(float intensity, float depletion, double time) {
    if (!std::isfinite(intensity) || !std::isfinite(depletion) || intensity <= 0.004f) {
        return 0;
    }
    const uint64_t iKey = static_cast<uint64_t>(std::lround(std::clamp(intensity, 0.0f, 1.0f) * 128.0f));
    const uint64_t dKey = static_cast<uint64_t>(std::lround(std::clamp(depletion, 0.0f, 1.0f) * 64.0f));
    // Time quantized to ~25 Hz for smooth, efficient procedural animation
    const uint64_t tKey = static_cast<uint64_t>(std::lround(time * 25.0));
    return (iKey << 40) | (dKey << 32) | (tKey & 0xFFFFFFFFull) | 1ull;
}

struct PaintJob {
    float intensity = 0.0f;
    float depletion = 0.0f;
    double time = 0.0;
};

struct PaintImage {
    uint64_t key = 0;
    std::vector<uint8_t> pixels;
    atlasdirty::Change change;   // filled by the transport's painter (atlas_dirty.h)
};
inline PaintImage Paint(const PaintJob& job) {
    return PaintImage{PaintKey(job.intensity, job.depletion, job.time),
                      Compose(job.intensity, job.depletion, job.time)};
}

// Arcane Decay Painter: runs Compose() asynchronously on a background worker thread.
// Ensures in-flight requests finish before scheduling new ones, preventing worker starvation.
class Painter {
    LatestWorker<PaintJob, PaintImage> worker;
    uint64_t request = 0;

public:
    using Work = std::function<PaintImage(const PaintJob&)>;
    explicit Painter(Work work = Paint) : worker(std::move(work)) {}

    bool Start() { return worker.Start(); }
    bool Busy() const { return request != 0; }
    bool Submit(PaintJob job) {
        if (request) return false;
        request = worker.Submit(std::move(job));
        return request != 0;
    }
    bool Take(PaintImage& image) {
        if (!request || !worker.Take(request, image)) return false;
        request = 0;
        return true;
    }
    void Discard() { request = 0; }
    void Stop() { worker.Stop(); Discard(); }
};

} // namespace framevr::arcane

