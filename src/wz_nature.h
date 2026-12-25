// wz_nature.h - thirty-one places and creatures, all calculated while they play. No samples, no loops: every gap, pitch and
// loudness comes from a random generator with a period of about four billion draws.
//
// Two building blocks:
//   events  a short sound with its own pitch curve: a bird syllable, a cricket chirp, a bubble, a rain drop, a crackle
//   beds    filtered noise (or a few wandering oscillators) that moves slowly: wind, surf, foam, rain hiss, bees, cicadas
// "Tuned" moves event pitches onto the notes being played, and rings the beds through resonators on the chord.
//
// Realtime: fixed arrays only; nothing is allocated; transcendental functions run per event or per 32 samples, never per sample.
//
// SPDX-License-Identifier: MIT
// Copyright (c) 2026 GreasyCratez
#pragma once
#include "wz_util.h"

namespace wz {

enum Source { kSoftWind, kHowl, kLeaves, kRain, kTent, kStorm, kFarThunder, kOcean, kCreek, kLake, kCave, kChorus, kBlackbird,
              kRobin, kWren, kChickadee, kWarbler, kFinch, kCuckoo, kThrush, kOwl, kDove, kLoon, kGull, kCrickets, kCicadas,
              kBees, kFrogs, kWolves, kWhale, kFire, kSources };

// how much each one sings at dawn, noon, dusk and night
static const float kAffinity[kSources][4] = {
    { .9f, 1, .9f, .9f }, { .8f, .7f, .9f, 1 }, { 1, 1, 1, .8f }, { 1, 1, 1, 1 }, { 1, 1, 1, 1 }, { 1, 1, 1, 1 },
    { .8f, .8f, 1, 1 }, { 1, 1, 1, 1 }, { 1, 1, 1, 1 }, { 1, 1, 1, .9f }, { 1, 1, 1, 1 }, { 1, .6f, .6f, .08f },
    { 1, .5f, .9f, .1f }, { 1, .6f, .8f, .2f }, { 1, .8f, .6f, .05f }, { 1, .8f, .6f, .1f }, { 1, .7f, .5f, .05f },
    { .8f, 1, .6f, .05f }, { 1, .8f, .5f, .05f }, { 1, .4f, 1, .15f }, { .25f, .05f, .7f, 1 }, { 1, .9f, .6f, .1f },
    { .8f, .25f, 1, 1 }, { .9f, 1, .8f, .15f }, { .25f, .15f, .8f, 1 }, { .2f, 1, .7f, .15f }, { .6f, 1, .5f, .02f },
    { .4f, .15f, .9f, 1 }, { .25f, .05f, .7f, 1 }, { 1, 1, 1, 1 }, { .7f, .5f, .9f, 1 } };

// loudness trim per source, measured by the probe (tests/probe.cpp levels) so that all of them sit at about the same level
#include "wz_gains.h"

struct NCtx {
    float fs = 44100;
    int chord = 0x091, scale = 0x295, root = 0;      // pitch-class masks
    float tuned = 0.75f, life = 0.5f, ratio = 1.0f;  // ratio: layer pitch and pitch bend
    float weather = 0.25f, time = 0, gust = 0.55f, answer = 0.45f, swell = 0.4f;
};

struct Ev {
    bool on = false, noise = false, expo = false;
    float t = 0, dur = 0.1f, tau = 0.05f, att = 0.01f, rel = 0.03f, f0 = 1000, f1 = 1000, f2 = 1000, hold = 0, amp = 0, gl = 0.7f, gr = 0.7f;
    float ph = 0, env = 0, amHz = 0, amPh = 0, amDepth = 0, vibHz = 0, vib = 0, vibPh = 0, h2 = 0, h3 = 0, q = 2;
    Svf filt;
};

class Nature {
public:
    static constexpr int kEv = 56;
    int source = -1;
    int spawned = 0, sung = 0;                  // counters the screen and the probe read
    float flash = 0;                            // lightning, 1 at a strike
    float lastHz[8] = {};                       // the last pitched events, for the probe's tuning test
    int lastN = 0;

    void seed(uint32_t s) { rng.seed(s); base_ = s; }
    void start(int src) {
        source = src;
        for (auto& e : ev) e.on = false;
        for (auto& f : bed) f.clear();
        for (auto& f : res) f.clear();
        for (float& t : timer) t = rng.range(0.02f, 0.3f);
        timer[0] = 0.02f;                        // something is heard at once
        boomOn = false; flash = 0; wavePh[0] = 0.32f; wavePh[1] = 0.82f; waveLen[0] = 9.3f; waveLen[1] = 11.1f;
        for (int i = 0; i < 6; i++) { osc[i] = rng.uni(); cur[i] = 0; }
        Rng who; who.seed(base_ * 31u + uint32_t(src));
        for (int i = 0; i < 4; i++) who_[i] = who.uni();
    }
    void silence() { for (auto& e : ev) e.on = false; boomOn = false; flash = 0; for (auto& f : bed) f.clear(); for (auto& f : res) f.clear(); }

    // adds n <= TICK samples into l, r
    void render(float* l, float* r, int n, const NCtx& c) {
        if (source < 0 || source >= kSources) return;
        dt = float(n) / c.fs;
        const float t = clampf(c.time, 0, 1) * 3.0f; const int k = std::min(2, int(t));
        const float aff = 0.18f + 0.82f * lerp(kAffinity[source][k], kAffinity[source][k + 1], t - float(k));
        const bool animal = source >= kChorus && source <= kWhale;
        float rate = std::exp2((c.life - 0.5f) * 2.4f);
        if (animal) rate *= aff * (1.0f - 0.65f * clampf((c.weather - 0.45f) * 1.8f, 0.0f, 1.0f));
        float sl[TICK] = {}, sr[TICK] = {};
        schedule(c, rate);
        beds(sl, sr, n, c, aff);
        events(sl, sr, n, c);
        if (flash > 0) flash = std::max(0.0f, flash - dt * 3.0f);
        if (tunedBed() && c.tuned > 0.01f) resonate(sl, sr, n, c);
        const float g = kGain[source] * (animal ? 0.55f + 0.45f * aff : 1.0f);
        for (int i = 0; i < n; i++) { l[i] += sl[i] * g; r[i] += sr[i] * g; }
        for (auto& f : bed) f.tidy();
        for (auto& f : res) f.tidy();
    }

