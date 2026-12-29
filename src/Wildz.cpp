// GreasyCratez Wildz: a synth that grows outdoors. SPDX-License-Identifier: MIT
// Copyright (c) 2026 GreasyCratez
//
// Signal flow:
//   keys -> the chord (held notes, else the last ones, else Key + Scale)
//   four layers A B C D, each either a nature source (src/wz_nature.h) or a synth source (src/wz_synth.h, 8 notes)
//     -> Color tilt -> pan -> Near (level, air absorption, its own reverb send) -> weight of the puck x Level
//   + the sky: wind that grows with Weather, rain above 55, far thunder above 80; Snow turns the rain into snow (src/wz_snow.h)
//   -> Moss (dark) -> Dew (shimmering resonators on the chord) -> Bark (crunch on top)
//   -> src/wz_space.h: Moss wow, Breeze chorus, tone, echo, long reverb with shimmer, low cut, width, volume
//   -> gentle leveller -> gentle limiter -> soft guard -> out
//
// Parameters (list, order and ids live in tools/panel.py, which writes src/wz_params.h; never reorder them):
//   0 Volume (the MPC nudges parameter 0 on every load, so it is the harmless one), then the WILD page, the four layers,
//   envelopes and filter, movement, space, and last six display values the plugin writes for the picture (rain, wind, water,
//   birds, lightning, fireflies). Nothing in the sound reads those. After them, what later versions added: Snow (0.2.0; 0 = as
//   before) and its picture.
//
// Realtime: no allocation, locks, files or logging in process(). Everything is built in the constructor.
#include "wz_params.h"
#include "wz_nature.h"
#include "wz_snow.h"
#include "wz_synth.h"
#include "wz_space.h"
#include "wz_bank.h"
#include "gc_old_state.h"

#include <cstring>
#include <atomic>
#include <memory>

using namespace wz;

class Wildz : public mpc::Plugin {
public:
    static constexpr int kVoices = 18, kSky = 3;

private:
    struct Layer {
        Nature nature;
        int src = -1;                       // what is sounding now (a change fades out first)
        float fade = 0, gain = 0, send = 0, pan = 0, tone = 0, cut = 16000;
        float lpL = 0, lpR = 0, tlL = 0, tlR = 0;
        float energy = 0;                   // for the picture
    };
    struct Core {
        Layer layer[4];
        Nature sky[kSky];
        Snow snow;
        Voice voice[kVoices];
        int vlayer[kVoices] = {};
        uint32_t stamp[kVoices] = {};
        Space space;
        Svf dew[4][2], bark[2];
    };
    std::unique_ptr<Core> c_;
    Rng rng;
    float fs = 44100;
    bool held[128] = {}, latched[128] = {};
    bool pedal = false, muted = false, snap = true;
    float wheel = 0, press = 0, bendNow = 0, lastHz = 0, keyVel = 0.8f;
    int chordPcs = 0, lastChordPcs = 0, rootPc = 0;
    uint32_t clock_ = 0;
    float natEnv = 0, limEnv = 0, limGain = 1, compEnv = 0, compGain = 1;
    static constexpr int kLook = 256;
    float look[2][kLook] = {};          // the limiter looks about 1.5 ms ahead
    int lookAt = 0, limHold = 0;
    bool wasPlaying = false;
    float lfoPhase = 0, lfoValue = 0, lfoHold = 0;
    Walk lfoWalk, driftX, driftY, breezeWalk[4], barkWalk;
    float barkPh = 0, mossL = 0, mossR = 0, skyWind = 0, skyRain = 0, skyThunder = 0, skySnow = 0;
    // the picture
    int liveClock = 0, quiet = 88200, frame = 0, birdSeen = 0, birdFrame = 0, shown[Count - kLive0] = {};
    bool snowWords = false;
    float eSnow = 0, eRain = 0, eWind = 0, eWater = 0, eBugs = 0;
    std::atomic<bool> hard{true}, soft{true};

    static mpc::PluginInfo infoForHost() {
        mpc::PluginInfo i;
        i.name = "Wildz";
        i.vendor = "GreasyCratez";
        i.isInstrument = true;
        i.uniqueId = MPC_FOURCC('W', 'l', 'd', 'z');     // == "uid" in plugin.json
        i.version = 2000;                               // 0.2.0 = X*10000 + Y*1000 + Z*10
        i.numInputs = 0;
        i.numOutputs = 2;
        i.tailSamples = 882000;
        return i;
    }
    static int pick(float x, int n) { return std::min(n - 1, std::max(0, int(x + 0.5f))); }
    static bool isSynth(int src) { return src >= kNature; }

    bool anyHeld() const { for (int i = 0; i < 128; i++) if (held[i] || latched[i]) return true; return false; }

