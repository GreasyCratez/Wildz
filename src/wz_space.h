// wz_space.h - the air round the notes (our own GreasyCratez code): glow (soft saturation) -> tape wow and chorus -> tone -> ping-pong echo ->
// an eight-line reverb with a shimmer octave -> low cut -> width. The reverb grew out of Etchez's Room.
//
// Realtime: every buffer is allocated in the constructor; coefficients once per slice.
//
// SPDX-License-Identifier: MIT
// Copyright (c) 2026 GreasyCratez
#pragma once
#include "wz_util.h"
#include <vector>

namespace wz {

struct SpaceSet {
    float chorus = 0, wow = 0, glow = 0, tone = 0;                     // tone -1..1
    float echo = 0, echoSamples = 16000, repeats = 0.4f, echoTone = 0.5f;
    float reverb = 0.4f, size = 0.6f, damp = 0.4f, shimmer = 0;
    float width = 1, lowcut = 30, volume = 1, predelay = 0.02f;
};

class Space {
public:
    static constexpr int N = 8;
    Space() {
        pl_.assign(kPre, 0); pr_.assign(kPre, 0); cl_.assign(kCh, 0); cr_.assign(kCh, 0); el_.assign(kEcho, 0); er_.assign(kEcho, 0); sh_.assign(kShift, 0);
        for (auto& b : line_) b.assign(kLine, 0);
        for (auto& b : diff_) b.assign(kDiff, 0);
    }
    void prepare(float fs) {
        fs_ = fs;
        static const float ms[N] = { 47.3f, 55.9f, 63.7f, 71.9f, 80.3f, 89.1f, 97.7f, 107.3f }, dm[4] = { 5.3f, 7.9f, 11.3f, 16.1f };
        for (int k = 0; k < N; ++k) len_[k] = std::min(float(kLine - 64), ms[k] * 0.001f * fs);
        for (int k = 0; k < 4; ++k) { dl_[k] = std::min(kDiff - 1, int(dm[k] * 0.001f * fs)); dl_[k + 4] = std::min(kDiff - 1, int(dm[k] * 1.13f * 0.001f * fs)); }
        dtS_ = 0.4f * fs; win_ = 0.075f * fs; hp_ = 1.0f - kTau * 120.0f / fs; dc_ = 1.0f - kTau * 18.0f / fs;
        clear();
    }
    void clear() {
        for (auto* b : { &pl_, &pr_, &cl_, &cr_, &el_, &er_, &sh_ }) std::fill(b->begin(), b->end(), 0.0f);
        for (auto& b : line_) std::fill(b.begin(), b.end(), 0.0f);
        for (auto& b : diff_) std::fill(b.begin(), b.end(), 0.0f);
        for (float& x : lp_) x = 0;
        for (float& x : st_) x = 0;
        fl_ = fr_ = hl_ = hr_ = xl_ = xr_ = slp_ = shp_ = tl_ = tr_ = 0;
    }
    void process(const SpaceSet& s, float* l, float* r, const float* farL, const float* farR, int n) {
        const float dt = float(n) / fs_;
        // every amount glides, so a preset pick does not click
        const float k = 1.0f - std::exp(-dt / 0.08f);
        auto to = [&](float& v, float t) { v += k * (t - v); return v; };
        const float chorus = to(cho_, s.chorus), wow = to(wow_, s.wow), glow = to(glo_, s.glow), tone = to(ton_, s.tone), echo = to(ech_, s.echo);
        const float rev = to(rev_, s.reverb), size = to(siz_, s.size), dampK = to(dam_, s.damp), shim = to(shi_, s.shimmer), width = to(wid_, s.width);

        // ---- glow, wow, chorus, tone ----
        const float drive = 1.0f + 5.0f * glow * glow, makeup = 1.0f / (1.0f + 1.9f * glow * glow);
        auto lfo = [&](int j, float hz) { ph_[j] += hz * dt; ph_[j] -= std::floor(ph_[j]); return std::sin(kTau * ph_[j]); };
        walk_ += (rng_.bi() * 1.6f - walk_) * std::min(1.0f, dt * 1.7f);
        const float w = wow * wow * (0.0011f * lfo(0, 0.47f) + 0.0006f * lfo(1, 0.79f) + 0.0011f * walk_ + 0.00009f * lfo(2, 6.3f));
        const float base = 0.0065f + 0.0030f * wow;
        const float dA = (base + w) * fs_, dB = (base + w + 0.0042f + 0.0021f * lfo(3, 0.33f)) * fs_, dC = (base + w + 0.0061f + 0.0023f * lfo(4, 0.27f)) * fs_;
        const float sa = (dA - tapA_) / float(n), sb = (dB - tapB_) / float(n), sc = (dC - tapC_) / float(n);
        const float wet = 0.62f * chorus, dry = 1.0f - 0.32f * chorus;
        const float tk = 1.0f - std::exp(-kTau * 750.0f / fs_), lo = tone < 0 ? 1.0f - 0.25f * tone : 1.0f - 0.45f * tone, hi = tone < 0 ? 1.0f + 0.80f * tone : 1.0f + 0.9f * tone;
        for (int i = 0; i < n; i++) {
            cl_[size_t(cw_)] = soft(l[i] * drive) * makeup; cr_[size_t(cw_)] = soft(r[i] * drive) * makeup;
            tapA_ += sa; tapB_ += sb; tapC_ += sc;
            float a = readLin(cl_, cw_, tapA_), b = readLin(cr_, cw_, tapA_);
            if (chorus > 0.002f) { const float u = readLin(cl_, cw_, tapB_), v = readLin(cr_, cw_, tapC_); a = a * dry + (0.8f * u - 0.35f * v) * wet; b = b * dry + (0.8f * v - 0.35f * u) * wet; }
            cw_ = (cw_ + 1) & (kCh - 1);
            tl_ += tk * (a - tl_); tr_ += tk * (b - tr_);
            l[i] = tl_ * lo + (a - tl_) * hi; r[i] = tr_ * lo + (b - tr_) * hi;
        }

        // ---- echo and reverb ----
        const float delay = clampf(s.echoSamples, 200.0f, float(kEcho - 8)), fb = 0.93f * std::min(0.95f, s.repeats), eg = 0.72f * echo, ek = 0.07f + 0.63f * s.echoTone * s.echoTone;
        const float t60 = 0.9f * std::pow(24.0f, size), damp = 0.10f + 0.62f * dampK, rg = rev * 0.62f * (1.0f - 0.25f * size);
        const float keep = std::sqrt(1.0f - 0.45f * shim * shim), up0 = 0.62f * shim;
        if (std::fabs(t60 - t60_) > 0.002f * t60) { t60_ = t60; for (int j = 0; j < N; ++j) g_[j] = std::pow(10.0f, -3.0f * len_[j] / (t60 * fs_)); }
        float mod[N];
        for (int j = 0; j < N; ++j) { lfo_[j] += (0.11f + 0.043f * float(j)) * dt; lfo_[j] -= std::floor(lfo_[j]); const float x = 1 - 2 * lfo_[j]; mod[j] = 4 * x * (1 - std::fabs(x)) * 0.00034f * fs_; }
        const float dryG = 1.0f - 0.28f * rev;
        const float hpK = std::exp(-kTau * clampf(s.lowcut, 20.0f, 400.0f) / fs_);
        const int pre = std::min(kPre - 2, std::max(0, int(s.predelay * fs_)));
        const float volK = 1.0f - std::exp(-1.0f / (0.015f * fs_));
        for (int i = 0; i < n; ++i) {
            dtS_ += 0.00022f * (delay - dtS_);
            const float a = readLin(el_, ew_, dtS_), b = readLin(er_, ew_, dtS_);
            fl_ += ek * (a - fl_); fr_ += ek * (b - fr_);                                      // each repeat is darker
            const float ha = fl_ - xl_ + hp_ * hl_, hb = fr_ - xr_ + hp_ * hr_; xl_ = fl_; xr_ = fr_; hl_ = ha; hr_ = hb;
            el_[size_t(ew_)] = 0.72f * l[i] + 0.28f * r[i] + hb * fb; er_[size_t(ew_)] = 0.30f * r[i] + ha * (fb * 0.98f + 0.02f);
            ew_ = (ew_ + 1) & (kEcho - 1);
            const float eL = ha * eg, eR = hb * eg;

            pl_[size_t(pw_)] = l[i] + eL * 0.7f + farL[i]; pr_[size_t(pw_)] = r[i] + eR * 0.7f + farR[i];
            float x = pl_[size_t((pw_ - pre) & (kPre - 1))], y = pr_[size_t((pw_ - pre) & (kPre - 1))];
            pw_ = (pw_ + 1) & (kPre - 1);
            for (int j = 0; j < 4; ++j) { x = allpass(j, x); y = allpass(j + 4, y); }
            dw_ = (dw_ + 1) & (kDiff - 1);
            float o[N];
            for (int j = 0; j < N; ++j) { const float v = readLin(line_[j], lw_, len_[j] + mod[j]) * g_[j]; lp_[j] += (1.0f - damp) * (v - lp_[j]); o[j] = lp_[j]; }
            const float wl = o[0] + o[2] - o[4] + o[6] - o[1] * 0.5f + o[5] * 0.5f, wr = o[1] + o[3] + o[5] - o[7] - o[0] * 0.5f + o[4] * 0.5f;
            // shimmer: the tail read back twice as fast through two crossfading heads, thinned, fed in again
            sh_[size_t(sw_)] = (o[0] + o[3] + o[6] - o[5]) * 0.5f;
            sp_ -= 1.0f; if (sp_ < 0) sp_ += win_;
            float sp2 = sp_ + 0.5f * win_; if (sp2 >= win_) sp2 -= win_;
            const float t = sp_ / win_, w1 = 4 * t * (1 - t);
            const float sv = readLin(sh_, sw_, sp_ + 1.0f) * w1 + readLin(sh_, sw_, sp2 + 1.0f) * (1 - w1);
            sw_ = (sw_ + 1) & (kShift - 1);
            slp_ += 0.32f * (sv - slp_); shp_ += 0.04f * (slp_ - shp_);
            const float up = (slp_ - shp_) * up0;

            for (int h = 1; h < N; h <<= 1)
                for (int p = 0; p < N; p += h << 1)
                    for (int q = p; q < p + h; ++q) { const float m = o[q], z = o[q + h]; o[q] = m + z; o[q + h] = m - z; }
            for (int j = 0; j < N; ++j)
                line_[j][size_t(lw_)] = clampf(o[j] * 0.35355339f * keep + ((j & 1) ? y : x) * ((j & 2) ? -0.35f : 0.35f) + up * ((j & 1) ? 0.5f : -0.5f), -4.0f, 4.0f);
            lw_ = (lw_ + 1) & (kLine - 1);

            float L = l[i] * dryG + eL + wl * rg, R = r[i] * dryG + eR + wr * rg;
            const float mid = 0.5f * (L + R), side = 0.5f * (L - R) * width; L = mid + side; R = mid - side;
            // low cut: two gentle high-passes
            st_[0] = hpK * (st_[0] + L - st_[1]); st_[1] = L; st_[2] = hpK * (st_[2] + st_[0] - st_[3]); st_[3] = st_[0];
            st_[4] = hpK * (st_[4] + R - st_[5]); st_[5] = R; st_[6] = hpK * (st_[6] + st_[4] - st_[7]); st_[7] = st_[4];
            vol_ += volK * (s.volume - vol_);
            l[i] = st_[2] * vol_; r[i] = st_[6] * vol_;
        }
    }
private:
    static constexpr int kCh = 1 << 12, kEcho = 1 << 17, kLine = 1 << 14, kDiff = 1 << 12, kShift = 1 << 14, kPre = 1 << 16;
    static float soft(float x) { x = clampf(x, -3.0f, 3.0f); return x * (27.0f + x * x) / (27.0f + 9.0f * x * x); }
    static float readLin(const std::vector<float>& b, int w, float d) {
        const int m = int(b.size()) - 1, i = int(d); const float f = d - float(i);
        const float a = b[size_t((w - i) & m)], c = b[size_t((w - i - 1) & m)];
        return a + f * (c - a);
    }
    float allpass(int k, float x) {
        const float z = diff_[k][size_t((dw_ - dl_[k]) & (kDiff - 1))], v = x + 0.6f * z;
        diff_[k][size_t(dw_)] = v; return z - 0.6f * v;
    }
    std::vector<float> pl_, pr_, cl_, cr_, el_, er_, sh_, line_[N], diff_[8];
    int pw_ = 0, cw_ = 0, ew_ = 0, lw_ = 0, dw_ = 0, sw_ = 0, dl_[8] = {};
    float len_[N] = {}, g_[N] = {}, lp_[N] = {}, lfo_[N] = { 0, .13f, .29f, .41f, .53f, .67f, .79f, .91f }, ph_[5] = { 0, .3f, .1f, .6f, .2f }, st_[8] = {};
    float fs_ = 44100, dtS_ = 16000, win_ = 3300, sp_ = 0, t60_ = -1, hp_ = 0.98f, dc_ = 0.999f, walk_ = 0, tapA_ = 300, tapB_ = 480, tapC_ = 560, vol_ = 0;
    float fl_ = 0, fr_ = 0, hl_ = 0, hr_ = 0, xl_ = 0, xr_ = 0, slp_ = 0, shp_ = 0, tl_ = 0, tr_ = 0;
    float cho_ = 0, wow_ = 0, glo_ = 0, ton_ = 0, ech_ = 0, rev_ = 0.3f, siz_ = 0.6f, dam_ = 0.4f, shi_ = 0, wid_ = 1;
    Rng rng_;
};

}  // namespace wz