    int live() const { int k = 0; for (const auto& e : ev) k += e.on; return k; }

private:
    Rng rng;
    uint32_t base_ = 1;
    Ev ev[kEv];
    Svf bed[10], res[4];
    Walk walk[6];
    float timer[8] = {}, osc[6] = {}, cur[6] = {}, who_[4] = {}, dt = 0.0007f;
    float wavePh[2] = {}, waveLen[2] = {};
    bool boomOn = false;
    float boomT = 0, boomDur = 5, boomNear = 0.5f, boomAmp = 1, boomEnv = 0, boomPan = 0;
    Walk boomWalk;

    bool tunedBed() const { return (source >= kLeaves && source <= kLake) || source == kFire; }

    Ev* grab() {
        for (auto& e : ev) if (!e.on) { e = Ev(); e.on = true; ++spawned; return &e; }
        return nullptr;
    }
    static void pan(Ev& e, float p) { p = clampf(p, -1.0f, 1.0f); e.gl = 0.5f * (1.4f - p * 0.8f); e.gr = 0.5f * (1.4f + p * 0.8f); }

    float tune(float hz, int mask, const NCtx& c) const { return clampf(snapHz(hz * c.ratio, mask, c.tuned), 20.0f, 0.42f * c.fs); }
    void note(float hz) { lastHz[lastN++ & 7] = hz; }

    // one sung or whistled sound: a pitch curve a -> b -> d over dur seconds, starting after `delay`
    Ev* syl(const NCtx& c, int mask, float delay, float dur, float a, float b, float d, float amp, float p, float h2 = 0.0f, float h3 = 0.0f) {
        Ev* e = grab();
        if (!e) return nullptr;
        e->t = -delay; e->dur = dur;
        e->f0 = tune(a, mask, c); e->f2 = tune(d, mask, c);
        e->f1 = std::fabs(b - a) < 0.01f * a ? e->f0 : tune(b, mask, c);
        e->hold = dur >= 0.06f ? c.tuned : 0.0f;       // Tuned: a call dwells on its middle note
        const float own = 1.0f + rng.bi() * (0.004f - 0.0025f * c.tuned);   // never the same note twice: 7 cents, under 3 when Tuned
        e->f0 *= own; e->f1 *= own; e->f2 *= own; e->dur *= 1.0f + rng.bi() * 0.08f;
        e->amp = amp; e->h2 = h2; e->h3 = h3; e->att = std::min(0.04f, e->dur * 0.2f); e->rel = std::min(0.12f, e->dur * 0.35f);
        pan(*e, p);
        note(e->f0);
        return e;
    }
    // a short ring that dies away: a bubble or a drip
    Ev* ping(const NCtx& c, float hz, float rise, float tau, float amp, float p) {
        Ev* e = grab();
        if (!e) return nullptr;
        e->expo = true; e->tau = tau; e->dur = tau * 6.0f; e->att = 0.0012f;
        rise *= 1.0f - 0.85f * c.tuned;                 // a bubble that sings in key may hardly climb
        e->f0 = tune(hz, c.chord, c); e->f1 = e->f0 * (1.0f + 0.5f * rise); e->f2 = e->f0 * (1.0f + rise);
        e->amp = amp; pan(*e, p); note(e->f0);
        return e;
    }
    // a burst of noise through one band: a drop, a leaf, a crackle
    Ev* tick(float hz, float q, float tau, float amp, float p) {
        Ev* e = grab();
        if (!e) return nullptr;
        e->noise = true; e->expo = true; e->tau = tau; e->dur = tau * 5.0f; e->att = 0.0004f;
        e->f0 = e->f1 = e->f2 = hz; e->q = q; e->amp = amp; pan(*e, p);
        return e;
    }