    void makeChord(int key, int scale) {
        int pcs = 0, low = -1;
        for (int i = 0; i < 128; i++) if (held[i] || latched[i]) { pcs |= 1 << (i % 12); if (low < 0) low = i; }
        if (pcs) { lastChordPcs = pcs; rootPc = low % 12; }
        else if (lastChordPcs) pcs = lastChordPcs;
        const int sm = scaleMask(key, scale);
        if (!pcs) { pcs = 1 << key; rootPc = key; }
        int count = 0; for (int i = 0; i < 12; i++) count += (pcs >> i) & 1;
        if (count < 3) {                                      // a lone note brings its own third and fifth
            for (int d : { 7, 4, 3 }) {
                const int pc = (rootPc + d) % 12;
                if (d != 7 && !(sm & (1 << pc))) continue;
                pcs |= 1 << pc;
                if (d != 7) break;
            }
        }
        chordPcs = pcs;
    }

    // ---- voices ----------------------------------------------------------------------------------------------------
    void startVoice(int layer, int note, float vel, float from) {
        Core& k = *c_;
        int best = -1;
        for (int v = 0; v < kVoices; v++) if (k.voice[v].on && k.vlayer[v] == layer && k.voice[v].note == note) { best = v; break; }
        if (best < 0) {
            int mine = 0, oldest = -1, quietest = -1;
            for (int v = 0; v < kVoices; v++) {
                if (!k.voice[v].on) { if (best < 0) best = v; continue; }
                if (k.vlayer[v] != layer) continue;
                mine++;
                if (oldest < 0 || k.stamp[v] < k.stamp[oldest]) oldest = v;
                if (!k.voice[v].held && (quietest < 0 || k.voice[v].level() < k.voice[quietest].level())) quietest = v;
            }
            if (mine >= 8 || (best < 0 && (quietest >= 0 || oldest >= 0))) best = quietest >= 0 ? quietest : oldest;
            if (best < 0) {                                   // the pool is full of other layers: take their oldest
                best = 0;
                for (int v = 1; v < kVoices; v++) if (k.stamp[v] < k.stamp[best]) best = v;
            }
        }
        k.vlayer[best] = layer;
        k.stamp[best] = ++clock_;
        k.voice[best].start(k.layer[layer].src - kNature, note, vel, from, rng);
    }
    void noteOn(int note, float vel) {
        muted = false;
        held[note] = true; latched[note] = false;
        keyVel = vel;
        const float glide = get(kglide);
        for (int l = 0; l < 4; l++) if (isSynth(c_->layer[l].src)) startVoice(l, note, velocityOf(vel), glide > 0.5f ? lastHz : 0.0f);
        lastHz = noteHz(float(note));
    }
    float velocityOf(float v) const { const float s = clampf(get(kvelo) * 0.01f, 0, 1); return clampf(0.8f * (1 - s) + v * s, 0.02f, 1.0f); }
    void noteOff(int note) {
        if (!held[note]) return;
        held[note] = false;
        if (pedal) { latched[note] = true; return; }
        releaseNote(note);
    }
    void releaseNote(int note) { for (auto& v : c_->voice) if (v.on && v.note == note) v.release(); }
    void allOff() {
        std::fill(held, held + 128, false); std::fill(latched, latched + 128, false);
        for (auto& v : c_->voice) if (v.on) v.release();
        pedal = false;
    }
    void midi(const mpc::MidiEvent& e) {
        if (e.isNoteOn()) { noteOn(e.note() & 127, float(e.velocity()) / 127.0f); return; }
        if (e.isNoteOff()) { noteOff(e.note() & 127); return; }
        if (e.isPitchBend()) { bendNow = float(e.pitchBend()) / 8192.0f; return; }
        if (e.isAftertouch()) { press = float(e.data[1] & 127) / 127.0f; return; }
        if (!e.isController()) return;
        const int cc = e.controller(), v = e.controllerValue();
        if (cc == 1) wheel = float(v) / 127.0f;
        else if (cc == 64) {
            const bool down = v >= 64;
            if (pedal && !down) for (int i = 0; i < 128; i++) if (latched[i]) { latched[i] = false; if (!held[i]) releaseNote(i); }
            pedal = down;
        } else if (cc == 121) { bendNow = wheel = press = 0; }
        else if (cc == 123) { allOff(); muted = true; }
        else if (cc == 120) { allOff(); muted = true; for (auto& x : c_->voice) x.on = false; natEnv = std::min(natEnv, 0.15f); }
    }

    // ---- the slow things, once every TICK --------------------------------------------------------------------------------
    struct Ctl {
        float p[Count];
        float bpm = 100;
        float weather = 0, time = 0, tuned = 0, life = 0, x = 0.5f, y = 0.5f, cutoffOct = 0, panLfo = 0, pitchLfo = 0;
        float dew = 0, bark = 0, breeze = 0, moss = 0;
    };

