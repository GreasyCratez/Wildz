// Wildz probe: runs the real plugin class with no host.   build/probe <test> ...
// levels: each source alone, how loud (writes build/source_levels.txt for tools/gains.py).  sources: where each one lives in
// pitch, and event rates.  tuned: how far the sung notes are from the chord.  loop: does anything come round again.
// play: keys, pedal, bend, wheel, pressure, stop.  blend: jumps while the puck flies.  bank0..3: every program.
// pitch: Tuned, measured from the sound.  loop0..2: see below.
// stress: block sizes, rates, wild values.  speed: CPU.  demos: four WAVs.
#define GC_PLUGIN_ENTRY(X)
#define GC_PLUGIN_ENTRY_KEEPING(X)
#include "../src/Wildz.cpp"
#include <chrono>
#include <thread>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>
using E = mpc::MidiEvent;

static int fails = 0;
static E bendEv(int v) { E e; e.data[0] = 0xE0; e.data[1] = uint8_t(v & 127); e.data[2] = uint8_t((v >> 7) & 127); e.size = 3; return e; }
static void check(bool ok, const std::string& label) { if (!ok) { std::printf("FAIL %s\n", label.c_str()); fails++; } }
static double rate = 44100;
static float L[512], R[512], *out[] = { L, R };
static std::unique_ptr<Wildz> plugin;
static std::vector<float> tape;
static bool record = false;
static float biggest = 0;
static bool playing = false, haveT = false;

static void block(int n, std::initializer_list<E> ev = {}) {
    mpc::ProcessContext c;
    c.outputs = out; c.numOutputs = 2; c.numFrames = n; c.midi = ev.begin(); c.numMidiEvents = int(ev.size()); c.sampleRate = rate;
    if (haveT) { c.transport.valid = c.transport.tempoValid = true; c.transport.bpm = 90; c.transport.playing = playing; }
    plugin->process(c);
    for (int i = 0; i < n; i++) {
        if (!(std::fabs(L[i]) <= 1.0f && std::fabs(R[i]) <= 1.0f)) { check(false, "output finite and bounded"); std::exit(1); }
        biggest = std::max(biggest, std::max(std::fabs(L[i]), std::fabs(R[i])));
        if (record) { tape.push_back(L[i]); tape.push_back(R[i]); }
    }
}
static void run(double s) { for (long k = 0; k < long(s * rate); k += 128) block(128); }
static std::vector<float> capture(double s) {                       // mono
    std::vector<float> x; x.reserve(size_t(s * rate) + 128);
    for (long k = 0; k < long(s * rate); k += 128) { block(128); for (int i = 0; i < 128; i++) x.push_back(0.5f * (L[i] + R[i])); }
    return x;
}
static void fresh(int program = -1) {
    plugin.reset(new Wildz());
    plugin->prepare(rate, 512);
    if (program >= 0) plugin->setProgram(program);
    plugin->reset();
    biggest = 0;
}
static void setp(int id, float v) { plugin->set(id, v); }
static void on(int note, int vel = 100) { block(64, { E::noteOn(0, note, vel) }); }
static void off(int note) { block(64, { E::noteOff(0, note) }); }
static double db(double p) { return 10 * std::log10(p + 1e-20); }
static double rms(const std::vector<float>& x, size_t a = 0, size_t n = 0) {
    if (!n) n = x.size() - a;
    double s = 0; for (size_t i = a; i < a + n && i < x.size(); i++) s += double(x[i]) * x[i];
    return db(s / double(n));
}
static double loudness(const std::vector<float>& x) {                  // the 90th percentile of 400 ms pieces: how loud it is when it speaks
    std::vector<double> v; const size_t n = size_t(0.4 * rate);
    for (size_t a = 0; a + n <= x.size(); a += n / 2) v.push_back(rms(x, a, n));
    std::sort(v.begin(), v.end());
    return v[size_t(double(v.size() - 1) * 0.9)];
}
static void fft(std::vector<double>& re, std::vector<double>& im) {
    const size_t n = re.size();
    for (size_t i = 1, j = 0; i < n; i++) { size_t b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); } }
    for (size_t len = 2; len <= n; len <<= 1) {
        const double a = -2 * 3.14159265358979323846 / double(len), wr = std::cos(a), wi = std::sin(a);
        for (size_t i = 0; i < n; i += len) {
            double cr = 1, ci = 0;
            for (size_t k = 0; k < len / 2; k++) {
                const double ur = re[i + k], ui = im[i + k], vr = re[i + k + len / 2] * cr - im[i + k + len / 2] * ci, vi = re[i + k + len / 2] * ci + im[i + k + len / 2] * cr;
                re[i + k] = ur + vr; im[i + k] = ui + vi; re[i + k + len / 2] = ur - vr; im[i + k + len / 2] = ui - vi;
                const double t = cr * wr - ci * wi; ci = cr * wi + ci * wr; cr = t;
            }
        }
    }
}
// averaged power spectrum
static std::vector<double> spectrum(const std::vector<float>& x, size_t N = 8192) {
    std::vector<double> p(N / 2, 0.0);
    for (size_t a = 0; a + N <= x.size(); a += N / 2) {
        std::vector<double> re(N), im(N, 0.0);
        for (size_t i = 0; i < N; i++) re[i] = x[a + i] * (0.5 - 0.5 * std::cos(2 * 3.14159265358979 * double(i) / double(N)));
        fft(re, im);
        for (size_t k = 0; k < N / 2; k++) p[k] += re[k] * re[k] + im[k] * im[k];
    }
    return p;
}
// a layer alone, dry, close, no weather
static void solo(int source, float tuned = 0) {
    fresh();
    for (int id : { kb_level, kc_level, kd_level }) setp(id, 0);
    setp(ka_src, float(source)); setp(ka_level, 80); setp(ka_near, 100); setp(ka_pan, 0);
    setp(kpx, 0); setp(kpy, 100);
    for (int id : { kspace, kecho, kbreeze, kmoss, kdew, kweather, kshimmer }) setp(id, 0);
    setp(ktuned, tuned * 100); setp(kvolume, -8); setp(kattack, 0.01f); setp(klowcut, 20); setp(ktime, source >= kChorus && source <= kThrush ? 0.0f : 100.0f);
    if (source == kCicadas || source == kBees || source == kCuckoo || source == kDove) setp(ktime, 33);
    block(128);
}
static const char* name(int src) { static std::string s; s = descriptor(ka_src).choices[size_t(src)]; return s.c_str(); }