    // ---- the birds ------------------------------------------------------------------------------------------------------
    // returns how long the phrase lasts
    float bird(const NCtx& c, int sp, float delay, float amp, float p) {
        const int m = c.scale | c.chord;
        const float me = 0.92f + 0.16f * who_[sp & 3];          // this one bird's own voice
        float t = delay;
        ++sung;
        if (sp == kBlackbird) {                                  // slow fluted notes, then a thin flourish
            const int notes = 3 + rng.pick(5);
            for (int i = 0; i < notes; i++) {
                const float d = rng.range(0.09f, 0.30f), a = me * rng.range(1500, 3000), b = a * rng.range(0.85f, 1.25f);
                syl(c, m, t, d, a, b, rng.uni() < 0.5f ? a : b, amp, p, 0.08f, 0.03f);
                t += d + rng.range(0.03f, 0.14f);
            }
            if (rng.uni() < 0.6f) for (int i = 0; i < 4; i++) { const float a = rng.range(4200, 6800); syl(c, m, t, 0.045f, a, a * 1.1f, a * 0.9f, amp * 0.4f, p); t += 0.06f; }
        } else if (sp == kRobin) {                               // quick bright warble
            const int notes = 7 + rng.pick(9);
            for (int i = 0; i < notes; i++) {
                const float d = rng.range(0.045f, 0.13f), a = me * rng.range(2200, 5200);
                syl(c, m, t, d, a, a * rng.range(0.75f, 1.35f), a * rng.range(0.85f, 1.15f), amp * rng.range(0.6f, 1.0f), p, 0.05f);
                t += d + rng.range(0.012f, 0.06f);
            }
        } else if (sp == kWren) {                                // two calls, then a long hard trill
            for (int i = 0; i < 3; i++) { syl(c, m, t, 0.07f, 3800 * me, 5200 * me, 4600 * me, amp * 0.8f, p); t += 0.11f + rng.bi() * 0.015f; }
            const float hi = me * rng.range(5200, 6800), lo = me * rng.range(3200, 4200);
            const int notes = 16 + rng.pick(14);
            for (int i = 0; i < notes; i++) { syl(c, m, t, 0.028f, hi, lo * 1.2f, lo, amp * (i & 1 ? 0.7f : 0.95f), p); t += 0.042f + rng.bi() * 0.005f; }
        } else if (sp == kChickadee) {                           // two clear whistles, the second lower
            const float a = me * rng.range(3700, 4100);
            syl(c, m, t, 0.34f, a, a * 0.99f, a * 0.985f, amp, p);
            syl(c, m, t + rng.range(0.42f, 0.54f), 0.40f, a * 0.86f, a * 0.855f, a * 0.85f, amp * 0.9f, p);
            t += 0.9f;
        } else if (sp == kWarbler) {                             // a climbing, quickening run
            float a = me * rng.range(2800, 3600), d = 0.11f;
            for (int i = 0; i < 9; i++) {
                syl(c, m, t, d * 0.45f, a * 1.25f, a, a * 0.95f, amp * 0.85f, p);
                syl(c, m, t + d * 0.5f, d * 0.4f, a, a * 1.3f, a * 1.45f, amp, p);
                t += d * rng.range(0.88f, 1.14f); d *= 0.92f; a *= 1.09f * rng.range(0.98f, 1.02f);
            }
        } else if (sp == kFinch) {                               // busy twitter with a fast wobble
            const int notes = 9 + rng.pick(8);
            for (int i = 0; i < notes; i++) {
                const float d = rng.range(0.035f, 0.09f), a = me * rng.range(3200, 6200);
                Ev* e = syl(c, m, t, d, a, a * rng.range(0.7f, 1.4f), a, amp * rng.range(0.5f, 0.9f), p, 0.1f);
                if (e) { e->vibHz = rng.range(35, 90); e->vib = rng.range(0.02f, 0.11f) * (1.0f - 0.8f * c.tuned); }
                t += d + rng.range(0.008f, 0.04f);
            }
        } else if (sp == kCuckoo) {                              // two notes a third apart
            const float a = me * 700.0f;
            const int times = 2 + rng.pick(4);
            for (int i = 0; i < times; i++) {
                syl(c, c.chord, t, 0.17f, a * 0.99f, a, a * 0.985f, amp, p, 0.06f);
                syl(c, c.chord, t + rng.range(0.27f, 0.34f), 0.28f, a * 0.80f, a * 0.80f, a * 0.79f, amp * 0.9f, p, 0.05f);
                t += rng.range(0.98f, 1.24f);
            }
        } else {                                                 // thrush: says each little motif two or three times
            const int motifs = 2 + rng.pick(2);
            for (int k = 0; k < motifs; k++) {
                float a[4], b[4], d[4];
                const int len = 2 + rng.pick(3), times = 2 + rng.pick(2);
                for (int i = 0; i < len; i++) { a[i] = me * rng.range(1800, 4200); b[i] = a[i] * rng.range(0.7f, 1.4f); d[i] = rng.range(0.06f, 0.18f); }
                for (int r = 0; r < times; r++) {
                    for (int i = 0; i < len; i++) { syl(c, m, t, d[i], a[i], b[i], a[i], amp, p, 0.07f); t += d[i] + 0.03f; }
                    t += 0.13f;
                }
                t += 0.2f;
            }
        }
        return t - delay;
    }
    // a phrase, and sometimes another bird of the same kind answering from further off
    void phrase(const NCtx& c, int sp) {
        const float p = rng.bi() * 0.5f;
        const float len = bird(c, sp, 0.0f, rng.range(0.55f, 1.0f), p);
        if (rng.uni() < c.answer) {
            const float wait = len + rng.range(0.25f, 1.3f);
            bird(c, sp, wait, rng.range(0.18f, 0.38f), -p + rng.bi() * 0.2f);
            timer[0] += len * 0.6f;
        }
    }