    void slow(Ctl& s, float dt) {
        const float* p = s.p;
        auto pc = [&](int k) { return p[k] * 0.01f; };
        // the LFO
        const float before = lfoPhase;
        lfoPhase += p[klforate] * dt; lfoPhase -= std::floor(lfoPhase);
        if (lfoPhase < before) lfoHold = rng.bi();
        const int shape = pick(p[klfoshape], 4), target = pick(p[klfotarget], 8);
        const float wander = lfoWalk.step(rng, dt, 0.4f / p[klforate], 1.4f / p[klforate], 0.3f / p[klforate]) * 2 - 1;
        lfoValue = shape == 0 ? sine()(lfoPhase) : shape == 1 ? 1.0f - 4.0f * std::fabs(lfoPhase - 0.5f) : shape == 2 ? wander : lfoHold;
        const float m = target ? lfoValue * pc(klfodepth) : 0.0f;
        // the puck: where you put it, plus the drift
        const float sp = 0.15f + 3.0f * pc(kdriftspeed) * pc(kdriftspeed);
        const float dx = driftX.step(rng, dt * sp, 1.0f, 3.0f, 1.0f) * 2 - 1, dy = driftY.step(rng, dt * sp, 1.0f, 3.0f, 1.0f) * 2 - 1;
        s.x = clampf(pc(kpx) + dx * 0.7f * pc(kdrift) + (target == 1 ? m * 0.5f : 0.0f), 0.0f, 1.0f);
        s.y = clampf(pc(kpy) + dy * 0.7f * pc(kdrift) + (target == 2 ? m * 0.5f : 0.0f), 0.0f, 1.0f);
        s.cutoffOct = (target == 3 ? m * 3.0f : 0.0f) + press * 1.6f;
        s.weather = clampf(pc(kweather) + wheel * 0.6f + (target == 4 ? m * 0.5f : 0.0f), 0.0f, 1.0f);
        s.tuned = clampf(pc(ktuned) + (target == 5 ? m : 0.0f), 0.0f, 1.0f);
        s.panLfo = target == 6 ? m : 0.0f;
        s.pitchLfo = target == 7 ? m * 2.0f : 0.0f;
        s.time = pc(ktime); s.life = pc(klife);
        s.dew = clampf(pc(kdew) + press * 0.5f, 0.0f, 1.0f); s.bark = pc(kbark); s.breeze = pc(kbreeze); s.moss = pc(kmoss);
    }