static void wav(const std::string& path) {
    FILE* f = std::fopen(path.c_str(), "wb"); if (!f) { check(false, "wav"); return; }
    uint32_t bytes = uint32_t(tape.size() * 2), sr = uint32_t(rate);
    auto u32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); }; auto u16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
    std::fwrite("RIFF", 4, 1, f); u32(36 + bytes); std::fwrite("WAVEfmt ", 8, 1, f); u32(16); u16(1); u16(2); u32(sr); u32(sr * 4); u16(4); u16(16); std::fwrite("data", 4, 1, f); u32(bytes);
    for (float s : tape) { int16_t v = int16_t(std::lround(clampf(s, -1, 1) * 32767)); std::fwrite(&v, 2, 1, f); }
    std::fclose(f);
}

static void levels() {
    FILE* f = std::fopen("build/source_levels.txt", "w");
    double lo = 99, hi = -99, slo = 99, shi = -99;
    for (int src = 0; src < kNature + kSynths; src++) {
        solo(src);
        on(60); on(64); on(67);
        auto x = capture(src < kNature ? 40.0 : 6.0);
        const double l = loudness(x);
        std::printf("%-13s loud %6.1f dB  peak %.2f\n", name(src), l, biggest);
        if (f) std::fprintf(f, "%d\t%.2f\t%.3f\n", src, l, biggest);
        if (src < kNature) { lo = std::min(lo, l); hi = std::max(hi, l); } else { slo = std::min(slo, l); shi = std::max(shi, l); }
    }
    if (f) std::fclose(f);
    std::printf("nature spread %.1f dB (%.1f .. %.1f), synth spread %.1f dB (%.1f .. %.1f)\n", hi - lo, lo, hi, shi - slo, slo, shi);
}

// every synth source up the keyboard: four-note chords at velocity 100
static void keys() {
    const int ch[4][4] = { { 36, 43, 48, 52 }, { 48, 55, 64, 71 }, { 60, 64, 67, 72 }, { 72, 76, 79, 84 } };
    for (int src = kNature; src < kNature + kSynths; src++) {
        double v[4];
        for (int c = 0; c < 4; c++) { solo(src); for (int n : ch[c]) on(n, 100); v[c] = loudness(capture(6.0)); }
        std::printf("KEYS %-13s low %6.1f  mid %6.1f  upper %6.1f  high %6.1f dB\n", name(src), v[0], v[1], v[2], v[3]);
    }
}