    void schedule(const NCtx& c, float rate) {
        const float w = c.weather;
        for (float& t : timer) t -= dt;
        auto due = [&](int i, float mean, float least) {
            if (timer[i] > 0) return false;
            timer[i] = std::max(least, rng.expo(mean / std::max(0.05f, rate)));
            return true;
        };
        switch (source) {
        case kLeaves: {
            const float g = walk[0].v;
            if (due(0, 1.0f / (10.0f + 190.0f * g * g * (0.5f + w)), 0.0005f))
                tick(rng.range(2400, 8000), rng.range(1.0f, 3.5f), rng.range(0.0008f, 0.004f), rng.range(0.15f, 0.9f) * (0.35f + g), rng.bi());
        } break;
        case kRain: case kStorm: {
            const float hard = source == kStorm ? 1.0f : 0.35f + 0.65f * w;
            if (due(0, 1.0f / (30.0f + 90.0f * hard), 0.0005f)) { const float a = rng.uni(); tick(rng.range(2000, 7500), rng.range(2, 5), rng.range(0.0012f, 0.006f), 0.15f + 0.85f * a * a * a, rng.bi()); }
            if (due(1, 0.16f, 0.02f)) ping(c, rng.range(900, 3200), 0.3f, rng.range(0.006f, 0.018f), rng.range(0.05f, 0.25f), rng.bi());
        } break;
        case kTent:
            if (due(0, 1.0f / (30.0f + 45.0f * w), 0.001f)) { const float a = rng.uni(); tick(rng.range(280, 1900), rng.range(4, 9), rng.range(0.006f, 0.02f), 0.12f + 0.9f * a * a, rng.bi()); }
            break;
        case kCreek:
            if (due(0, 1.0f / 34.0f, 0.001f)) {
                const float u = rng.uni(), d = 1.8f + 10.0f * u * u;     // bubble diameter in mm: mostly small ones
                ping(c, 6520.0f / d, rng.range(0.1f, 0.5f), rng.range(0.006f, 0.03f), rng.range(0.06f, 0.45f) * (0.4f + 0.6f * d / 8.0f), rng.bi() * 0.8f);
            }
            break;
        case kLake:
            if (due(0, 1.5f, 0.45f)) {                                   // one lap of water on the stones
                if (Ev* e = grab()) {
                    e->noise = true; e->dur = rng.range(0.35f, 0.9f); e->att = e->dur * 0.35f; e->rel = e->dur * 0.55f;
                    e->f0 = rng.range(300, 600); e->f1 = rng.range(700, 1400); e->f2 = rng.range(250, 450); e->q = 1.1f;
                    e->amp = rng.range(0.25f, 0.75f); pan(*e, rng.bi() * 0.7f);
                }
                timer[1] = rng.range(0.15f, 0.4f); cur[0] = float(1 + rng.pick(5));
            }
            if (cur[0] > 0 && timer[1] <= 0) { cur[0] -= 1; timer[1] = rng.range(0.03f, 0.18f); ping(c, rng.range(350, 1300), 0.35f, rng.range(0.012f, 0.04f), rng.range(0.08f, 0.3f), rng.bi() * 0.6f); }
            break;
        case kCave:
            if (due(0, 0.75f, 0.09f)) {
                const float hz = rng.range(520, 2100), a = rng.range(0.25f, 0.9f), p = rng.bi();
                ping(c, hz, rng.range(0.05f, 0.25f), rng.range(0.05f, 0.16f), a, p);
                if (Ev* e = ping(c, hz, 0.1f, 0.09f, a * 0.3f, -p)) e->t = -rng.range(0.11f, 0.23f);      // off the far wall
            }
            break;
        case kChorus:
            if (due(0, 1.5f, 0.35f)) phrase(c, kBlackbird + rng.pick(8));
            break;
        case kBlackbird: case kRobin: case kWren: case kChickadee: case kWarbler: case kFinch: case kCuckoo: case kThrush:
            if (due(0, 3.6f, 1.3f)) phrase(c, source);
            break;
        case kOwl:
            if (due(0, 8.0f, 4.0f)) {
                const float a = rng.range(740, 800), p = rng.bi() * 0.6f, amp = rng.range(0.5f, 1.0f);
                auto hoot = [&](float at, float d, float lo, float hi, float g, float vib) {
                    Ev* e = syl(c, c.chord, at, d, lo, hi, lo * 0.97f, amp * g, p, 0.10f, 0.03f);
                    if (e) { e->att = 0.09f; e->rel = 0.22f; e->vibHz = 7.0f; e->vib = vib * (1.0f - 0.7f * c.tuned); }
                };
                hoot(0, 0.75f, a, a * 1.13f, 1.0f, 0.0f);
                hoot(2.3f, 0.14f, a, a * 1.02f, 0.5f, 0.0f);
                hoot(2.62f, 1.25f, a, a * 1.08f, 0.9f, 0.025f);
                ++sung;
            }
            break;
        case kDove:
            if (due(0, 6.0f, 3.0f)) {
                const float a = rng.range(440, 500), p = rng.bi() * 0.6f, amp = rng.range(0.6f, 1.0f);
                const float at[4] = { 0, 0.36f, 1.25f, 1.85f }, d[4] = { 0.26f, 0.72f, 0.45f, 0.48f }, up[4] = { 1.05f, 1.22f, 1.03f, 1.0f };
                for (int i = 0; i < 4; i++) { Ev* e = syl(c, c.chord, at[i] + rng.range(0.0f, 0.07f), d[i] * rng.range(0.9f, 1.12f), a * rng.range(0.975f, 1.025f), a * up[i] * rng.range(0.97f, 1.03f), a * rng.range(0.92f, 0.99f), amp * (i == 1 ? 1.0f : 0.65f), p, 0.07f, 0.02f); if (e) { e->att = 0.07f; e->rel = 0.16f; e->amHz = 0; } }
                ++sung;
            }
            break;
        case kLoon:
            if (due(0, 9.0f, 4.0f)) {
                const float a = rng.range(700, 820), p = rng.bi() * 0.5f, amp = rng.range(0.55f, 0.95f);
                auto wail = [&](float at, float d, float x, float y, float z, float g) {
                    Ev* e = syl(c, c.scale | c.chord, at, d, x, y, z, g, p, 0.14f, 0.05f);
                    if (e) { e->att = 0.16f; e->rel = 0.45f; }
                    return e;
                };
                wail(0, 1.5f, a, a * 1.55f, a * 1.45f, amp);
                if (rng.uni() < 0.6f) wail(1.7f, 2.0f, a * 1.05f, a * 1.75f, a * 1.1f, amp * 0.9f);
                if (rng.uni() < 0.35f) { if (Ev* e = wail(4.0f, 1.1f, a * 1.3f, a * 1.4f, a * 1.25f, amp * 0.55f)) { e->amHz = 9; e->amDepth = 0.7f; } }
                ++sung;
            }
            break;
        case kGull:
            if (due(0, 5.0f, 2.0f)) {
                const float a = rng.range(850, 1050), p = rng.bi() * 0.8f, amp = rng.range(0.35f, 0.75f);
                const int calls = 2 + rng.pick(5);
                float at = 0;
                for (int i = 0; i < calls; i++) {
                    const float d = i == 0 ? 0.55f : rng.range(0.18f, 0.32f);
                    syl(c, c.scale | c.chord, at, d, a * 1.1f, a * (i == 0 ? 1.65f : 1.45f), a * 0.95f, amp * (1.0f - 0.08f * float(i)), p, 0.55f, 0.3f);
                    at += d + 0.09f;
                }
                ++sung;
            }
            break;
        case kCrickets:                                              // four of them, each a chirp of four pulses at 30 a second
            for (int k = 0; k < 4; k++) {
                if (timer[k] > 0) continue;
                const float period = (0.36f + 0.16f * who_[k]) / std::max(0.2f, rate);
                timer[k] = period * rng.range(0.93f, 1.07f);
                if (rng.uni() < 0.012f) timer[k] += rng.range(1.0f, 3.5f);      // falls quiet for a moment
                if (Ev* e = grab()) {
                    const float hz = tune(4500.0f + 420.0f * who_[k], 1 << c.root, c);
                    e->dur = 0.132f; e->att = 0.004f; e->rel = 0.01f; e->f0 = e->f1 = e->f2 = hz; e->amHz = 30.0f; e->amDepth = 1.0f;
                    e->amp = (k == 0 ? 0.62f : 0.34f - 0.06f * float(k)) * rng.range(0.85f, 1.0f);
                    pan(*e, k == 0 ? -0.1f : (k == 1 ? 0.7f : k == 2 ? -0.7f : 0.3f));
                    note(hz);
                }
            }
            break;
        case kFrogs:
            if (due(0, 0.62f, 0.12f)) {                                  // peepers
                const float p = rng.bi(), a = rng.range(2500, 2900);
                syl(c, c.chord, 0, rng.range(0.09f, 0.15f), a, a * 1.05f, a * 1.16f, rng.range(0.12f, 0.4f), p);
            }
            if (due(1, 2.6f, 0.5f)) {                                    // croakers, often answering
                const float a = rng.range(380, 880), p = rng.bi() * 0.8f;
                const int times = 1 + rng.pick(4);
                for (int i = 0; i < times; i++) {
                    Ev* e = syl(c, c.chord, float(i) * rng.range(0.38f, 0.5f), rng.range(0.16f, 0.34f), a * 0.95f, a, a * 0.9f, rng.range(0.4f, 0.75f), p, 0.5f, 0.35f);
                    if (e) { e->amHz = 38.0f + 34.0f * who_[1]; e->amDepth = 0.92f; }
                }
                ++sung;
            }
            break;
        case kWolves:
            if (due(0, 11.0f, 5.0f)) {
                const int pack = 1 + rng.pick(3);
                float at = 0;
                for (int i = 0; i < pack; i++) {
                    const float a = rng.range(300, 420), top = a * rng.range(1.5f, 1.9f), p = rng.bi() * 0.8f, d = rng.range(3.2f, 6.0f);
                    Ev* e = syl(c, c.chord, at, 0.7f, a, top * 0.92f, top, (i ? 0.45f : 0.8f) * 0.8f, p, 0.32f, 0.12f);     // the rise
                    if (e) { e->att = 0.25f; e->rel = 0.18f; }
                    e = syl(c, c.chord, at + 0.56f, d, top, top * 1.02f, a * 1.15f, i ? 0.45f : 0.8f, p, 0.32f, 0.12f);     // the long note and its fall
                    if (e) { e->att = 0.18f; e->rel = 1.2f; e->vibHz = 5.2f; e->vib = 0.012f; }
                    at += rng.range(1.2f, 2.8f);
                }
                ++sung;
            }
            break;
        case kWhale:
            if (due(0, 5.0f, 2.6f)) {
                const float a = rng.range(110, 420), p = rng.bi() * 0.6f;
                const float d = rng.range(1.8f, 4.5f);
                Ev* e = syl(c, c.scale | c.chord, 0, d, a, a * rng.range(0.6f, 2.0f), a * rng.range(0.8f, 1.7f), rng.range(0.55f, 0.95f), p, 0.38f, 0.18f);
                if (e) { e->att = 0.5f; e->rel = 0.9f; e->vibHz = rng.range(3, 6); e->vib = 0.012f; }
                if (rng.uni() < 0.5f) for (int i = 0; i < 3; i++) syl(c, c.scale | c.chord, d + 0.4f + 0.55f * float(i), 0.3f, a * 1.6f, a * 2.2f, a * 3.4f, 0.3f, -p, 0.2f);
                ++sung;
            }
            break;
        case kFire:
            if (due(0, 1.0f / 14.0f, 0.001f)) { const float a = rng.uni(); tick(rng.range(900, 6500), rng.range(0.8f, 2.0f), rng.range(0.0005f, 0.0035f), 0.06f + 1.1f * a * a * a * a, rng.bi() * 0.6f); }
            if (due(1, 1.4f, 0.1f)) tick(rng.range(180, 800), rng.range(2.5f, 6.0f), rng.range(0.006f, 0.022f), rng.range(0.4f, 1.0f), rng.bi() * 0.5f);
            break;
        case kFarThunder:
            if (!boomOn && due(0, 9.0f, 3.5f)) strike(rng.range(0.0f, 0.3f));
            break;
        default: break;
        }
        if (source == kStorm && !boomOn && due(2, 12.0f, 5.0f)) strike(rng.range(0.25f, 0.9f));
    }
    void strike(float nearness) {
        boomOn = true; boomT = 0; boomNear = nearness; boomDur = rng.range(3.5f, 7.5f); boomAmp = rng.range(0.7f, 1.0f); boomEnv = 0;
        boomPan = rng.bi() * 0.5f; boomWalk.v = 0.8f; boomWalk.left = 0;
        flash = nearness > 0.12f ? 1.0f : 0.5f; ++sung;
    }

