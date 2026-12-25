// wz_synth.h - sixteen warm synth sources, one table. Each voice is up to four sine partials with their own decay, up to two
// band-limited saws or squares, some filtered breath, one low-pass with its own envelope.
//
// SPDX-License-Identifier: MIT
// Copyright (c) 2026 GreasyCratez
#pragma once
#include "wz_util.h"

namespace wz {

struct SynthType {
    float ratio[4], amp[4], fall[4];    // partials: frequency ratio, level, decay seconds (0 = holds)
    float saw, detune, square, octave;  // level of the two oscillators, cents apart, saw->square, their pitch ratio
    float breath, breathQ;              // noise at the note
    float cut;                          // times the filter cutoff
    float attack, sustain;              // times the player's attack; sustain 0 = plucked
    float vib, vibHz;
    float gain;
};

static const SynthType kSynth[16] = {
    //  ratio                  amp                        fall                 saw   det  sq  oct breath  q   cut  att  sus  vib    hz   gain
    { {1, 2, 3, 0},          { .35f, 0, 0, 0 },          {0, 0, 0, 0},        .55f, 14,  0,  1,  0,      1,  0.8f, 1.0f, 1, 0,      0,   0.77f },  // Warm Pad
    { {1, 2.003f, 3.01f, 5.02f}, { .6f, .3f, .17f, .09f }, {0, 0, 0, 0},       0,    0,   0,  1,  0,      1,  2.0f, 1.2f, 1, .0016f, 4.1f, 0.57f },  // Glass Pad
    { {1, 2, 0, 0},          { .25f, .1f, 0, 0 },        {0, 0, 0, 0},        .20f, 9,   0,  1,  .55f,   9,  0.7f, 1.3f, 1, .004f,  5.0f, 1.32f },  // Air Choir
    { {1, 2, 3, 4},          { .5f, .35f, .22f, .12f },  {0, 0, 0, 0},        .08f, 6,   1,  1,  0,      1,  1.2f, 0.5f, 1, .002f,  5.8f, 0.61f },  // Reed Organ
    { {1, 0, 0, 0},          { .12f, 0, 0, 0 },          {0, 0, 0, 0},        .60f, 22,  0,  1,  0,      1,  1.4f, 1.6f, 1, .0022f, 5.3f, 0.92f },  // Soft Strings
    { {1, 5.4f, 2, 0},       { .9f, .22f, .12f, 0 },     {1.6f, .12f, .5f, 0}, 0,   0,   0,  1,  0,      1,  3.0f, 0.0f, 0, 0,      0,   1.62f },  // Kalimba
    { {1, 2, 3, 4},          { .7f, .35f, .2f, .12f },   {2.6f, 1.3f, .8f, .5f}, .06f, 3, 0, 1,  0,      1,  2.0f, 0.0f, 0, 0,      0,   1.17f },  // Harp
    { {1, 3.99f, 9.2f, 0},   { .95f, .3f, .1f, 0 },      {1.1f, .16f, .05f, 0}, 0,  0,   0,  1,  0,      1,  3.5f, 0.0f, 0, 0,      0,   2.90f },  // Marimba
    { {1, 2.76f, 5.4f, 8.93f}, { .7f, .4f, .2f, .1f },   {5.0f, 2.6f, 1.2f, .6f}, 0, 0,  0,  1,  0,      1,  6.0f, 0.0f, 0, 0,      0,   0.73f },  // Glass Bells
    { {1, 1.004f, 2.71f, 5.12f}, { .5f, .5f, .28f, .08f }, {14, 14, 6, 2},     0,    0,   0,  1,  .03f,   20, 4.0f, 0.3f, 0, 0,      0,   0.54f },  // Sing Bowl
    { {1, 2, 3, 0},          { .8f, .12f, .05f, 0 },     {0, 0, 0, 0},        0,    0,   0,  1,  .50f,   14, 1.6f, 0.4f, 1, .006f,  5.2f, 0.49f },  // Wood Flute
    { {1, 3, 5, 0},          { .8f, .16f, .05f, 0 },     {0, 0, 0, 0},        0,    0,   0,  1,  .90f,   26, 1.8f, 0.25f, 1, .003f, 4.6f, 0.49f },  // Pan Pipe
    { {1, 0, 0, 0},          { .25f, 0, 0, 0 },          {0, 0, 0, 0},        .42f, 3,   1,  1,  .08f,   6,  0.7f, 0.3f, 1, .003f,  5.0f, 0.61f },  // Clarinet
    { {1, 2, 0, 0},          { .95f, .1f, 0, 0 },        {0, 0, 0, 0},        .05f, 4,   0,  .5f, 0,     1,  0.3f, 0.3f, 1, 0,      0,   0.41f },  // Round Sub (an octave down)
    { {0.5f, 1.5f, 0, 0},    { .45f, .2f, 0, 0 },        {0, 0, 0, 0},        .45f, 11,  0,  .5f, .12f,  3,  0.35f, 2.5f, 1, .001f, 0.3f, 0.66f },  // Deep Drone
    { {1, 2, 4.003f, 6.01f}, { .65f, .3f, .2f, .08f },   {4, 3, 2.2f, 1.2f},  0,    0,   0,  1,  0,      1,  5.0f, 0.1f, 0.35f, .002f, 6.0f, 1.80f },  // Shimmer Keys
};

struct VoiceSet {
    float fs = 44100;
    float attack = .4f, decay = 1.5f, sustain = .8f, release = 3;
    float cutoff = 3500, reso = 0.15f, keytrack = 0.5f, envamt = 0.2f;
    float fa = .6f, fd = 2, fs_ = .45f, fr = 2;
    float tone = 0;                 // layer Color -1..1
    float life = 0.5f, steady = 1;  // movement; how tightly in tune
    float dist = 0.7f;
    float ratio = 1;                // layer pitch, bend
};

class Voice {
public:
    bool on = false, held = false;
    int type = 0, note = 60;
    float vel = 0.8f, hz = 261.6f, goal = 261.6f, env = 0, fenv = 0;