    void block(Ctl& s, float* L, float* R, int n) {
        Core& k = *c_;
        const float* p = s.p;
        auto pc = [&](int i) { return p[i] * 0.01f; };
        const float dt = float(n) / fs;
        slow(s, dt);
        const int key = pick(p[kkey], 12), scale = pick(p[kscale], 6);
        makeChord(key, scale);

        // the gate of the outdoors
        const bool open = !muted && (anyHeld() || pick(p[koutdoors], 2) == 1);
        const bool waking = open && natEnv <= 0.0005f;
        const float up = std::max(0.02f, std::min(p[kattack], 4.0f)), down = std::max(0.08f, p[krelease]);
        const float was = natEnv;
        if (open) natEnv = std::min(1.0f, natEnv + dt / up);
        else { natEnv *= std::exp(-dt / (down * 0.3f)); if (natEnv < 0.0006f) natEnv = 0; }
        const float velGain = 1.0f - 0.35f * pc(kvelo) * (1.0f - keyVel);

        float farL[TICK] = {}, farR[TICK] = {};
        const float weight[4] = { (1 - s.x) * s.y, s.x * s.y, (1 - s.x) * (1 - s.y), s.x * (1 - s.y) };
        const float smooth = snap ? 1.0f : 1.0f - std::exp(-dt / 0.04f);
        const float bend = std::exp2(bendNow * p[kbend] / 12.0f + s.pitchLfo / 12.0f);
        eSnow = eRain = eWind = eWater = eBugs = 0;
        int sung = 0;
        float flashNow = 0;

        for (int l = 0; l < 4; l++) {
            Layer& y = k.layer[l];
            const int first = kLayerFirst[l], fine = kLayerFine[l];
            const int want = pick(p[first], kNature + kSynths);
            if (want != y.src) {
                if (snap || y.fade <= 0.001f || y.src < 0) {
                    for (int v = 0; v < kVoices; v++) if (k.vlayer[v] == l) k.voice[v].on = false;
                    y.src = want; y.fade = snap ? 1.0f : 0.0f;
                    if (!isSynth(want)) y.nature.start(want);
                    else for (int i = 0; i < 128; i++) if (held[i] || latched[i]) startVoice(l, i, velocityOf(keyVel), 0.0f);
                } else y.fade = std::max(0.0f, y.fade - dt / 0.03f);
            } else y.fade = std::min(1.0f, y.fade + dt / 0.06f);
            const float life = clampf(pc(first + 1) + (s.life - 0.5f), 0.0f, 1.0f), nearv = clampf(pc(first + 2), 0.0f, 1.0f);
            const float tuneL = clampf(pc(first + 3) * s.tuned, 0.0f, 1.0f);
            const float semis = float(int(std::floor(p[fine] + 0.5f))) + p[fine + 1] * 0.01f;
            const float ratio = std::exp2(semis / 12.0f) * bend;

            float a[TICK] = {}, b[TICK] = {};
            if (!isSynth(y.src)) {
                if (waking) y.nature.start(y.src);
                if (natEnv > 0 || was > 0) {
                    NCtx nc;
                    nc.fs = fs; nc.chord = chordPcs; nc.scale = scaleMask(key, scale); nc.root = rootPc;
                    nc.tuned = tuneL; nc.life = life; nc.ratio = ratio; nc.weather = s.weather; nc.time = s.time;
                    nc.gust = pc(kgust); nc.answer = pc(kanswer); nc.swell = pc(kswell);
                    y.nature.render(a, b, n, nc);
                    const float step = (natEnv - was) / float(n);
                    float g = was;
                    for (int i = 0; i < n; i++) { g += step; a[i] *= g * velGain; b[i] *= g * velGain; }
                    sung += y.nature.sung;
                    flashNow = std::max(flashNow, y.nature.flash);
                }
            } else {
                VoiceSet v;
                v.fs = fs; v.attack = p[kattack]; v.release = p[krelease]; v.decay = p[kdecay]; v.sustain = pc(ksustain);
                v.cutoff = clampf(p[kcutoff] * std::exp2(s.cutoffOct), 40.0f, 18000.0f); v.reso = pc(kreso); v.keytrack = pc(kkeytrack); v.envamt = p[kenvamt] * 0.01f;
                v.fa = p[kfattack]; v.fd = p[kfdecay]; v.fs_ = pc(kfsustain); v.fr = p[kfrelease];
                v.tone = 0; v.life = life; v.steady = clampf(tuneL * 1.34f, 0.0f, 1.0f) * (1.0f - 0.55f * s.moss); v.dist = nearv; v.ratio = ratio;
                const float glide = p[kglide] * 0.001f, gk = glide > 0.001f ? 1.0f - std::exp(-dt / (glide * 0.3f)) : 1.0f;
                for (int j = 0; j < kVoices; j++) if (k.voice[j].on && k.vlayer[j] == l) k.voice[j].render(a, b, n, v, gk, rng);
            }

            // Color, pan, Near, puck, level
            const float tone = clampf(p[fine + 3] * 0.01f, -1.0f, 1.0f);
            const float breeze = (breezeWalk[l].step(rng, dt, 1.5f, 4.0f, 1.2f) - 0.5f) * s.breeze;
            const float pan = clampf(p[fine + 2] * 0.01f + breeze * 0.9f + s.panLfo * (l & 1 ? -1.0f : 1.0f), -1.0f, 1.0f);
            const float level = pc(kLevel[l]);
            const float gain = level * level * 1.6f * std::sqrt(weight[l]) * 2.0f * (0.14f + 0.86f * nearv * std::sqrt(nearv)) * y.fade * (isSynth(y.src) ? 0.62f : 1.0f);
            const float send = (1.0f - nearv) * 1.1f + 0.1f;
            y.gain += (gain - y.gain) * smooth; y.send += (send - y.send) * smooth; y.pan += (pan - y.pan) * smooth; y.tone += (tone - y.tone) * smooth;
            y.cut += (1300.0f * std::exp2(nearv * 3.9f) - y.cut) * smooth;
            const float air = 1.0f - std::exp(-kTau * std::min(y.cut, 0.45f * fs) / fs), tk = 1.0f - std::exp(-kTau * 900.0f / fs);
            const float lo = y.tone < 0 ? 1.0f - 0.2f * y.tone : 1.0f - 0.7f * y.tone, hi = y.tone < 0 ? 1.0f + 0.9f * y.tone : 1.0f + 1.0f * y.tone;
            const float gl = y.gain * (1.0f - std::max(0.0f, y.pan) * 0.85f), gr = y.gain * (1.0f + std::min(0.0f, y.pan) * 0.85f);
            const float tgl = gPrevL[l], tgr = gPrevR[l];
            const float sl = snap ? 0.0f : (gl - tgl) / float(n), sr_ = snap ? 0.0f : (gr - tgr) / float(n);
            float cl = snap ? gl : tgl, cr = snap ? gr : tgr, e = 0;
            for (int i = 0; i < n; i++) {
                cl += sl; cr += sr_;
                y.tlL += tk * (a[i] - y.tlL); y.tlR += tk * (b[i] - y.tlR);
                const float xl = y.tlL * lo + (a[i] - y.tlL) * hi, xr = y.tlR * lo + (b[i] - y.tlR) * hi;
                y.lpL += air * (xl - y.lpL); y.lpR += air * (xr - y.lpR);
                const float ol = y.lpL * cl, orr = y.lpR * cr;
                L[i] += ol; R[i] += orr;
                farL[i] += ol * y.send; farR[i] += orr * y.send;
                e += ol * ol + orr * orr;
            }
            gPrevL[l] = gl; gPrevR[l] = gr;
            y.lpL = flush(y.lpL); y.lpR = flush(y.lpR); y.tlL = flush(y.tlL); y.tlR = flush(y.tlR);
            e /= float(2 * n);
            const int src = y.src;
            if (src == kSoftWind || src == kHowl || src == kLeaves || src == kStorm) eWind += e;
            if (src == kRain || src == kTent || src == kStorm || src == kCave) eRain += e;
            if (src >= kOcean && src <= kLake) eWater += e;
            if ((src >= kCrickets && src <= kFrogs) || src == kFire) eBugs += e;
        }

        // ---- the sky: Weather is heard whatever the layers are doing -----------------------------------------------------
        const float w = s.weather;
        const float white = clampf(pc(ksnow), 0.0f, 1.0f);          // how much of what falls is snow; it also muffles the thunder
        const float wantWind = w * w * 0.7f, wantRain = clampf((w - 0.55f) * 2.4f, 0, 1) * 1.1f * (1.0f - white), wantThunder = clampf((w - 0.8f) * 6.0f, 0, 1) * 0.9f * (1.0f - 0.8f * white);
        const float wantSnow = white * (0.3f + 0.7f * w);             // Snow up = some snow at any weather; Weather says how hard
        skySnow = wantSnow > 0 || skySnow > 1e-4f ? skySnow + (wantSnow - skySnow) * smooth : 0.0f;
        skyWind += (wantWind - skyWind) * smooth; skyRain += (wantRain - skyRain) * smooth; skyThunder += (wantThunder - skyThunder) * smooth;
        if (natEnv > 0 || was > 0) {
            NCtx nc;
            nc.fs = fs; nc.chord = chordPcs; nc.scale = scaleMask(key, scale); nc.root = rootPc;
            nc.tuned = s.tuned * 0.7f; nc.weather = w; nc.time = s.time; nc.gust = pc(kgust); nc.ratio = 1;
            const float amount[kSky] = { skyWind, skyRain, skyThunder };
            const int src[kSky] = { kSoftWind, kRain, kFarThunder };
            const float step = (natEnv - was) / float(n);
            for (int j = 0; j < kSky; j++) {
                if (amount[j] < 0.004f) continue;
                if (k.sky[j].source != src[j] || waking) k.sky[j].start(src[j]);
                float a[TICK] = {}, b[TICK] = {};
                k.sky[j].render(a, b, n, nc);
                float g = was;
                for (int i = 0; i < n; i++) { g += step; const float x = a[i] * g * amount[j], z = b[i] * g * amount[j]; L[i] += x; R[i] += z; farL[i] += x * 0.3f; farR[i] += z * 0.3f; }
                const float e = amount[j] * amount[j] * natEnv * 0.02f;
                if (j == 0 && w > 0.3f) eWind += e;
                if (j == 1) eRain += e;
                if (j == 2) flashNow = std::max(flashNow, k.sky[j].flash);
            }
            if (skySnow > 0.004f) {
                if (waking) k.snow.silence();
                float a[TICK] = {}, b[TICK] = {};
                k.snow.render(a, b, n, fs, w, pc(kgust), s.tuned, chordPcs);
                float g = was;
                for (int i = 0; i < n; i++) { g += step; const float x = a[i] * g * skySnow, z = b[i] * g * skySnow; L[i] += x; R[i] += z; farL[i] += x * 0.45f; farR[i] += z * 0.45f; }
                eSnow += skySnow * skySnow * natEnv * 0.02f;
            }
        }

        // ---- Moss: darker, a little worn ------------------------------------------------------------------------------------
        if (s.moss > 0.005f) {
            const float a = 1.0f - std::exp(-kTau * clampf(16000.0f * std::exp2(-2.8f * s.moss), 500.0f, 0.45f * fs) / fs);
            for (int i = 0; i < n; i++) { mossL += a * (L[i] - mossL); mossR += a * (R[i] - mossR); L[i] = mossL; R[i] = mossR; }
        } else if (n > 0) { mossL = L[n - 1]; mossR = R[n - 1]; }
        mossL = flush(mossL); mossR = flush(mossR);
        // ---- Dew: four glassy resonators on the chord -------------------------------------------------------------------------
        if (s.dew > 0.005f) {
            static const float base[4] = { 1320.0f, 1980.0f, 2640.0f, 3520.0f };
            for (int j = 0; j < 4; j++) { const float f = snapHz(base[j], chordPcs, 1.0f); k.dew[j][0].set(f, 90.0f, fs); k.dew[j][1].set(f * 1.0015f, 90.0f, fs); }
            const float g = 3.6f * s.dew;
            for (int i = 0; i < n; i++) {
                const float xl = L[i], xr = R[i];
                const float a = k.dew[0][0].band(xl) + k.dew[2][0].band(xl) * 0.8f + k.dew[1][1].band(xr) * 0.35f;
                const float b = k.dew[1][1].band(xr) * 0.65f + k.dew[3][1].band(xr) * 0.8f + k.dew[0][0].band(xl) * 0.2f;
                L[i] = clampf(xl + a * g, -4.0f, 4.0f); R[i] = clampf(xr + b * g, -4.0f, 4.0f);
                farL[i] += a * g * 0.8f; farR[i] += b * g * 0.8f;
            }
            for (auto& d : k.dew) { d[0].tidy(); d[1].tidy(); }
        }
        // ---- Bark: dry crunchy top with a flutter --------------------------------------------------------------------------------
        if (s.bark > 0.005f) {
            const float fl = barkWalk.step(rng, dt, 0.03f, 0.12f, 0.03f);
            barkPh += (26.0f + 22.0f * fl) * dt; barkPh -= std::floor(barkPh);
            const float am = 1.0f - s.bark * 0.6f * (0.5f + 0.5f * sine()(barkPh));
            k.bark[0].set(2300.0f, 0.7f, fs); k.bark[1].set(2300.0f, 0.7f, fs);
            const float drive = 3.0f + 40.0f * s.bark, wet = 0.9f * s.bark;
            for (int i = 0; i < n; i++) {
                const float a = k.bark[0].high(L[i]) * drive, b = k.bark[1].high(R[i]) * drive;
                L[i] += wet * (a / (1.0f + std::fabs(a)) * 0.22f + a / drive * 0.8f) * am;
                R[i] += wet * (b / (1.0f + std::fabs(b)) * 0.22f + b / drive * 0.8f) * am;
            }
            k.bark[0].tidy(); k.bark[1].tidy();
        }

        // ---- space ------------------------------------------------------------------------------------------------------------------
        static const float beats[8] = { 0.25f, 1.0f / 3, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f, 3.0f };
        SpaceSet f;
        const float night = clampf((s.time - 0.66f) * 3.0f, 0, 1);
        f.chorus = 0.75f * s.breeze; f.wow = 0.8f * s.moss; f.glow = 0.55f * s.moss;
        f.tone = clampf(p[ktone] * 0.01f - 0.12f * night, -1.0f, 1.0f);
        f.echo = pc(kecho); f.echoSamples = beats[pick(p[ketime], 8)] * 60.0f / s.bpm * fs; f.repeats = pc(krepeats); f.echoTone = pc(ketone);
        f.reverb = clampf(pc(kspace) + 0.22f * s.breeze + 0.06f * night, 0.0f, 1.0f);
        f.size = clampf(pc(ksize) + 0.25f * s.breeze, 0.0f, 1.0f); f.damp = pc(kdamp);
        f.shimmer = clampf(pc(kshimmer) + 0.45f * s.dew, 0.0f, 1.0f);
        f.width = pc(kwidth); f.lowcut = p[klowcut];
        f.predelay = p[kpredelay] * 0.001f;
        f.volume = p[kvolume] <= -39.9f ? 0.0f : std::pow(10.0f, p[kvolume] * 0.05f) * 1.9f;
        k.space.process(f, L, R, farL, farR, n);

        // a gentle leveller: a pluck or a splash far louder than the held sound is eased back (3 dB for every 4 over -17 dB)
        {
            float ms = 0;
            for (int i = 0; i < n; i++) ms += L[i] * L[i] + R[i] * R[i];
            ms /= float(2 * n);
            compEnv = flush(compEnv + (1.0f - std::exp(-float(n) / (fs * (ms > compEnv ? 0.008f : 0.25f)))) * (ms - compEnv));
            const float over = 0.02f * (1.0f + 2.5f * s.weather * s.weather);       // a storm is allowed to be bigger than a calm day
            const float want = compEnv > over ? std::pow(compEnv / over, -0.375f) : 1.0f, step = (want - compGain) / float(n);
            for (int i = 0; i < n; i++) { compGain += step; L[i] *= compGain; R[i] *= compGain; }
        }

        // a gentle limiter: it looks 1.5 ms ahead and eases plucks, pops and thunder cracks down before they arrive
        const int ahead = std::min(kLook - 1, int(0.0015f * fs));
        const float att = 1.0f - std::exp(-4.0f / float(ahead)), rel = std::exp(-1.0f / (0.10f * fs));
        for (int i = 0; i < n; i++) {
            const float a = std::max(std::fabs(L[i]), std::fabs(R[i]));
            if (a >= limEnv) { limEnv = a; limHold = ahead; }
            else if (limHold > 0) --limHold;
            else limEnv = std::max(a, limEnv * rel);
            const float g = limEnv > 0.55f ? (0.55f + (limEnv - 0.55f) * 0.12f) / limEnv : 1.0f;
            limGain = g < limGain ? limGain + att * (g - limGain) : g;
            const int from = (lookAt + kLook - ahead) % kLook;
            look[0][lookAt] = L[i]; look[1][lookAt] = R[i];
            L[i] = look[0][from] * limGain; R[i] = look[1][from] * limGain;
            lookAt = (lookAt + 1) % kLook;
        }

        // what the picture needs
        flash_ = std::max(flash_, flashNow);
        if (sung > birdSeen) birdFrame = 1;
        birdSeen = sung;
    }
    float gPrevL[4] = {}, gPrevR[4] = {}, flash_ = 0, seenRain = 0, seenWind = 0, seenWater = 0, seenBugs = 0, seenSnow = 0;