static void sources() {
    for (int src = 0; src < kNature; src++) {
        solo(src);
        on(60);
        auto x = capture(30.0);
        auto p = spectrum(x);
        const double bin = rate / 8192.0;
        double tot = 0, best = 0; size_t bk = 1; double acc = 0, c10 = 0, c50 = 0, c90 = 0;
        for (size_t k = 4; k < p.size(); k++) { tot += p[k]; if (p[k] > best) { best = p[k]; bk = k; } }
        for (size_t k = 4; k < p.size(); k++) { acc += p[k]; if (!c10 && acc > 0.1 * tot) c10 = double(k) * bin; if (!c50 && acc > 0.5 * tot) c50 = double(k) * bin; if (!c90 && acc > 0.9 * tot) c90 = double(k) * bin; }
        check(tot > 1e-6, std::string("sounds: ") + name(src));
        std::printf("%-13s peak %6.0f Hz   10/50/90 %% of power below %5.0f / %5.0f / %5.0f Hz   events %d\n", name(src), double(bk) * bin, c10, c50, c90, plugin->nature(0).spawned);
    }
    // cricket: pulse rate of the loudest one from the envelope
    solo(kCrickets); on(60);
    auto x = capture(20.0);
    std::vector<double> env; const int hop = int(rate / 1000);
    for (size_t a = 0; a + hop < x.size(); a += hop) { double m = 0; for (int i = 0; i < hop; i++) m = std::max(m, double(std::fabs(x[a + i]))); env.push_back(m); }
    double mean = 0; for (double v : env) mean += v; mean /= double(env.size());
    double best = -1; int lag0 = 0;
    for (int lag = 20; lag < 55; lag++) { double s = 0; for (size_t i = 0; i + lag < env.size(); i++) s += (env[i] - mean) * (env[i + lag] - mean); if (s > best) { best = s; lag0 = lag; } }
    std::printf("crickets: pulses %.1f per second (published: about 30)\n", 1000.0 / lag0);
    // ocean: the period of the swell
    solo(kOcean); on(60);
    x = capture(150.0);
    env.clear(); const int h2 = int(rate / 10);
    for (size_t a = 0; a + h2 < x.size(); a += h2) env.push_back(std::sqrt(std::pow(10, rms(x, a, h2) / 10)));
    mean = 0; for (double v : env) mean += v; mean /= double(env.size());
    best = -1;
    for (int lag = 25; lag < 160; lag++) { double s = 0; for (size_t i = 0; i + lag < env.size(); i++) s += (env[i] - mean) * (env[i + lag] - mean); s /= double(env.size() - lag); if (s > best) { best = s; lag0 = lag; } }
    std::printf("ocean: two sets of waves; strongest repeat of the swell every %.1f s (each set 7.5 to 12.5 s by design)\n", lag0 / 10.0);
}

static void tuned() {
    // every pitched event at Tuned 100 must sit on the chord or the scale; the worst miss in cents
    const int mask = scaleMask(0, 0) | 0x091;
    for (int src : { kCreek, kCave, kChorus, kBlackbird, kOwl, kDove, kLoon, kGull, kCrickets, kFrogs, kWolves, kWhale, kRain }) {
        double worst[2] = { 0, 0 }, mean[2] = { 0, 0 };
        for (int t = 0; t < 2; t++) {
            solo(src, float(t));
            on(60); on(64); on(67);
            int n = 0, seen = 0;
            for (long k = 0; k < long(40 * rate); k += 128) {
                block(128);
                Nature& N = plugin->nature(0);
                while (seen < N.lastN) {
                    if (N.lastN - seen > 8) seen = N.lastN - 8;
                    const float hz = N.lastHz[seen++ & 7];
                    const double c = std::fabs(1200 * std::log2(snapHz(hz, mask, 1.0f) / hz));
                    worst[t] = std::max(worst[t], c); mean[t] += c; n++;
                }
            }
            mean[t] /= std::max(1, n);
        }
        std::printf("%-13s off the notes: Tuned 0 mean %5.1f ct   Tuned 100 mean %4.1f ct, worst %4.1f ct\n", name(src), mean[0], mean[1], worst[1]);
        check(worst[1] < 3.0, std::string("tuned on the notes: ") + name(src));
    }
    // and by ear's measure: how much of the sound lies within 35 cents of a chord note
    for (int src : { kSoftWind, kHowl, kLeaves, kRain, kOcean, kCreek, kCave, kBlackbird, kCrickets, kCicadas, kBees, kFire }) {
        double share[2];
        for (int t = 0; t < 2; t++) {
            solo(src, float(t)); on(60); on(64); on(67);
            auto p = spectrum(capture(25.0), 16384);
            double in = 0, all = 0;
            for (size_t k = 30; k < p.size() / 2; k++) {
                const float hz = float(double(k) * rate / 16384.0);
                const double c = std::fabs(1200 * std::log2(snapHz(hz, mask, 1.0f) / hz));
                all += p[k]; if (c < 35) in += p[k];
            }
            share[t] = in / all;
        }
        std::printf("%-13s power near the notes: %3.0f %% untuned, %3.0f %% tuned\n", name(src), share[0] * 100, share[1] * 100);
    }
}