    // ---- noise beds -------------------------------------------------------------------------------------------------------
    void wind(float* l, float* r, int n, const NCtx& c, float level, float q, float whistle, float howl) {
        const float g = walk[0].step(rng, dt, 0.6f, 3.6f, 0.7f), g2 = walk[1].step(rng, dt, 0.3f, 1.4f, 0.35f);
        const float blow = (1.0f - c.gust) * 0.55f + c.gust * (0.08f + 1.25f * g * g);
        const float f[2] = { (240.0f + 520.0f * g) * (howl > 0.5f ? 1.25f : 1.0f), 620.0f + 900.0f * g2 };
        for (int k = 0; k < 2; k++) {                            // the two singing bands, pulled onto chord notes when Tuned
            const float want = tune(f[k], c.chord, c);
            cur[k] = cur[k] > 0 ? cur[k] + (want - cur[k]) * std::min(1.0f, dt / 0.11f) : want;
            const float sharp = q + c.tuned * c.tuned * 34.0f;
            bed[k].set(cur[k], sharp, c.fs); bed[2 + k].set(cur[k] * 1.006f, sharp, c.fs);
        }
        bed[4].set(150.0f + 260.0f * g * blow, 0.8f, c.fs); bed[5].set(150.0f + 290.0f * g * blow, 0.8f, c.fs);
        bed[6].set(tune(1500.0f + 1100.0f * g2, c.chord, c), 22.0f, c.fs);
        const float a = level * blow, ton = 0.6f + 1.9f * c.tuned, wh = whistle * clampf(g - 0.55f, 0.0f, 0.45f) * 2.2f;
        for (int i = 0; i < n; i++) {
            const float x = rng.bi(), y = rng.bi();
            const float low = bed[4].low(x), lowR = bed[5].low(y);
            const float edge = bed[6].band(y) * wh * (g2 + 0.2f);
            l[i] += a * (low * 0.55f + (bed[0].band(x) * 1.1f + bed[1].band(x) * 0.55f) * ton + edge);
            r[i] += a * (lowR * 0.55f + (bed[2].band(y) * 1.1f + bed[3].band(y) * 0.55f) * ton + edge * 0.7f);
        }
    }
    // hiss between two corners, independent left and right
    void hiss(float* l, float* r, int n, int slot, float lo, float hi, float level, float fs) {
        bed[slot].set(lo, 0.7f, fs); bed[slot + 1].set(hi, 0.7f, fs); bed[slot + 2].set(lo, 0.7f, fs); bed[slot + 3].set(hi, 0.7f, fs);
        for (int i = 0; i < n; i++) {
            l[i] += level * bed[slot + 1].low(bed[slot].high(rng.bi()));
            r[i] += level * bed[slot + 3].low(bed[slot + 2].high(rng.bi()));
        }
    }

