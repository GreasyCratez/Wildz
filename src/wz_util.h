// wz_util.h - small shared tools: random, sine table, filters, note snapping.
// SPDX-License-Identifier: MIT
// Copyright (c) 2026 GreasyCratez
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace wz {

constexpr float kPi = 3.14159265358979f, kTau = 6.28318530717959f;
constexpr int TICK = 32;                       // control rate: everything slow moves once per TICK samples

inline float clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
inline float lerp(float a, float b, float t) { return a + (b - a) * t; }
inline float flush(float x) { return std::fabs(x) < 1e-15f || !(std::fabs(x) < 1e8f) ? 0.0f : x; }

struct Rng {                                   // xorshift32: no period you could ever hear
    uint32_t s = 0x6d2b79f5u;
    void seed(uint32_t v) { s = v ? v : 1u; next(); next(); }
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float uni() { return float(next() >> 8) * (1.0f / 16777216.0f); }               // 0..1
    float bi() { return uni() * 2.0f - 1.0f; }
    float range(float a, float b) { return a + (b - a) * uni(); }
    float expo(float mean) { return -mean * std::log(1.0f - uni() * 0.999f); }     // gaps between random events
    int pick(int n) { return int(next() % uint32_t(n)); }
};

struct SineTable {
    float t[4097];
    SineTable() { for (int i = 0; i <= 4096; i++) t[i] = std::sin(kTau * float(i) / 4096.0f); }
    float operator()(float phase) const {      // phase 0..1
        const float x = phase * 4096.0f; const int i = int(x); const float f = x - float(i);
        return t[i & 4095] + f * (t[(i & 4095) + 1] - t[i & 4095]);
    }
};
inline const SineTable& sine() { static const SineTable s; return s; }

struct Svf {                                   // zero-delay state variable filter (Zavalishin form)
    float g = 0.1f, k = 1.0f, a1 = 0.9f, ic1 = 0, ic2 = 0, hz = -1, qq = -1;
    void set(float freq, float q, float fs) {
        freq = clampf(freq, 10.0f, 0.45f * fs);
        if (std::fabs(freq - hz) < hz * 0.003f && q == qq) return;
        hz = freq; qq = q;
        const float x = kPi * freq / fs, x2 = x * x;
        g = x < 1.0f ? x * (1.0f - x2 * (0.0666667f)) / (1.0f - x2 * 0.4f) : std::tan(std::min(x, 1.45f));
        k = 1.0f / std::max(0.3f, q);
        a1 = 1.0f / (1.0f + g * (g + k));
    }
    void clear() { ic1 = ic2 = 0; }
    void run(float in, float& lp, float& bp, float& hp) {
        const float v1 = a1 * (ic1 + g * (in - ic2)), v2 = ic2 + g * v1;
        ic1 = 2.0f * v1 - ic1; ic2 = 2.0f * v2 - ic2;
        lp = v2; bp = v1; hp = in - k * v1 - v2;
    }
    float low(float in) { float l, b, h; run(in, l, b, h); return l; }
    float band(float in) { float l, b, h; run(in, l, b, h); return b * k; }        // unity at the centre
    float high(float in) { float l, b, h; run(in, l, b, h); return h; }
    void tidy() { ic1 = flush(ic1); ic2 = flush(ic2); }
};

struct Walk {                                  // a smooth random wander between 0 and 1, advanced at control rate
    float v = 0.5f, target = 0.5f, left = 0;
    float step(Rng& r, float dt, float lo, float hi, float glide) {
        if ((left -= dt) <= 0) { left = r.range(lo, hi); target = r.uni(); }
        v += (target - v) * std::min(1.0f, dt / glide);
        return v;
    }
};

// ---- the notes ------------------------------------------------------------------------------------------------------
inline int scaleMask(int key, int scale) {
    static const int m[6] = { 0x295, 0x4A9, 0xAB5, 0x5AD, 0x6AD, 0xAD5 };   // maj pent, min pent, major, minor, dorian, lydian
    const int s = m[std::min(5, std::max(0, scale))];
    return ((s << key) | (s >> (12 - key))) & 0xFFF;
}
inline float noteHz(float note) { return 440.0f * std::exp2((note - 69.0f) / 12.0f); }
// the frequency in `mask` (bits = pitch classes) closest to hz; then `amount` of the way there, in pitch
inline float snapHz(float hz, int mask, float amount) {
    if (amount <= 0.0f || !(mask & 0xFFF) || !(hz > 1.0f)) return hz;
    const float m = 69.0f + 12.0f * std::log2(hz / 440.0f);
    const int c = int(std::floor(m + 0.5f));
    int best = c; float bd = 100.0f;
    for (int d = -7; d <= 7; d++) {
        const int n = c + d;
        if (!(mask & (1 << ((n % 12 + 12) % 12)))) continue;
        const float dist = std::fabs(float(n) - m);
        if (dist < bd) { bd = dist; best = n; }
    }
    return bd > 99.0f ? hz : noteHz(m + (float(best) - m) * clampf(amount, 0.0f, 1.0f));
}

}  // namespace wz
