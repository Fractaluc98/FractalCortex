// FractalCortex DSP test (no JUCE). Exit code 0 = all checks passed.
#include "../Source/CortexEngine.h"
#include <cstdio>
#include <random>

using namespace cortex;
static int failures = 0;
#define CHECK(cond, ...) do { if (!(cond)) { ++failures; std::printf ("FAIL: " __VA_ARGS__); std::printf ("\n"); } else { std::printf ("ok:   " __VA_ARGS__); std::printf ("\n"); } } while (0)

static const double SR = 48000.0;
static const int BS = 256;

struct Run
{
    Engine e; Params p; Transport t;
    std::vector<float> l = std::vector<float> (BS), r = std::vector<float> (BS);
    Run() { e.prepare (SR); p.mix = 1.f; p.focus = 0.f; }
    // returns peak and rms of output over `sec`, input from generator
    template <typename Gen> void go (double sec, Gen gen, float& peak, float& rms, bool& finite)
    {
        peak = 0; double sum = 0; long cnt = 0; finite = true;
        const int blocks = (int) (sec * SR / BS);
        for (int b = 0; b < blocks; ++b)
        {
            for (int i = 0; i < BS; ++i) { float x = gen(); l[(size_t) i] = x; r[(size_t) i] = x; }
            e.process (l.data(), r.data(), BS, p, t);
            for (int i = 0; i < BS; ++i)
            {
                const float a = l[(size_t) i], c = r[(size_t) i];
                if (! std::isfinite (a) || ! std::isfinite (c)) finite = false;
                peak = std::max (peak, std::max (std::abs (a), std::abs (c)));
                sum += a * a + c * c; cnt += 2;
            }
            t.ppq += BS * t.bpm / 60.0 / SR;
        }
        rms = (float) std::sqrt (sum / std::max (1L, cnt));
    }
};

static float db (float x) { return 20.f * std::log10 (x + 1e-9f); }