    void beds(float* l, float* r, int n, const NCtx& c, float aff) {
        const float w = c.weather;
        switch (source) {
        case kSoftWind: wind(l, r, n, c, 0.35f + 0.55f * w + 0.25f * c.life, 2.0f, 0.15f * w, 0.0f); break;
        case kHowl: wind(l, r, n, c, 0.45f + 0.55f * w, 8.0f, 0.45f + 0.5f * w, 1.0f); break;
        case kLeaves: {
            const float g = walk[0].step(rng, dt, 0.5f, 2.6f, 0.45f);
            hiss(l, r, n, 0, 2600.0f, 7500.0f, (0.02f + 0.20f * g * g * g) * (0.4f + w), c.fs);
        } break;
        case kRain: { const float g = walk[0].step(rng, dt, 1.0f, 4.0f, 1.2f); hiss(l, r, n, 0, 900.0f, 7000.0f, (0.09f + 0.13f * w) * (0.8f + 0.4f * g), c.fs); } break;
        case kTent: { const float g = walk[0].step(rng, dt, 1.0f, 4.0f, 1.2f); hiss(l, r, n, 0, 250.0f, 1800.0f, (0.04f + 0.06f * w) * (0.8f + 0.4f * g), c.fs); } break;
        case kStorm: {
            const float g = walk[2].step(rng, dt, 0.6f, 3.0f, 0.8f);
            hiss(l, r, n, 0, 600.0f, 8000.0f, 0.16f + 0.14f * g, c.fs);
            wind(l, r, n, c, 0.25f + 0.3f * w, 3.0f, 0.3f, 0.0f);
        } break;
        case kOcean: {
            for (int k = 0; k < 2; k++) {
                wavePh[k] += dt / waveLen[k];
                if (wavePh[k] >= 1.0f) { wavePh[k] -= 1.0f; waveLen[k] = rng.range(7.5f, 12.5f) / (0.85f + 0.3f * c.life); cur[k] = rng.range(0.55f, 1.0f); }
                const float size = (cur[k] > 0 ? cur[k] : 0.85f) * (0.55f + 0.6f * w), p = wavePh[k];
                float body, cut, foam;
                if (p < 0.42f) { const float u = p / 0.42f; body = 0.10f + 0.90f * u * u; cut = 220.0f + 850.0f * u * u; foam = 0.02f * u; }
                else if (p < 0.54f) { const float u = (p - 0.42f) / 0.12f; body = 1.0f - 0.2f * u; cut = 1070.0f + 3800.0f * u; foam = 0.02f + 0.33f * u * u; }
                else { const float u = (p - 0.54f) / 0.46f, v = (1 - u) * (1 - u); body = 0.10f + 0.70f * v * (1 - u); cut = 350.0f + 3200.0f * v; foam = 0.35f * v; }
                body = lerp(0.5f, body, 0.35f + 0.65f * std::sqrt(std::max(0.0f, std::min(1.0f, c.swell))));
                bed[k * 4].set(cut, 0.6f, c.fs); bed[k * 4 + 1].set(cut, 0.6f, c.fs);
                bed[k * 4 + 2].set(3200.0f, 0.7f, c.fs); bed[k * 4 + 3].set(3200.0f, 0.7f, c.fs);
                const float gl = k ? 0.75f : 1.0f, gr = k ? 1.0f : 0.75f, a = 0.55f * size * body, f = 0.5f * size * foam;
                for (int i = 0; i < n; i++) {
                    const float x = rng.bi(), y = rng.bi();
                    l[i] += gl * (a * bed[k * 4].low(x) + f * bed[k * 4 + 2].high(x));
                    r[i] += gr * (a * bed[k * 4 + 1].low(y) + f * bed[k * 4 + 3].high(y));
                }
            }
        } break;
        case kCreek: {
            const float g = walk[0].step(rng, dt, 0.2f, 1.2f, 0.25f);
            hiss(l, r, n, 0, 700.0f + 500.0f * g, 2400.0f + 900.0f * g, 0.045f + 0.035f * g, c.fs);
        } break;
        case kLake: { const float g = walk[0].step(rng, dt, 1.0f, 3.0f, 0.9f); hiss(l, r, n, 0, 90.0f, 420.0f, 0.05f + 0.09f * g * (0.5f + w), c.fs); } break;
        case kCave: { const float g = walk[0].step(rng, dt, 2.0f, 6.0f, 2.0f); hiss(l, r, n, 0, 60.0f, 260.0f, 0.03f + 0.05f * g, c.fs); } break;
        case kCicadas: {
            static const float hz[3] = { 4400.0f, 5200.0f, 5750.0f }, pulse[3] = { 196.0f, 287.0f, 371.0f };
            for (int k = 0; k < 3; k++) {
                const float s = walk[k].step(rng, dt, 3.0f, 9.0f, 2.2f);
                const float amp = (0.06f + 0.55f * s * s) * (0.35f + 0.65f * c.life) * (k == 0 ? 1.0f : 0.55f);
                const float drift = walk[3 + k].step(rng, dt, 0.15f, 1.1f, 0.25f) - 0.5f;       // no two calls quite alike
                const float f = tune(hz[k], c.chord, c) * (1.0f + drift * 0.05f * (1.0f - 0.8f * c.tuned) + rng.bi() * 0.003f);
                bed[k].set(f, 14.0f + 20.0f * c.tuned, c.fs);
                const float gl = k == 1 ? 0.35f : (k == 2 ? 0.9f : 0.75f), gr = k == 1 ? 0.95f : (k == 2 ? 0.45f : 0.7f);
                float a = osc[k], b = osc[3 + k];
                const float ia = pulse[k] * (0.9f + 0.2f * s + 0.22f * drift) / c.fs, ib = f / c.fs;
                for (int i = 0; i < n; i++) {
                    a += ia; if (a >= 1) a -= 1; b += ib; if (b >= 1) b -= 1;
                    const float x = sine()(a), m = x > 0 ? x * x : 0.0f;
                    const float y = (bed[k].band(rng.bi()) * 0.85f + sine()(b) * 0.22f) * (0.12f + m) * amp;
                    l[i] += y * gl; r[i] += y * gr;
                }
                osc[k] = a; osc[3 + k] = b;
            }
        } break;
        case kBees: {
            const int bees = 2 + int(c.life * 4.0f);
            for (int k = 0; k < bees; k++) {
                const float bee = walk[k].step(rng, dt, 0.5f, 2.5f, 0.6f);
                const float want = tune(196.0f + 62.0f * float(k % 3) + 24.0f * who_[k & 3], c.chord, c);
                cur[k] = cur[k] > 0 ? cur[k] + (want - cur[k]) * std::min(1.0f, dt / 0.3f) : want;
                const float turn = walk[5 - (k % 3)].step(rng, dt, 0.08f, 0.5f, 0.12f) - 0.5f;          // a bee never holds its note
                const float wob = 1.0f + rng.bi() * 0.02f + (0.10f * turn + 0.05f * (bee - 0.5f)) * (1.0f - 0.8f * c.tuned) + 0.008f * turn;
                const float inc = cur[k] * wob / c.fs, amp = (0.012f + 0.16f * bee * bee * bee) * (0.6f + 0.4f * aff);
                const float pn = who_[(k + 2) & 3] * 1.6f - 0.8f + (bee - 0.5f), gl = clampf(0.7f - 0.5f * pn, 0.05f, 1.2f), gr = clampf(0.7f + 0.5f * pn, 0.05f, 1.2f);
                float p = osc[k];
                for (int i = 0; i < n; i++) {
                    p += inc; if (p >= 1) p -= 1;
                    const SineTable& s = sine();
                    float x = s(p) + 0.6f * s(2 * p - std::floor(2 * p)) + 0.45f * s(3 * p - std::floor(3 * p)) + 0.28f * s(5 * p - std::floor(5 * p));
                    x *= amp; l[i] += x * gl; r[i] += x * gr;
                }
                osc[k] = p;
            }
        } break;
        case kFire: {
            const float g = walk[0].step(rng, dt, 0.1f, 0.7f, 0.12f);
            hiss(l, r, n, 0, 50.0f, 260.0f, 0.12f + 0.16f * g, c.fs);
            hiss(l, r, n, 4, 3500.0f, 7000.0f, 0.008f + 0.02f * g * g, c.fs);
        } break;
        default: break;
        }
        if (boomOn) thunder(l, r, n, c);
    }

