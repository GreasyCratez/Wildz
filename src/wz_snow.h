// wz_snow.h - snowfall: what the sky lets fall instead of rain when Snow is up.
//
// Snow is mostly a hush, so this is a soft, dark, slowly breathing bed with a trace of fine grains on top. Now and then a
// flake rings: a tiny glassy note, on the chord when Tuned. In a blizzard the bed opens up and comes in gusts.
//
// Realtime: fixed arrays only. It draws from its own random generator, so the older sounds keep their sequence, and it is
// not run at all while Snow is 0.
//
// SPDX-License-Identifier: MIT
// Copyright (c) 2026 GreasyCratez
#pragma once
#include "wz_util.h"

namespace wz {

class Snow {
public:
    void seed(uint32_t s) { rng.seed(s); }
    void silence() { for (auto& f : flake) f.amp = 0; for (auto& b : bed) b.clear(); wait = 0.2f; }

    // adds n <= TICK samples; weather 0..1 is how hard it snows
    void render(float* l, float* r, int n, float fs, float weather, float gust, float tuned, int chord) {
        const float dt = float(n) / fs, blow = clampf((weather - 0.6f) * 2.5f, 0.0f, 1.0f);
        const float slow = drift.step(rng, dt, 1.5f, 5.0f, 1.6f), fast = gusts.step(rng, dt, 0.4f, 1.8f, 0.45f);
        const float move = lerp(0.75f + 0.5f * slow, 0.45f + 1.3f * fast * fast + 0.3f * slow, blow * (0.4f + 0.6f * gust));
        const float cut = lerp(620.0f + 420.0f * slow, 900.0f + 2100.0f * fast, blow);
        bed[0].set(cut, 0.6f, fs); bed[1].set(cut * 1.07f, 0.6f, fs);
        bed[2].set(170.0f, 0.7f, fs); bed[3].set(170.0f, 0.7f, fs);
        bed[4].set(5200.0f, 0.8f, fs); bed[5].set(5600.0f, 0.8f, fs);
        const float soft = 0.34f * move, fine = (0.010f + 0.022f * weather) * move;
        for (int i = 0; i < n; i++) {
            const float x = rng.bi(), y = rng.bi();
            l[i] += soft * bed[2].high(bed[0].low(x)) + fine * bed[4].band(y);
            r[i] += soft * bed[3].high(bed[1].low(y)) + fine * bed[5].band(x);
        }
        for (auto& b : bed) b.tidy();

        if ((wait -= dt) <= 0) {                                // the next flake that rings
            wait = 0.06f + rng.expo(lerp(0.42f, 0.16f, weather));
            for (auto& f : flake) {
                if (f.amp > 1e-4f) continue;
                const float hz = snapHz(rng.range(1500.0f, 4600.0f), chord, tuned), a = rng.uni(), p = rng.bi();
                f.step = std::min(hz, 0.4f * fs) / fs; f.ph = 0; f.up = 0;
                f.amp = (0.05f + 0.13f * a * a) * (1.0f - 0.55f * blow);
                f.fall = std::exp(-1.0f / (rng.range(0.05f, 0.24f) * fs));
                f.gl = 0.5f * (1.3f - 0.7f * p); f.gr = 0.5f * (1.3f + 0.7f * p);
                break;
            }
        }
        const float rise = 1.0f / (0.004f * fs);
        for (auto& f : flake) {
            if (f.amp <= 1e-4f) { f.amp = 0; continue; }
            for (int i = 0; i < n; i++) {
                f.up = std::min(1.0f, f.up + rise);
                const float x = sine()(f.ph) * f.amp * f.up;
                f.ph += f.step; if (f.ph >= 1.0f) f.ph -= 1.0f;
                f.amp *= f.fall;
                l[i] += x * f.gl; r[i] += x * f.gr;
            }
        }
    }

private:
    struct Flake { float ph = 0, step = 0, amp = 0, up = 0, fall = 0, gl = 0, gr = 0; };
    Rng rng;
    Walk drift, gusts;
    Svf bed[6];
    Flake flake[8];
    float wait = 0.2f;
};

}  // namespace wz