int main()
{
    // 1. lossless web matrix
    float worst = 0;
    for (float w = 0; w <= 1.001f; w += 0.05f)
        for (float c = 0; c <= 1.001f; c += 0.25f)
            for (float sk = -1; sk <= 1.001f; sk += 0.5f)
            {
                auto M = buildWebMatrix (std::clamp (w + sk * 0.35f, 0.f, 1.f), std::clamp (w - sk * 0.35f, 0.f, 1.f), c);
                for (int i = 0; i < kCells; ++i)
                    for (int j = 0; j < kCells; ++j)
                    {
                        float d = 0; for (int k = 0; k < kCells; ++k) d += M[i][k] * M[j][k];
                        worst = std::max (worst, std::abs (d - (i == j ? 1.f : 0.f)));
                    }
            }
    CHECK (worst < 1e-5f, "web matrix orthogonal for all WEB/COUPLE/SKEW (max err %.2e)", worst);

    std::mt19937 rng (1); std::uniform_real_distribution<float> U (-0.5f, 0.5f);
    auto noise = [&] { return U (rng); };
    auto silence = [] { return 0.f; };
    float pk, rm; bool fin;

    // 2. normal reverb decays
    {
        Run r; r.p.decay = 0.6f; r.p.web = 0.9f; r.p.sizeMs = 80; r.p.trigger = TrigHand;
        r.go (1.0, noise, pk, rm, fin);
        float pk2, rm2; bool fin2; r.go (8.0, silence, pk2, rm2, fin2);
        float pk3, rm3; bool fin3; r.go (1.0, silence, pk3, rm3, fin3);
        CHECK (fin && fin2 && fin3, "decay 0.6: output finite");
        CHECK (pk < 1.0f, "decay 0.6: peak below 0 dBFS (%.2f dB)", db (pk));
        CHECK (db (rm3) < -70.f, "decay 0.6: tail decays (%.1f dB after 9 s)", db (rm3));
    }
    // 3. self oscillation held at a steady level
    {
        Run r; r.p.decay = 1.0f; r.p.web = 0.8f; r.p.sizeMs = 120; r.p.trigger = TrigHand;
        r.go (0.5, noise, pk, rm, fin);
        float a, b, c, d; bool f1, f2; r.go (5.0, silence, a, b, f1); r.go (2.0, silence, c, d, f2);
        CHECK (f1 && f2, "self-osc: finite");
        CHECK (db (d) > -40.f && c < 1.0f, "self-osc: sustains, bounded (rms %.1f dB, peak %.1f dB)", db (d), db (c));
        CHECK (std::abs (db (d) - db (b)) < 3.f, "self-osc: steady level (%.1f vs %.1f dB)", db (b), db (d));
    }
    // 4. freeze holds
    {
        Run r; r.p.decay = 0.7f; r.p.web = 1.0f; r.p.sizeMs = 200; r.p.trigger = TrigHand; r.p.diffuse = 0.6f;
        r.go (1.5, noise, pk, rm, fin);
        r.p.freeze = true;
        float a, b, c, d; bool f1, f2; r.go (1.0, noise, a, b, f1); r.go (6.0, noise, c, d, f2);
        CHECK (f1 && f2, "freeze: finite");
        CHECK (db (d) > -30.f && std::abs (db (d) - db (b)) < 3.f, "freeze: web holds (%.1f -> %.1f dB)", db (b), db (d));
    }
    // 5. fire modes on a 1/16 clock, 120 bpm, 2 s = 16 triggers
    const char* names[] = { "INDEX", "ROUND", "PARALLEL", "CASCADE", "CYCLE" };
    for (int m = 0; m < 5; ++m)
    {
        Run r; r.p.focus = 1.f; r.p.mode = m; r.p.trigger = TrigClock; r.p.clockNote = 5; r.p.riseMs = 5; r.p.fallMs = 60;
        r.t.playing = true; r.t.ppqValid = true;
        r.go (2.0, silence, pk, rm, fin);
        const int fires = r.e.firesTotal.load();
        const bool okc = m == ModeIndex ? fires >= 15 && fires <= 17
                       : m == ModeRound ? fires >= 15 && fires <= 17
                       : m == ModeParallel ? fires > 17
                       : m == ModeCascade ? fires > 40
                       : fires > 20;
        CHECK (okc && fin, "mode %s fires %d times in 2 s", names[m], fires);
    }
    // 6. input transients fire cells
    {
        Run r; r.p.trigger = TrigInput; r.p.sense = 0.7f;
        long n = 0;
        auto clicks = [&] { const long k = n++; return (k % 24000) < 200 ? 0.8f * std::sin ((float) k * 0.3f) : 0.f; };
        r.go (2.0, clicks, pk, rm, fin);
        CHECK (r.e.firesTotal.load() >= 3 && r.e.firesTotal.load() <= 5, "transients: 4 hits -> %d fires", r.e.firesTotal.load());
    }
    // 7. WEB sweep: no level jumps
    {
        Run r; r.p.decay = 0.75f; r.p.sizeMs = 60; r.p.trigger = TrigHand;
        r.go (1.0, noise, pk, rm, fin);
        float prev = rm, maxJump = 0; bool allFin = true;
        for (int k = 0; k <= 40; ++k)
        {
            r.p.web = k / 40.f;
            r.go (0.1, noise, pk, rm, fin); allFin = allFin && fin;
            maxJump = std::max (maxJump, std::abs (db (rm) - db (prev))); prev = rm;
        }
        CHECK (allFin && maxJump < 3.f, "WEB sweep 0..1: max step %.2f dB", maxJump);
    }
    // 8. heavy modulation: bend + 2 kHz osc, cascade, self-osc
    {
        Run r; r.p.decay = 0.95f; r.p.bendSt = -12; r.p.osc = 0.6f; r.p.rateHz = 2000; r.p.shape = OscStepped;
        r.p.mode = ModeCascade; r.p.trigger = TrigClock; r.p.clockNote = 0; r.p.bloom = 1.f; r.p.swell = 1.f; r.p.couple = 1.f; r.p.skew = 1.f;
        r.go (6.0, noise, pk, rm, fin);
        CHECK (fin && pk < 1.0f, "extreme settings: finite and limited (peak %.1f dB)", db (pk));
    }
    std::printf (failures ? "\n%d FAILED\n" : "\nALL PASSED\n", failures);
    return failures ? 1 : 0;
}