    void thunder(float* l, float* r, int n, const NCtx& c) {
        boomT += dt;
        if (boomT >= boomDur) { boomOn = false; return; }
        const float u = boomT / boomDur, roll = boomWalk.step(rng, dt, 0.08f, 0.45f, 0.09f);
        const float rise = std::min(1.0f, boomT / (0.02f + 0.5f * (1.0f - boomNear)));
        const float env = rise * (1 - u) * (1 - u) * (0.25f + 1.1f * roll * roll) * boomAmp;
        const float cut = 70.0f + 130.0f * roll + 700.0f * boomNear * std::max(0.0f, 1.0f - boomT * 1.4f);
        bed[8].set(cut, 0.7f, c.fs); bed[9].set(cut * 1.07f, 0.7f, c.fs);
        const float crack = boomNear > 0.3f && boomT < 0.45f ? (boomNear - 0.3f) * (1.0f - boomT / 0.45f) : 0.0f;
        const float step = (env - boomEnv) / float(n);
        for (int i = 0; i < n; i++) {
            boomEnv += step;
            const float x = rng.bi(), y = rng.bi();
            const float k = crack > 0 && rng.uni() < 0.05f ? rng.bi() * crack * 1.4f : 0.0f;
            l[i] += boomEnv * 2.6f * bed[8].low(x) * (1.0f - 0.3f * boomPan) + k;
            r[i] += boomEnv * 2.6f * bed[9].low(y) * (1.0f + 0.3f * boomPan) + k;
        }
    }