// 130 s of every nature source (in three parts that run side by side): the loudest 3 s of the first half minute, matched
// against every later moment of the waveform. A loop would read near 1.
static void loop(int part) {
    for (int src = part; src < kNature; src += 3) {
        solo(src); on(60);
        auto x = capture(130.0);
        std::vector<double> cum(x.size() + 1, 0.0); for (size_t i = 0; i < x.size(); i++) cum[i + 1] = cum[i] + double(x[i]) * x[i];
        const size_t W = size_t(3 * rate);
        size_t a = size_t(2 * rate);
        for (size_t t = a; t <= size_t(30 * rate); t += size_t(rate) / 4) if (cum[t + W] - cum[t] > cum[a + W] - cum[a]) a = t;
        size_t N = 1; while (N < x.size() + W) N <<= 1;
        std::vector<double> re(N, 0.0), im(N, 0.0), tr(N, 0.0), ti(N, 0.0);
        for (size_t i = 0; i < x.size(); i++) re[i] = x[i];
        for (size_t i = 0; i < W; i++) tr[i] = x[a + i];
        fft(re, im); fft(tr, ti);
        for (size_t k = 0; k < N; k++) { const double r = re[k] * tr[k] + im[k] * ti[k], j = im[k] * tr[k] - re[k] * ti[k]; re[k] = r; im[k] = -j; }
        fft(re, im);
        const double e0 = cum[a + W] - cum[a];
        double best = 0; size_t at = 0;
        for (size_t lag = a + W; lag + W <= x.size(); lag++) {
            const double e1 = cum[lag + W] - cum[lag];
            if (e1 < 0.2 * e0) continue;
            const double c = re[lag] / double(N) / std::sqrt(e0 * e1 + 1e-30);
            if (c > best) { best = c; at = lag - a; }
        }
        std::printf("LOOP %-13s best match with a later moment %.3f (%.1f s later)\n", name(src), best, double(at) / rate);
        check(e0 > 1e-4, std::string("sounds: ") + name(src));
        check(best < 0.5, std::string("no loop: ") + name(src));
    }
}

