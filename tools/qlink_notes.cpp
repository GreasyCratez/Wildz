// Wildz copy of briefs/rack-wave/qlink_live.cpp that also plays the keys (the shared one sends audio only, so an instrument
// is silent in it). Two-note-then-chord phrase, note off at 1.2 s, bend for --bend. Built by tools/qlink_notes.py.
// turns every Q-Linked parameter of the REAL library and listens: does the sound follow, and the value text?
//   qlink_live <plugin.dll> [--bend <index of Bend>] <param> [<param> ...]
// Eleven positions per parameter, a fresh instance each, 2 s of drums + bass + stereo chord. Tried on the load defaults first,
// then on every program until the sound follows. Prints one line per parameter: param, name, sounds, texts, where.
// Host code after the handbook's level_check.cpp (ours). SPDX-License-Identifier: MIT
#include "mpc_vst2_abi.h"
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
#include <vector>
typedef AEffect* (*EntryFn)(audioMasterCallback);
static const double SR = 48000.0; static const int BLOCK = 128; static double gPos = 0; static VstTimeInfo gTime;
static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void* ptr, float)
{
    switch (op) {
        case audioMasterVersion: return 2400;
        case audioMasterGetSampleRate: return (VstIntPtr)SR;
        case audioMasterGetBlockSize: return BLOCK;
        case audioMasterGetVendorString: case audioMasterGetProductString: if (ptr) std::strcpy((char*)ptr, "MPC 3"); return 1;
        case audioMasterGetTime:
            std::memset(&gTime, 0, sizeof gTime); gTime.sampleRate = SR; gTime.samplePos = gPos; gTime.tempo = 120.0; gTime.ppqPos = gPos / SR * 2.0;
            gTime.timeSigNumerator = 4; gTime.timeSigDenominator = 4;
            gTime.flags = kVstTempoValid | kVstPpqPosValid | kVstTimeSigValid | kVstTransportPlaying; return (VstIntPtr)&gTime;
        case audioMasterUpdateDisplay: case audioMasterIOChanged: return 1;
        default: return 0; }
}
static const int N = 96000 / BLOCK * BLOCK;
static std::vector<float> inL(N), inR(N);
static void source()
{
    unsigned rng = 1; double pk = 0, pb = 0;
    for (int i = 0; i < N; ++i) {
        const double t = i / SR, beat = std::fmod(t, 0.5), off = std::fmod(t + 0.25, 0.5);
        pk += (50 + 120 * std::exp(-beat / 0.03)) / SR; pb += (std::fmod(t, 1.0) < 0.5 ? 55.0 : 82.4) / SR;
        rng = rng * 1664525u + 1013904223u; const double nz = ((int)rng) / 2147483648.0;
        const double kick = 0.45 * std::sin(6.2831853 * pk) * std::exp(-beat / 0.15), hat = 0.10 * nz * std::exp(-off / 0.03);
        const double snare = std::fmod(t, 1.0) >= 0.5 ? 0.20 * nz * std::exp(-beat / 0.08) : 0.0;
        const double bass = 0.12 * (2 * std::fmod(pb, 1.0) - 1), a = 0.05 * (2 * std::fmod(t * 220.0, 1.0) - 1), b = 0.05 * (2 * std::fmod(t * 329.6, 1.0) - 1);
        inL[i] = (float)(kick + hat + snare + bass + a + 0.3 * b); inR[i] = (float)(kick + 0.7 * hat + snare + bass + 0.3 * a + b);
    }
}
struct Shot { std::vector<float> out; std::string text, name; };
static void send(AEffect* e, int status, int d1, int d2)
{
    VstMidiEvent m; std::memset(&m, 0, sizeof m); m.type = kVstMidiType; m.byteSize = sizeof m;
    m.midiData[0] = (char)status; m.midiData[1] = (char)d1; m.midiData[2] = (char)d2;
    VstEvents ev; std::memset(&ev, 0, sizeof ev); ev.numEvents = 1; ev.events[0] = (VstEvent*)&m;
    e->dispatcher(e, effProcessEvents, 0, 0, &ev, 0);
}
static bool render(EntryFn entry, int program, int bend, int p, float v, Shot& s)
{
    gPos = 0; AEffect* e = entry(host); if (!e) return false;
    auto d = [&](VstInt32 op, VstInt32 idx = 0, VstIntPtr val = 0, void* q = nullptr, float o = 0.0f) { return e->dispatcher(e, op, idx, val, q, o); };
    d(effOpen); d(effSetSampleRate, 0, 0, nullptr, (float)SR); d(effSetBlockSize, 0, BLOCK);
    if (program >= 0) d(effSetProgram, 0, program);
    d(effMainsChanged, 0, 1); d(effStartProcess);
    if (bend >= 0) e->setParameter(e, bend, 1.0f);
    if (p >= 0) e->setParameter(e, p, v);
    s.out.assign((size_t)N * 2, 0.0f); float ol[BLOCK], orr[BLOCK];
    for (int i = 0; i < N; i += BLOCK) {
        const int b0 = i / BLOCK, at = (int)(SR / BLOCK);
        if (b0 == 0) { send(e, 0x90, 48, 100); if (bend >= 0) send(e, 0xE0, 0, 127); }
        if (b0 == at / 2) { send(e, 0x80, 48, 0); send(e, 0x90, 60, 70); send(e, 0x90, 67, 110); }
        if (b0 == at * 6 / 5) { send(e, 0x80, 60, 0); send(e, 0x80, 67, 0); }
        float* in[2] = { &inL[i], &inR[i] }; float* o[2] = { ol, orr };
        e->processReplacing(e, in, o, BLOCK); gPos += BLOCK;
        for (int k = 0; k < BLOCK; ++k) { s.out[(size_t)(i + k) * 2] = ol[k]; s.out[(size_t)(i + k) * 2 + 1] = orr[k]; }
    }
    char b[256] = { 0 };
    if (p >= 0) { d(effGetParamDisplay, p, 0, b); s.text = b; std::memset(b, 0, sizeof b); d(effGetParamName, p, 0, b); s.name = b; }
    d(effStopProcess); d(effMainsChanged, 0, 0); d(effClose); return true;
}
static double diffDb(const std::vector<float>& a, const std::vector<float>& b)   // difference against the louder one, second half and first half together
{
    double n = 0, x = 1e-12; for (size_t i = 0; i < a.size(); ++i) { const double d = a[i] - b[i]; n += d * d; x += std::max(a[i] * a[i], b[i] * b[i]); }
    return 10 * std::log10(n / x + 1e-15);
}
int main(int argc, char** argv)
{
    if (argc < 3) return 1;
    HMODULE h = LoadLibraryA(argv[1]); if (!h) { std::printf("cannot load\n"); return 1; }
    EntryFn entry = (EntryFn)GetProcAddress(h, "VSTPluginMain"); if (!entry) return 1;
    source(); int bend = -1; std::vector<int> ps;
    for (int i = 2; i < argc; ++i) { if (!std::strcmp(argv[i], "--bend")) bend = std::atoi(argv[++i]); else ps.push_back(std::atoi(argv[i])); }
    AEffect* e = entry(host); const int programs = e ? e->numPrograms : 0; if (e) { e->dispatcher(e, effOpen, 0, 0, nullptr, 0); e->dispatcher(e, effClose, 0, 0, nullptr, 0); }
    Shot a, b; render(entry, -1, bend, -1, 0, a); render(entry, -1, bend, -1, 0, b);
    const double floorDb = diffDb(a.out, b.out); std::printf("repeat %.0f dB\n", floorDb);
    const double limit = std::max(-70.0, floorDb + 12.0); bool ok = true;
    for (int p : ps) {
        int best = 0, where = -2, texts = 0; std::string name;
        for (int prog = -1; prog < programs; ++prog) {
            std::vector<Shot> s(11); std::set<std::string> t; int moved = 0;
            // quick look first: the two ends and the middle
            render(entry, prog, bend, p, 0.0f, s[0]); render(entry, prog, bend, p, 1.0f, s[10]); render(entry, prog, bend, p, 0.5f, s[5]);
            name = s[0].name;
            if (prog >= 0 && diffDb(s[0].out, s[10].out) < limit && diffDb(s[0].out, s[5].out) < limit) continue;
            for (int i = 1; i < 10; ++i) if (i != 5) render(entry, prog, bend, p, i / 10.0f, s[i]);
            for (int i = 0; i < 11; ++i) { t.insert(s[i].text); if (i && diffDb(s[i].out, s[i - 1].out) > limit) ++moved; }
            if ((int)t.size() > texts) texts = (int)t.size();
            if (moved > best) { best = moved; where = prog; }
            if (best >= std::min(9, (int)t.size() - 1)) break;
        }
        const int need = std::max(1, std::min(9, texts - 1)); const bool good = texts >= 2 && best >= need;
        ok = ok && good;
        std::printf("%s  param %3d  %-14s sound follows %2d of %2d steps, %2d value texts, %s\n", good ? "ok  " : "LOOK", p, name.c_str(), best, std::min(10, std::max(1, texts - 1)), texts,
                    where == -1 ? "at the defaults" : where == -2 ? "NOWHERE" : ("in program " + std::to_string(where)).c_str());
    }
    return ok ? 0 : 2;
}