    // the beds ring like a flute: three narrow filters on chord notes, around the band where each one lives
    void resonate(float* l, float* r, int n, const NCtx& c) {
        static const float centre[kSources] = { 0, 0, 1500, 1100, 520, 700, 240, 330, 880, 440, 620, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 420 };
        const float f0 = centre[source] > 0 ? centre[source] : 600.0f;
        static const float spread[3] = { 1.0f, 1.52f, 2.27f };
        for (int k = 0; k < 3; k++) res[k].set(clampf(snapHz(f0 * spread[k] * c.ratio, c.chord, 1.0f), 30.0f, 0.4f * c.fs), 38.0f, c.fs);
        const float t = c.tuned, g = 3.4f * t, dry = 1.0f - 0.55f * t;
        for (int i = 0; i < n; i++) {
            const float x = 0.5f * (l[i] + r[i]);
            const float a = res[0].band(x), b = res[1].band(x), d = res[2].band(x);
            l[i] = l[i] * dry + g * (a + 0.75f * b + 0.25f * d);
            r[i] = r[i] * dry + g * (a + 0.25f * b + 0.75f * d);
        }
    }

    void events(float* l, float* r, int n, const NCtx& c) {
        const SineTable& s = sine();
        for (auto& e : ev) {
            if (!e.on) continue;
            if (e.t < 0) { e.t += dt; if (e.t < 0) continue; e.t = 0; }
            e.t += dt;
            const float u = std::min(1.0f, e.t / e.dur), v = 1.0f - u;
            float env;
            if (e.expo) env = std::min(1.0f, e.t / e.att) * std::exp(-e.t / e.tau);
            else { env = std::min(1.0f, std::min(e.t / e.att, (e.dur - e.t) / e.rel)); env = env > 0 ? env * env * (3 - 2 * env) : 0.0f; }
            float hz = v * v * e.f0 + 2 * u * v * e.f1 + u * u * e.f2;
            if (e.hold > 0) {                                   // glide in, stay on the note for the middle half, glide out
                const float k = clampf(u < 0.5f ? u * 4.0f : (u - 0.75f) * 4.0f, 0.0f, 1.0f), sm = k * k * (3 - 2 * k);
                const float d = u < 0.5f ? e.f0 + (e.f1 - e.f0) * sm : e.f1 + (e.f2 - e.f1) * sm;
                hz += (d - hz) * e.hold;
            }
            if (e.vib > 0) { e.vibPh += e.vibHz * dt; e.vibPh -= std::floor(e.vibPh); hz *= 1.0f + e.vib * s(e.vibPh); }
            hz = std::min(hz, 0.45f * c.fs);
            const float from = e.env, step = (env * e.amp - from) / float(n);
            float a = from;
            if (e.noise) {
                e.filt.set(hz, e.q, c.fs);
                for (int i = 0; i < n; i++) { a += step; const float x = e.filt.band(rng.bi()) * a * 2.2f; l[i] += x * e.gl; r[i] += x * e.gr; }
                e.filt.tidy();
            } else {
                const float inc = hz / c.fs, ami = e.amHz / c.fs;
                const float h2 = 2 * hz < 0.45f * c.fs ? e.h2 : 0.0f, h3 = 3 * hz < 0.45f * c.fs ? e.h3 : 0.0f;
                float p = e.ph, q = e.amPh;
                for (int i = 0; i < n; i++) {
                    a += step;
                    p += inc; if (p >= 1) p -= 1;
                    float x = s(p);
                    if (h2 > 0 || h3 > 0) { float p2 = p + p; if (p2 >= 1) p2 -= 1; float p3 = p2 + p; if (p3 >= 1) p3 -= 1; x += h2 * s(p2) + h3 * s(p3); }
                    float g = a * 0.5f;
                    if (e.amDepth > 0) { q += ami; if (q >= 1) q -= 1; const float m = s(q); g *= 1.0f - e.amDepth + e.amDepth * (m > 0 ? m * (2.0f - m) : 0.0f); }
                    x *= g; l[i] += x * e.gl; r[i] += x * e.gr;
                }
                e.ph = p; e.amPh = q;
            }
            e.env = a;
            if (u >= 1.0f) e.on = false;
        }
    }
};

}  // namespace wz