// Tuned, heard: the pitch is read from the rendered sound, not from the engine.
// A frame's pitch is its strongest partial (Hann window, parabolic fit). A held call ("dwell") is a run of frames that stay
// within 25 cents of their own mean for 60 ms or more (150 ms for the slow callers: owl, dove, loon, wolves, whale, whose
// glides would otherwise cut into 60 ms slices that pass for notes), standing 12 dB over the frame's average and within 30 dB of the
// loudest; its pitch is the power-weighted mean. Drips and bubbles are too short to dwell: for those the pitch is read at
// the loudest instant of each strike. Cents are to the nearest note of the chord (C E G) or the scale.
static void pitch() {
    const int mask = scaleMask(0, 0) | 0x091;
    for (int src : { kBlackbird, kChorus, kOwl, kDove, kLoon, kGull, kCrickets, kFrogs, kWolves, kWhale, kCave, kCreek }) {
        const bool strike = src == kCave || src == kCreek;
        const bool low = src == kOwl || src == kDove || src == kLoon || src == kWolves || src == kWhale;
        double med[2], p90[2]; int count[2];
        for (int t = 0; t < 2; t++) {
            solo(src, float(t)); on(60); on(64); on(67);
            auto x = capture(120.0);
            const size_t N = low ? 4096 : 2048, hop = N / 8;
            const size_t k0 = size_t((src == kCave || src == kCreek ? 300.0 : 90.0) * double(N) / rate), k1 = size_t(9000.0 * double(N) / rate);
            std::vector<double> f, pw, tonal;
            std::vector<double> re(N), im(N), m(k1 + 2);
            for (size_t a = 0; a + N <= x.size(); a += hop) {
                for (size_t i = 0; i < N; i++) { re[i] = x[a + i] * (0.5 - 0.5 * std::cos(2 * 3.14159265358979 * double(i) / double(N))); im[i] = 0; }
                fft(re, im);
                double mean = 0; size_t b = k0;
                for (size_t k = k0 - 1; k <= k1 + 1; k++) { m[k] = re[k] * re[k] + im[k] * im[k]; }
                for (size_t k = k0; k <= k1; k++) { mean += m[k]; if (m[k] > m[b]) b = k; }
                mean /= double(k1 - k0 + 1);
                const double l = std::log(m[b - 1] + 1e-30), c = std::log(m[b] + 1e-30), r = std::log(m[b + 1] + 1e-30);
                const double d = l - 2 * c + r, off = std::fabs(d) > 1e-12 ? 0.5 * (l - r) / d : 0.0;
                f.push_back((double(b) + off) * rate / double(N)); pw.push_back(m[b]); tonal.push_back(m[b] / (mean + 1e-30));
            }
            double top = 0; for (double v : pw) top = std::max(top, v);
            auto ok = [&](size_t i) { return pw[i] > top * 1e-3 && tonal[i] > 16.0; };
            auto miss = [&](double hz) { return std::fabs(1200 * std::log2(snapHz(float(hz), mask, 1.0f) / hz)); };
            std::vector<double> c;
            if (strike) {
                const size_t half = N / hop / 2;
                for (size_t i = half; i + half < f.size(); i++) {
                    bool peak = ok(i);
                    for (size_t j = i - half; peak && j <= i + half; j++) if (pw[j] > pw[i]) peak = false;
                    if (peak) c.push_back(miss(f[i]));
                }
            } else {
                const size_t need = std::max<size_t>(3, size_t((low ? 0.15 : 0.06) * rate / double(hop)));
                for (size_t i = 0; i < f.size();) {
                    if (!ok(i)) { i++; continue; }
                    double sum = std::log2(f[i]) * pw[i], w = pw[i], mean = std::log2(f[i]); size_t j = i + 1;
                    for (; j < f.size() && ok(j) && std::fabs(1200 * (std::log2(f[j]) - mean)) < 25; j++) { sum += std::log2(f[j]) * pw[j]; w += pw[j]; mean = sum / w; }
                    if (j - i >= need) { c.push_back(miss(std::exp2(mean))); i = j; } else i++;
                }
            }
            std::sort(c.begin(), c.end());
            count[t] = int(c.size());
            med[t] = c.empty() ? 999 : c[c.size() / 2]; p90[t] = c.empty() ? 999 : c[size_t(double(c.size() - 1) * 0.9)];
        }
        std::printf("PITCH %-13s heard off the notes: Tuned 0 median %4.1f p90 %4.1f ct (%d)   Tuned 100 median %4.1f p90 %4.1f ct (%d)\n",
                    name(src), med[0], p90[0], count[0], med[1], p90[1], count[1]);
        check(count[1] >= 10 && med[1] <= 15.0, std::string("heard in tune: ") + name(src));
    }
}