    void show(int frames, float time, float weather) {
        seenSnow = std::max(seenSnow, eSnow); seenRain = std::max(seenRain, eRain); seenWind = std::max(seenWind, eWind); seenWater = std::max(seenWater, eWater); seenBugs = std::max(seenBugs, eBugs);
        if (quiet > 0) { quiet -= frames; return; }
        if ((liveClock -= frames) > 0) return;
        liveClock = std::max(1, int(fs / 9));
        frame++;
        const bool words = get(ksnow) >= 50.0f;                       // Weather reads "Rain" or "Heavy Snow": have the host read it again
        if (words != snowWords) { snowWords = words; requestDisplayUpdate(); }
        int want[Count - kLive0] = {};
        want[ksh_snow - kLive0] = seenSnow > 2e-6f ? 1 + frame % 6 : 0;
        want[ksh_rain - kLive0] = seenRain > 2e-6f ? 1 + frame % 6 : 0;
        want[ksh_wind - kLive0] = (seenWind > 2e-6f && natEnv > 0.02f && weather > 0.02f) ? 1 + frame % 6 : 0;
        want[ksh_water - kLive0] = seenWater > 2e-6f ? 1 + (frame / 2) % 6 : 0;
        int b = 0;
        if (birdFrame > 0) { b = birdFrame; if (++birdFrame > 8) birdFrame = 0; }
        want[ksh_bird - kLive0] = natEnv > 0.02f ? b : 0;
        want[ksh_flash - kLive0] = flash_ > 0.55f ? 2 : flash_ > 0.1f ? 1 : 0;
        flash_ = 0;
        const bool night = time > 0.5f;
        want[ksh_glow - kLive0] = (seenBugs > 2e-6f && night) || (natEnv > 0.05f && time > 0.8f) ? 1 + (frame / 2) % 6 : 0;
        seenSnow = seenRain = seenWind = seenWater = seenBugs = 0;
        for (int i = 0; i < Count - kLive0; i++) {
            if (!isDisplay(kLive0 + i) || want[i] == shown[i]) continue;
            shown[i] = want[i];
            set(kLive0 + i, float(want[i]));
            notifyHostParameterChanged(kLive0 + i);
        }
    }

public:
    Wildz() : mpc::Plugin(infoForHost()), c_(std::make_unique<Core>()) {
        std::vector<float> seed(Count);
        for (int j = 0; j < Count; j++) {
            auto d = descriptor(j);
            if (isDisplay(j)) d.automatable = false;
            addParam(d);
            seed[size_t(j)] = d.def;
        }
        for (const auto& program : factoryBank) {
            std::vector<float> v = seed;
            for (int j = 0; j < program.count; j++) v[size_t(program.values[j].id)] = program.values[j].value;
            addProgram(program.name, v);
        }
        sine();
        rng.seed(0x57a1d2u);
        for (int l = 0; l < 4; l++) c_->layer[l].nature.seed(0x1234567u * uint32_t(l + 3) + 17u);
        for (int j = 0; j < kSky; j++) c_->sky[j].seed(0x7f4a7c15u * uint32_t(j + 2) + 5u);
        c_->snow.seed(0x5e0f1a2bu);
        clearAll(44100);
    }