    void start(int t, int n, float v, float from, Rng& rng) {
        if (!on) { env = 0; fenv = 0; filt.clear(); breath.clear(); for (float& p : ph) p = rng.uni(); sw1 = rng.uni(); sw2 = rng.uni(); wander = 0; }
        on = held = true; type = t; note = n; vel = v; goal = noteHz(float(n)); hz = from > 0 ? from : goal; age = 0; rising = true; frising = true;
        for (int i = 0; i < 4; i++) part[i] = 1.0f;
    }
    void release() { held = false; rising = false; frising = false; }
    float level() const { return env; }

    // adds n <= TICK samples of this voice into l, r
    void render(float* l, float* r, int n, const VoiceSet& s, float glideK, Rng& rng) {
        const SynthType& T = kSynth[type];
        const float dt = float(n) / s.fs;
        age += dt;
        hz += (goal - hz) * glideK;
        // envelopes, once a slice
        const bool pluck = T.sustain <= 0.001f;
        const float att = std::max(0.003f, pluck ? std::min(0.004f + s.attack * T.attack, s.attack) : s.attack * std::max(0.1f, T.attack));
        const float sus = pluck ? (held ? 1.0f : 0.0f) : s.sustain * (T.sustain < 1 ? std::max(T.sustain, 0.35f) : 1.0f);
        float target = env;
        if (rising) { target += dt / att; if (target >= 1) { target = 1; rising = false; } }
        else if (held) target += (sus - target) * (1.0f - std::exp(-dt / (s.decay * 0.4f)));
        else target *= std::exp(-dt / (std::max(0.03f, s.release) * 0.22f));
        if (frising) { fenv += dt / std::max(0.003f, s.fa); if (fenv >= 1) { fenv = 1; frising = false; } }
        else fenv += ((held ? s.fs_ : 0.0f) - fenv) * (1.0f - std::exp(-dt / ((held ? s.fd : s.fr) * 0.4f)));
        if (!rising && target < 0.0004f) { if (!held || pluck) on = false; target = 0; }
        // pitch: vibrato grows with Life, a slow wander appears when Tuned (steadiness) is low
        vibPh += (T.vibHz > 0 ? T.vibHz : 4.5f) * dt; vibPh -= std::floor(vibPh);
        wander += rng.bi() * dt * 6.0f - wander * dt * 1.2f;
        const float cents = (1.0f - s.steady) * wander * 55.0f;
        const float f = hz * s.ratio * (1.0f + T.vib * (0.3f + 1.4f * s.life) * sine()(vibPh) * std::min(1.0f, age * 1.5f)) * (1.0f + cents * 0.000578f);
        // filter
        const float key = std::exp2(s.keytrack * float(note - 60) / 12.0f);
        lfoPh += (0.09f + 0.11f * float(note % 5) * 0.2f) * dt; lfoPh -= std::floor(lfoPh);
        const float bright = std::exp2(s.tone * 2.0f + s.envamt * fenv * 4.0f + s.life * 0.7f * sine()(lfoPh) + (vel - 0.7f) * 1.2f);
        filt.set(s.cutoff * T.cut * key * bright, 0.6f + s.reso * s.reso * 11.0f, s.fs);

        float amp[4], inc[4];
        for (int i = 0; i < 4; i++) {
            if (T.fall[i] > 0) part[i] *= std::exp(-dt / (T.fall[i] * 0.33f * clampf(s.decay / 1.5f, 0.25f, 3.0f)));
            const float fi = f * T.ratio[i];
            inc[i] = fi / s.fs;
            amp[i] = fi < 0.45f * s.fs ? T.amp[i] * part[i] : 0.0f;
        }
        const float spread = T.detune * (0.5f + s.life) * (1.0f + 1.5f * (1.0f - s.steady)) * 0.000578f;
        const float i1 = std::min(0.45f, f * T.octave * (1.0f - spread * 0.5f) / s.fs), i2 = std::min(0.45f, f * T.octave * (1.0f + spread * 0.5f) / s.fs);
        if (T.breath > 0) breath.set(f * (type == 2 ? 3.0f : 1.0f), T.breathQ, s.fs);
        const float nb = T.breath * (0.5f + s.life) * (0.25f + 0.02f * T.breathQ);
        const float vg = T.gain * (0.35f + 0.65f * vel * vel) * 0.34f;
        const float side = float((note * 7 + type) % 11 - 5) * 0.07f;
        const float step = (target - env) / float(n);
        const SineTable& S = sine();
        int parts = 0; for (int i = 0; i < 4; i++) if (amp[i] > 0) parts = i + 1;
        for (int k = 0; k < n; k++) {
            env += step;
            float x = 0;
            for (int i = 0; i < parts; i++) {
                ph[i] += inc[i]; if (ph[i] >= 1) ph[i] -= 1;
                x += amp[i] * S(ph[i]);
            }
            float a = 0, b = 0;
            if (T.saw > 0) {
                sw1 += i1; if (sw1 >= 1) sw1 -= 1;
                sw2 += i2; if (sw2 >= 1) sw2 -= 1;
                if (T.square > 0) { a = pulse(sw1, i1); b = pulse(sw2, i2); }
                else { a = 2 * sw1 - 1 - blep(sw1, i1); b = 2 * sw2 - 1 - blep(sw2, i2); }
                a *= T.saw; b *= T.saw;
            }
            if (nb > 0) x += breath.band(rng.bi()) * nb;
            const float y = filt.low(x + 0.6f * (a + b)) * env * vg;
            const float w = (a - b) * 0.35f * env * vg;                // the two detuned oscillators spread the stereo
            l[k] += y * (1.0f - side) + w;
            r[k] += y * (1.0f + side) - w;
        }
        env = target;
        filt.tidy(); breath.tidy();
    }

private:
    float ph[4] = {}, part[4] = {}, sw1 = 0, sw2 = 0, vibPh = 0, lfoPh = 0, wander = 0, age = 0;
    bool rising = false, frising = false;
    Svf filt, breath;
    static float blep(float t, float dt) {
        if (t < dt) { t /= dt; return t + t - t * t - 1; }
        if (t > 1 - dt) { t = (t - 1) / dt; return t * t + t + t + 1; }
        return 0;
    }
    static float pulse(float t, float dt) { float u = t + 0.5f; if (u >= 1) u -= 1; return (t < 0.5f ? 1.0f : -1.0f) + blep(t, dt) - blep(u, dt); }
};

}  // namespace wz