static void play() {
    // silence with no key, sound soon after one, then a polite end
    fresh(0);
    auto x = capture(1.0); check(rms(x) < -90, "silent before a key");
    on(60); on(67);
    x = capture(2.0); check(rms(x) > -40, "program 0 sounds within two seconds");
    std::printf("program 0: first 2 s %.1f dB\n", rms(x));
    off(60); off(67);
    run(20); x = capture(1.0); check(rms(x) < -60, "fades after the keys are let go");
    std::printf("20 s after the last key: %.1f dB\n", rms(x));
    // sustain holds, then releases
    fresh(0); block(64, { E::cc(0, 64, 127) }); on(60); off(60); run(3); check(plugin->gateNow() > 0.9f, "sustain holds the outdoors");
    block(64, { E::cc(0, 64, 0) }); run(20); check(plugin->gateNow() == 0 && plugin->voicesOn() == 0, "sustain up lets go");
    // Always On keeps going without a key, until All Notes Off or the song stops
    fresh(); setp(koutdoors, 1); x = capture(3); check(rms(x) > -45, "Always On sings with no key");
    block(64, { E::cc(0, 123, 0) }); run(15); x = capture(1); check(rms(x) < -55, "All Notes Off quiets Always On");
    fresh(); setp(koutdoors, 1); haveT = true; playing = true; run(2); playing = false; run(16); x = capture(1);
    check(rms(x) < -55, "stop quiets Always On"); playing = true; x = capture(3); check(rms(x) > -45, "start wakes it"); haveT = false; playing = false;
    // pitch bend moves a synth note
    auto pitch = [&](int bend) {
        solo(31 + 13); setp(kcutoff, 16000); setp(kkeytrack, 0);
        if (bend >= 0) block(64, { bendEv(bend) });
        on(69); run(1.0); auto p = spectrum(capture(1.0), 32768); size_t b = 8; for (size_t k = 8; k < 2000; k++) if (p[k] > p[b]) b = k;
        return double(b) * rate / 32768.0;
    };
    const double flat = pitch(-1), bent = pitch(16383);
    std::printf("round sub A: %.1f Hz, bent fully up %.1f Hz\n", flat, bent);
    check(bent / flat > 1.08 && bent / flat < 1.16, "pitch bend, 2 semitones");
    // mod wheel: weather; aftertouch: dew
    fresh(0); on(60); run(4); const double calm = rms(capture(6));
    block(64, { E::cc(0, 1, 127) }); run(4); const double storm = rms(capture(6));
    std::printf("mod wheel: %.1f -> %.1f dB\n", calm, storm);
    check(std::fabs(storm - calm) > 0.5, "mod wheel brings weather");
    solo(31); on(60); run(3); auto a1 = spectrum(capture(3)); E at; at.data[0] = 0xD0; at.data[1] = 127; at.size = 2;
    block(64, { at }); run(2); auto a2 = spectrum(capture(3));
    double h1 = 0, h2 = 0; for (size_t k = 900; k < 2200; k++) { h1 += a1[k]; h2 += a2[k]; }
    std::printf("aftertouch: top end %+.1f dB\n", db(h2 / h1)); check(h2 > h1 * 1.2, "aftertouch adds Dew");
    // source change while held: no click, and the new one sounds
    solo(31); on(60); run(2); float prev = 0, jump = 0;
    for (int k = 0; k < 600; k++) { if (k == 100) setp(ka_src, 38); if (k == 350) setp(ka_src, 8); block(128); for (int i = 0; i < 128; i++) { jump = std::max(jump, std::fabs(L[i] - prev)); prev = L[i]; } }
    std::printf("source change while held: biggest step %.3f (peak %.3f)\n", jump, biggest); check(jump < 0.2f, "no click on source change");
    // 40 keys at once
    fresh(0); for (int n = 30; n < 70; n++) on(n, 127); run(2); check(plugin->voicesOn() <= Wildz::kVoices, "voices bounded");
    std::printf("40 keys: peak %.2f, voices %d\n", biggest, plugin->voicesOn());
}

static void blend() {
    auto worst = [&](bool move) {
        fresh(); for (int id : { ka_src, kb_src, kc_src, kd_src }) setp(id, 44);      // four round subs: any jump shows
        for (int id : { kc_level, kd_level, ka_level, kb_level }) setp(id, 70);
        setp(kspace, 0); setp(kecho, 0); setp(kweather, 0); setp(kattack, 0.5f); setp(kbreeze, 0); setp(kmoss, 0);
        on(57); run(2);
        float prev = 0, jump = 0; Rng g;
        for (int k = 0; k < 2000; k++) {
            if (move && k % 3 == 0) { setp(kpx, g.uni() * 100); setp(kpy, g.uni() * 100); }
            if (move && k % 41 == 0) { setp(kb_level, g.uni() * 100); setp(ka_near, g.uni() * 100); setp(kc_pan, g.bi() * 100); }
            block(128); for (int i = 0; i < 128; i++) { jump = std::max(jump, std::fabs(L[i] - prev)); prev = L[i]; }
        }
        return jump;
    };
    const float still = worst(false), moving = worst(true);
    std::printf("biggest sample step: still %.4f, puck and knobs flying %.4f\n", still, moving);
    check(moving < 0.08f, "no clicks while blending");
}

// the low chord, as the separate level tool plays it: C2 G2 C3 E3 at velocity 100 held 8 s; the
// loudest 400 ms of stereo power
static double lowChord(int program, float& peak) {
    fresh(program);
    std::vector<double> en;
    for (long b = 0; b < long(8.5 * rate / 128); b++) {
        if (b == long(0.5 * rate / 128)) block(128, { E::noteOn(0, 36, 100), E::noteOn(0, 43, 100), E::noteOn(0, 48, 100), E::noteOn(0, 52, 100) });
        else block(128);
        double s = 0; for (int k = 0; k < 128; k++) s += (double(L[k]) * L[k] + double(R[k]) * R[k]) / 2;
        en.push_back(s / 128);
    }
    const size_t W = size_t(0.4 * rate / 128); double s = 0, best = 0;
    for (size_t k = 0; k < en.size(); k++) { s += en[k]; if (k >= W) s -= en[k - W]; best = std::max(best, s / double(W)); }
    peak = biggest;
    return db(best);
}