    void clearAll(float rate) {
        Core& k = *c_;
        fs = rate;
        k.space.prepare(rate);
        for (auto& y : k.layer) { y.src = -1; y.fade = 0; y.gain = 0; y.lpL = y.lpR = y.tlL = y.tlR = 0; y.nature.silence(); }
        for (auto& s : k.sky) { s.source = -1; s.silence(); }
        k.snow.silence();
        for (auto& v : k.voice) { v.on = false; v.held = false; v.env = 0; }
        for (auto& d : k.dew) { d[0].clear(); d[1].clear(); }
        k.bark[0].clear(); k.bark[1].clear();
        std::fill(held, held + 128, false); std::fill(latched, latched + 128, false);
        pedal = false; muted = false; wheel = press = bendNow = 0; lastHz = 0; lastChordPcs = 0;
        natEnv = 0; limEnv = 0; limGain = 1; limHold = 0; compEnv = 0; compGain = 1; std::memset(look, 0, sizeof look); mossL = mossR = 0; skyWind = skyRain = skyThunder = skySnow = 0; flash_ = 0; birdFrame = 0; birdSeen = 0;
        for (int l = 0; l < 4; l++) gPrevL[l] = gPrevR[l] = 0;
        snap = true;
    }

    bool formatValue(int index, float value, std::string& out) override {
        char b[48];
        const int n = int(std::floor(value + 0.5f));
        switch (index) {
            case ktime: out = value < 17 ? "Dawn" : value < 50 ? "Noon" : value < 84 ? "Dusk" : "Night"; return true;
            case kweather:
                if (get(ksnow) >= 50.0f) { out = value < 18 ? "Flurries" : value < 40 ? "Light Snow" : value < 58 ? "Snow" : value < 80 ? "Heavy Snow" : "Blizzard"; return true; }
                out = value < 18 ? "Calm" : value < 40 ? "Breezy" : value < 58 ? "Windy" : value < 80 ? "Rain" : "Storm"; return true;
            case ksnow: if (n == 0) { out = "Off"; return true; } std::snprintf(b, sizeof b, "%s %d %%", n < 50 ? "Sleet" : "Snow", n); out = b; return true;
            case ktone: case ka_tone: case kb_tone: case kc_tone: case kd_tone:
                if (n == 0) out = "Even"; else { std::snprintf(b, sizeof b, "%s %d", n < 0 ? "Dark" : "Bright", std::abs(n)); out = b; }
                return true;
            case ka_pan: case kb_pan: case kc_pan: case kd_pan:
                if (n == 0) out = "Centre"; else { std::snprintf(b, sizeof b, "%s %d", n < 0 ? "Left" : "Right", std::abs(n)); out = b; }
                return true;
            case ka_pitch: case kb_pitch: case kc_pitch: case kd_pitch: std::snprintf(b, sizeof b, n ? "%+d st" : "0 st", n); out = b; return true;
            case ka_fine: case kb_fine: case kc_fine: case kd_fine: std::snprintf(b, sizeof b, n ? "%+d ct" : "0 ct", n); out = b; return true;
            case kbend: if (n == 0) { out = "Off"; return true; } std::snprintf(b, sizeof b, "%d st", n); out = b; return true;
            case kglide: if (n == 0) { out = "Off"; return true; } std::snprintf(b, sizeof b, "%d ms", n); out = b; return true;
            case kattack: case kfattack: if (value < 0.0995f) { std::snprintf(b, sizeof b, "%d ms", int(value * 1000 + 0.5f)); out = b; return true; } break;
            case kcutoff: if (value >= 999.5f) { std::snprintf(b, sizeof b, "%.1f kHz", double(value) / 1000.0); out = b; return true; } break;
            default: break;
        }
        if (isDisplay(index)) { out.clear(); return true; }
        const char* u = kUnit[index];
        if (!*u) return false;
        out = param(index).display(value) + " " + u;
        return true;
    }

    void prepare(double, int) override { hard.store(true, std::memory_order_release); }
    void reset() override { soft.store(true, std::memory_order_release); }

    void process(mpc::ProcessContext& ctx) override {
        if (ctx.numOutputs < 1) return;
        Ctl s;
        for (int j = 0; j < Count; j++) { const float x = get(j); s.p[j] = std::isfinite(x) ? x : param(j).def; }
        const float rate = ctx.sampleRate >= 16000 && ctx.sampleRate <= 192000 ? float(ctx.sampleRate) : 44100.0f;
        const bool h = hard.exchange(false, std::memory_order_acq_rel) || fs != rate;
        if (h) clearAll(rate);
        if (soft.exchange(false, std::memory_order_acq_rel) || h) {
            quiet = int(2 * fs); snowWords = get(ksnow) >= 50.0f; for (int& x : shown) x = -1;
            bool sounding = natEnv > 0.001f;
            for (const auto& v : c_->voice) sounding |= v.on;
            if (!sounding) { snap = true; muted = false; }
        }
        const mpc::Transport& t = ctx.transport;
        float bpm = float(t.bpm);
        if (!t.tempoValid || !(bpm >= 20 && bpm <= 400)) bpm = 100;
        s.bpm = bpm;
        const bool playing = t.valid && t.playing;
        if (playing && !wasPlaying) muted = false;
        if (!playing && wasPlaying && !anyHeld()) muted = true;           // "Always On" bows out when the song stops
        wasPlaying = playing;

        int event = 0, done = 0;
        while (done < ctx.numFrames) {
            while (event < ctx.numMidiEvents && ctx.midi[event].sampleOffset <= done) midi(ctx.midi[event++]);
            int n = std::min(TICK, ctx.numFrames - done);
            if (event < ctx.numMidiEvents) n = std::min(n, std::max(1, ctx.midi[event].sampleOffset - done));
            float l[TICK] = {}, r[TICK] = {};
            block(s, l, r, n);
            snap = false;
            for (int i = 0; i < n; i++) {
                ctx.outputs[0][done + i] = guard(l[i]);
                if (ctx.numOutputs > 1) ctx.outputs[1][done + i] = guard(r[i]);
            }
            if (!(std::fabs(l[n - 1]) < 100.0f) || !(std::fabs(r[n - 1]) < 100.0f)) { clearAll(fs); }   // something blew up: start again
            done += n;
        }
        while (event < ctx.numMidiEvents) midi(ctx.midi[event++]);
        show(ctx.numFrames, s.p[ktime] * 0.01f, s.p[kweather] * 0.01f);
    }
    static float guard(float v) {                                        // untouched up to -2.5 dB, never over 1
        const float a = std::fabs(v);
        if (!(a > 0.75f)) return a == a ? v : 0.0f;
        const float x = (std::min(a, 3.0f) - 0.75f) * 4.0f, o = 0.75f + 0.25f * (x / (1.0f + x));
        return v < 0 ? -o : o;
    }

    // for the probe
    Nature& nature(int layer) { return c_->layer[layer].nature; }
    int voicesOn() const { int n = 0; for (const auto& v : c_->voice) n += v.on; return n; }
    float gateNow() const { return natEnv; }
    int chordNow() const { return chordPcs; }
};

GC_PLUGIN_ENTRY_KEEPING(Wildz)