static void bank(int part) {
    const int total = int(sizeof(factoryBank) / sizeof(factoryBank[0]));
    FILE* f = std::fopen(("build/levels" + std::to_string(part) + ".txt").c_str(), "w");
    const char* from = std::getenv("FROM");                              // FROM=48: only the programs a new version adds
    for (int i = part; i < total; i += 4) {
        if (from && i < std::atoi(from)) continue;
        fresh(i);
        on(48, 127); on(55, 127); on(64, 127); on(71, 127);
        std::vector<float> x, l, r;
        for (long k = 0; k < long(14 * rate); k += 128) { block(128); for (int j = 0; j < 128; j++) { x.push_back(0.5f * (L[j] + R[j])); l.push_back(L[j]); r.push_back(R[j]); } }
        const double v = loudness(x), bal = rms(l, size_t(rate)) - rms(r, size_t(rate));
        const float peak = biggest;
        off(48); off(55); off(64); off(71);
        for (int s = 0; s < 45; s++) run(1.0);
        const double tail = rms(capture(1.0));
        float lowPeak = 0;
        const bool always = plugin->get(koutdoors) > 0.5f;
        const double low = lowChord(i, lowPeak);
        check(low >= -23.0 && low <= -14.0, std::string("low chord -23 to -14 dB: ") + factoryBank[i].name);
        check(lowPeak <= 0.9f, std::string("low chord peak under 0.9: ") + factoryBank[i].name);
        std::printf("%-24s low chord %6.1f dB\n", factoryBank[i].name, low);
        std::printf("%-24s %6.1f dB  peak %.2f  L-R %+4.1f  after 45 s %6.1f\n", factoryBank[i].name, v, peak, bal, tail);
        if (f) std::fprintf(f, "LEVEL\t%s\t%.2f\t%.4f\t%.2f\n", factoryBank[i].name, v, peak, low);
        check(v >= -26.0, std::string("loud enough (-26 dB): ") + factoryBank[i].name);
        check(peak <= 0.9f, std::string("peak under 0.9: ") + factoryBank[i].name);
        check(std::fabs(bal) < 4.0, std::string("balanced: ") + factoryBank[i].name);
        if (!always) check(tail < -55, std::string("fades: ") + factoryBank[i].name);
    }
    if (f) std::fclose(f);
}

// the sky alone: what falls at each Weather, as rain and as snow
static void snow() {
    double lev[2][4]; const float wx[4] = { 10, 35, 65, 95 };
    for (int s = 0; s < 2; s++) for (int k = 0; k < 4; k++) {
        fresh(0); for (int l = 0; l < 4; l++) setp(kLevel[l], 0);
        setp(kdew, 0); setp(kecho, 0); setp(kattack, 0.02f); setp(kweather, wx[k]); setp(ksnow, s ? 100.0f : 0.0f);
        on(60); run(1); const auto x = capture(9); lev[s][k] = rms(x);
        std::string word; plugin->formatValue(kweather, wx[k], word);
        const auto sp = spectrum(x); double lo = 0, hi = 0; for (size_t i = 1; i < sp.size(); i++) (double(i) / double(sp.size()) < 0.18 ? lo : hi) += sp[i];
        std::printf("sky alone, weather %2.0f %-10s %-10s %6.1f dB, highs %5.1f dB\n", wx[k], s ? "snow" : "no snow", word.c_str(), lev[s][k], 10 * std::log10(hi / (lo + 1e-20) + 1e-20));
        check(biggest < 0.9f, "sky peak");
    }
    check(lev[1][0] > lev[0][0] + 6, "snow falls even on a calm day");
    check(lev[1][3] > lev[1][0] + 4, "a blizzard is louder than flurries");
    check(lev[1][3] < lev[0][3] + 3, "a blizzard is no louder than a storm");
    // turning the knob: smooth, and gone again at 0
    fresh(0); setp(kweather, 70); on(60); run(3); setp(ksnow, 100); run(2); setp(ksnow, 0); run(3);
    std::string w; plugin->formatValue(kweather, 70, w); check(w == "Rain", "back to rain");
}

static void stress() {
    Rng g; g.seed(99);
    for (double sr : { 44100.0, 48000.0, 96000.0 }) {
        rate = sr; fresh(0);
        for (int k = 0; k < 2500; k++) {
            const int n = 1 + g.pick(512);
            if (g.uni() < 0.3f) { const int id = g.pick(8) ? g.pick(kLive0) : int(ksnow); const auto& d = plugin->param(id); plugin->setNormalised(id, g.uni() < 0.3f ? float(g.pick(2)) : g.uni()); (void)d; }
            if (g.uni() < 0.01f) plugin->setProgram(g.pick(plugin->numPrograms()));
            const float u = g.uni();
            if (u < 0.08f) block(n, { E::noteOn(0, 20 + g.pick(100), 1 + g.pick(127)) });
            else if (u < 0.14f) block(n, { E::noteOff(0, 20 + g.pick(100)) });
            else if (u < 0.16f) block(n, { E::cc(0, g.uni() < 0.5f ? 64 : 1, g.pick(128)) });
            else if (u < 0.17f) block(n, { bendEv(g.pick(16384)) });
            else block(n);
        }
        setp(kcutoff, NAN); setp(ka_near, INFINITY); setp(klforate, -1e9f); run(1);
        std::printf("stress %.0f Hz: finite, peak %.2f\n", sr, biggest);
    }
    rate = 44100;
}

static void speed() {
    auto cost = [&](double seconds) {                               // the best of five pieces: other programs on this PC do not count
        run(3);
        double best = 1e9;
        for (int k = 0; k < 5; k++) {
            const auto t0 = std::chrono::steady_clock::now();
            run(seconds / 5);
            best = std::min(best, 500.0 * std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() / seconds);
        }
        return best;
    };
    // over 4 %: again a little later, up to twelve times. A plugin that is really that dear stays there, a busy PC does not
    auto sure = [&](double seconds, auto&& start) {
        double c = 1e9;
        for (int k = 0; k < 12 && c > 4.0; k++) { if (k) std::this_thread::sleep_for(std::chrono::milliseconds(150)); start(); c = std::min(c, cost(seconds)); }
        return c;
    };
    fresh(); const int four[4] = { kStorm, kChorus, kBees, kCrickets };
    for (int l = 0; l < 4; l++) { setp(kLayerFirst[l], float(four[l])); setp(kLevel[l], 80); }
    setp(kweather, 100); setp(kbark, 60); setp(kdew, 60); setp(kbreeze, 60); setp(kmoss, 40); setp(ktuned, 100);
    on(48); on(55); on(64);
    std::printf("CPU, four nature layers + storm sky + all macros: %.2f %% of one core\n", cost(30));
    double worst = 0; std::string who;
    for (int i = 0; i < int(sizeof(factoryBank) / sizeof(factoryBank[0])); i++) {
        const double c = sure(4, [&] { fresh(i); for (int n : { 36, 43, 52, 55, 59, 62, 64, 71 }) on(n, 110); });
        if (c > worst) { worst = c; who = factoryBank[i].name; }
    }
    std::printf("CPU, worst program with eight keys (%s): %.2f %%\n", who.c_str(), worst);
    const double synth = sure(4, [&] {
        fresh(); for (int l = 0; l < 4; l++) { setp(kLayerFirst[l], 34); setp(kLevel[l], 80); }
        for (int n : { 36, 43, 52, 55, 59, 62, 64, 71 }) on(n, 110);
    });
    std::printf("CPU, every synth voice in use: %.2f %%\n", synth);
    check(worst <= 6.0 && synth <= 6.0, "CPU 6 %");
}

static void demos() {
    const int pick[4] = { 0, 30, 18, 24 };
    const char* nm[4] = { "1-dawn", "2-shore", "3-night", "4-storm" };
    system("mkdir build\\demos 2>nul");
    for (int i = 0; i < 4; i++) {
        const int total = int(sizeof(factoryBank) / sizeof(factoryBank[0]));
        fresh(std::min(pick[i], total - 1)); tape.clear(); record = true;
        const int chords[4][3] = { { 48, 55, 64 }, { 45, 57, 60 }, { 41, 53, 57 }, { 43, 55, 62 } };
        for (int c = 0; c < 4; c++) { for (int n : chords[c]) on(n, 90); run(5.5); for (int n : chords[c]) off(n); run(0.5); }
        run(6); record = false;
        wav(std::string("build/demos/wildz-") + nm[i] + ".wav");
        std::printf("demo %s: %s\n", nm[i], factoryBank[std::min(pick[i], total - 1)].name);
    }
}

int main(int argc, char** argv) {
    for (int a = 1; a < argc; a++) {
        const std::string t = argv[a];
        if (t == "levels") levels();
        else if (t == "keys") keys();
        else if (t == "sources") sources();
        else if (t == "tuned") tuned();
        else if (t.rfind("loop", 0) == 0) loop(t.back() - '0');
        else if (t == "pitch") pitch();
        else if (t == "play") play();
        else if (t == "blend") blend();
        else if (t.rfind("bank", 0) == 0) bank(t.back() - '0');
        else if (t == "snow") snow();
        else if (t == "stress") stress();
        else if (t == "speed") speed();
        else if (t == "demos") demos();
    }
    if (!fails) std::printf("all checks passed\n");
    return fails ? 1 : 0;
}
