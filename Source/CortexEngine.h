// FractalCortex - DSP engine (no JUCE dependency)
// Eight delay cells in a lossless feedback web, fired by transients / clock / hand,
// each with its own function (envelope + oscillator) driving FOCUS, BLOOM, BEND, SWELL.
#pragma once
#include <array>
#include <vector>
#include <cmath>
#include <cstdint>
#include <atomic>
#include <algorithm>

namespace cortex
{
constexpr int   kCells = 8;
constexpr float kPi    = 3.14159265358979f;

enum FireMode      { ModeIndex = 0, ModeRound, ModeParallel, ModeCascade, ModeCycle };
enum TriggerSource { TrigInput = 0, TrigClock, TrigBoth, TrigHand };
enum OscShape      { OscRamp = 0, OscTriangle, OscStepped, OscSmoothRandom };

// Note values in quarter notes (shared by SIZE sync and the clock)
static const char* const kNoteNames[] = { "1/64", "1/32T", "1/32", "1/16T", "1/32D", "1/16", "1/8T", "1/16D",
                                          "1/8", "1/4T", "1/8D", "1/4", "1/2T", "1/4D", "1/2", "1/2D", "1/1" };
static const double kNoteBeats[] = { 0.0625, 1.0 / 12.0, 0.125, 1.0 / 6.0, 0.1875, 0.25, 1.0 / 3.0, 0.375,
                                     0.5, 2.0 / 3.0, 0.75, 1.0, 4.0 / 3.0, 1.5, 2.0, 3.0, 4.0 };
constexpr int kNumNotes = 17;

struct Params
{
    // WEB
    float web = 0.5f, sizeMs = 250.f, decay = 0.5f, diffuse = 0.3f, color = 0.f; // color: -1 dark .. +1 bright
    bool  sizeSync = false; int sizeNote = 8;
    // STEREO
    float couple = 0.5f, skew = 0.f;
    // FUNCTIONS
    float riseMs = 8.f, fallMs = 900.f, curve = 0.f, strength = 1.f, spread = 0.3f;
    int   span = 1;              // 1..8
    int   trigger = TrigInput;
    int   clockNote = 8;
    int   mode = ModeRound;
    float sense = 0.7f;
    // TOUCH
    float focus = 1.f, bloom = 0.8f, bendSt = 0.f, osc = 0.f; int shape = OscTriangle; float rateHz = 0.5f, swell = 0.8f;
    // OUTPUT
    float mix = 0.3f, outDb = 0.f;
    bool  freeze = false, thru = false;
};

struct Transport { double bpm = 120.0, ppq = 0.0; bool playing = false, ppqValid = false; };

using Mat8 = std::array<std::array<float, kCells>, kCells>;

// ---------------------------------------------------------------- web matrix
// Built only from Givens rotations, so it is orthogonal (lossless) for every knob position:
// WEB 0 = identity (isolated echoes), 0.5 = ring permutation (cascading echoes),
// 1 = full butterfly mixing (entangled room). COUPLE rotates the left and right webs into one.
inline void rot (Mat8& m, int a, int b, float ang)
{
    const float c = std::cos (ang), s = std::sin (ang);
    for (int j = 0; j < kCells; ++j)
    {
        const float ra = m[a][j], rb = m[b][j];
        m[a][j] = c * ra - s * rb;
        m[b][j] = s * ra + c * rb;
    }
}

inline Mat8 buildWebMatrix (float webL, float webR, float couple)
{
    Mat8 m {};
    for (int i = 0; i < kCells; ++i) m[i][i] = 1.f;
    for (int h = 0; h < 2; ++h)
    {
        const float w  = h == 0 ? webL : webR;
        const float th = std::clamp (w * 2.f, 0.f, 1.f) * kPi * 0.5f;
        const float ph = std::clamp (w * 2.f - 1.f, 0.f, 1.f) * kPi * 0.25f;
        const int o = h * 4;
        rot (m, o + 0, o + 1, th); rot (m, o + 1, o + 2, th); rot (m, o + 2, o + 3, th);     // ring
        rot (m, o + 0, o + 1, ph); rot (m, o + 2, o + 3, ph);                                 // butterfly 1
        rot (m, o + 0, o + 2, ph); rot (m, o + 1, o + 3, ph);                                 // butterfly 2
    }
    const float ps = std::clamp (couple, 0.f, 1.f) * kPi * 0.25f;
    for (int i = 0; i < 4; ++i) rot (m, i, i + 4, ps);                                        // couple
    return m;
}

// fixed per-cell patterns
static const float kTimeSpread[kCells] = { 0.f, 0.57f, 0.29f, 0.86f, 0.14f, 0.71f, 0.43f, 1.f };
static const float kEnvSpread[kCells]  = { -0.6f, 0.2f, -0.2f, 0.6f, 0.4f, -0.4f, 0.0f, -0.8f };
static const float kPan[kCells]        = { -1.f, -0.55f, -0.8f, -0.3f, 1.f, 0.55f, 0.8f, 0.3f };

inline float cellTimeRatio (int i, float web) { return 1.f - (0.03f + 0.55f * std::pow (std::clamp (web, 0.f, 1.f), 1.5f)) * kTimeSpread[i]; }

// ---------------------------------------------------------------- engine
class Engine
{
public:
    // Read by the GUI (lock-free)
    std::array<std::atomic<float>, kCells> fValue {}, cellLevel {};
    std::atomic<uint32_t> fireFlashCounter[kCells] {};
    std::atomic<int>   firesTotal { 0 }, lastFired { -1 };
    std::atomic<float> energyDb { -120.f };
    // Requests from the GUI / automation
    std::atomic<uint32_t> cellFireRequest { 0 };
    std::atomic<bool> triggerRequest { false }, resetRequest { false };

    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        const int maxLen = nextPow2 ((int) (sr * 9.0f) + 8);
        for (int i = 0; i < kCells; ++i)
        {
            auto& c = cells[i];
            c.buf.assign ((size_t) maxLen, 0.f); c.mask = maxLen - 1; c.w = 0;
            c.ap1Len = std::max (2, (int) (sr * (0.0011f + 0.00023f * (float) i)));
            c.ap2Len = std::max (2, (int) (sr * (0.0031f + 0.00041f * (float) i)));
            c.ap1.assign ((size_t) c.ap1Len, 0.f); c.ap2.assign ((size_t) c.ap2Len, 0.f);
            c.ap1w = c.ap2w = 0;
            c.curDelay = sr * 0.25f; c.lpHi = c.lpLo = c.dcX = c.dcY = c.out = 0.f;
            env[i] = {}; lfo[i] = {}; lfo[i].phase = (float) i / kCells;
            lfo[i].r0 = rnd(); lfo[i].r1 = rnd();
        }
        maxDelay = (float) (maxLen - 8);
        firstBlock = true; gov = 1.f; energy = 0.f; limEnv = 0.f;
        fastEnv = slowEnv = 0.f; holdoff = 0; clockCounter = -1; internalBeats = 0.0;
        roundIdx = 0; trigCount = 0; cascadeLeft = 0; cycleCell = -1;
    }

    void process (float* L, float* R, int n, const Params& p, const Transport& t)
    {
        if (resetRequest.exchange (false))
        {
            for (auto& e : env) e = {};
            roundIdx = 0; trigCount = 0; cascadeLeft = 0; cycleCell = -1; firesTotal = 0;
        }
        handleRequests (p);

        const float blockCoef = firstBlock ? 1.f : 1.f - std::exp (-(float) n / (0.03f * sr));
        auto smooth = [&] (float& s, float target) { s += (target - s) * blockCoef; };
        smooth (sWeb, p.web); smooth (sCouple, p.couple); smooth (sSkew, p.skew);
        smooth (sDiffuse, p.diffuse); smooth (sColor, p.color); smooth (sMix, p.mix);
        smooth (sOut, std::pow (10.f, p.outDb / 20.f));
        smooth (sFreeze, p.freeze ? 1.f : 0.f);
        smooth (sTouch, p.thru ? 0.f : 1.f);
        const bool wasFirst = firstBlock;
        firstBlock = false;

        const float webL = std::clamp (sWeb + sSkew * 0.35f, 0.f, 1.f);
        const float webR = std::clamp (sWeb - sSkew * 0.35f, 0.f, 1.f);
        const Mat8 M = buildWebMatrix (webL, webR, sCouple);

        // delay targets
        double sizeSec = p.sizeSync ? kNoteBeats[std::clamp (p.sizeNote, 0, kNumNotes - 1)] * 60.0 / std::max (20.0, t.bpm)
                                    : (double) p.sizeMs * 0.001;
        sizeSec = std::clamp (sizeSec, 0.005, 4.0);
        float target[kCells];
        for (int i = 0; i < kCells; ++i)
        {
            const bool left = i < 4;
            const float sk = left ? 1.f + 0.3f * sSkew : 1.f - 0.3f * sSkew;
            target[i] = std::clamp ((float) sizeSec * sr * sk * cellTimeRatio (i, left ? webL : webR), 4.f, maxDelay * 0.45f);
            if (wasFirst) cells[i].curDelay = target[i];
        }

        // loop gain from DECAY (self-oscillates above 0.9, held by the governor)
        const float d = std::clamp (p.decay, 0.f, 1.f);
        const float gBase = d < 0.9f ? 0.985f * std::sqrt (d / 0.9f) : 0.985f + (d - 0.9f) * 0.4f;

        // diffusion / colour per side
        const float apG = std::clamp (sDiffuse, 0.f, 1.f) * 0.72f;
        const float colL = std::clamp (sColor + sSkew * 0.5f, -1.f, 1.f), colR = std::clamp (sColor - sSkew * 0.5f, -1.f, 1.f);
        const float hiCoef = 1.f - std::exp (-2.f * kPi * 2200.f / sr);
        const float loCoef = 1.f - std::exp (-2.f * kPi * 260.f / sr);
        const float dcR = 1.f - 2.f * kPi * 2.f / sr;
        const float filt = 1.f - sFreeze; // freeze: loop exactly unity, no filtering losses

        // function timing
        const float spreadAmt = std::clamp (p.spread, -1.f, 1.f);
        float riseInc[kCells], fallInc[kCells], lfoInc[kCells];
        for (int i = 0; i < kCells; ++i)
        {
            const float m = std::max (0.1f, 1.f + spreadAmt * kEnvSpread[i]);
            riseInc[i] = 1.f / std::max (1.f, p.riseMs * 0.001f * sr * m);
            fallInc[i] = 1.f / std::max (1.f, p.fallMs * 0.001f * sr * m);
            lfoInc[i]  = std::min (0.45f, p.rateHz * (1.f + 0.25f * spreadAmt * kEnvSpread[i]) / sr);
        }
        const float curveExp = 1.f + 3.f * std::abs (p.curve);

        // transient detector
        const float aFast = 1.f - std::exp (-1.f / (0.001f * sr)), rFast = 1.f - std::exp (-1.f / (0.012f * sr));
        const float aSlow = 1.f - std::exp (-1.f / (0.060f * sr));
        const float ratio = 4.f - 2.8f * std::clamp (p.sense, 0.f, 1.f);
        const float floorLin = 0.001f; // -60 dBFS
        const bool useInput = p.trigger == TrigInput || p.trigger == TrigBoth;
        const bool useClock = p.trigger == TrigClock || p.trigger == TrigBoth;
        const double div = kNoteBeats[std::clamp (p.clockNote, 0, kNumNotes - 1)];
        const double beatsPerSample = std::max (20.0, t.bpm) / 60.0 / sr;

        const float eCoef = 1.f - std::exp (-1.f / (0.05f * sr));
        const float govCoef = 1.f - std::exp (-1.f / (0.02f * sr));
        const float limRel = std::exp (-1.f / (0.08f * sr));
        const float bendSt = p.bendSt;
        const float touch = sTouch;
        float peakLevel[kCells] = {};

        for (int s = 0; s < n; ++s)
        {
            const float inL = L[s], inR = R[s];

            // ---- triggers
            bool trig = false;
            if (useInput)
            {
                const float x = std::abs (inL) + std::abs (inR);
                fastEnv += (x - fastEnv) * (x > fastEnv ? aFast : rFast);
                slowEnv += (x - slowEnv) * aSlow;
                if (holdoff > 0) --holdoff;
                else if (fastEnv > floorLin && fastEnv > slowEnv * ratio + floorLin * 0.5f) { trig = true; holdoff = (int) (0.06f * sr); }
            }
            if (useClock)
            {
                double beat;
                if (t.playing && t.ppqValid) beat = t.ppq + s * beatsPerSample;
                else { internalBeats += beatsPerSample; beat = internalBeats; }
                const long long idx = (long long) std::floor (beat / div + 1e-9);
                if (idx != clockCounter) { if (clockCounter != -1 || (t.playing && t.ppqValid)) trig = true; clockCounter = idx; }
            }
            if (trig && p.mode != ModeCycle) onTrigger (p);
            if (p.mode == ModeCycle) runCycle (p);
            else cycleCell = -1;

            // ---- functions
            float f[kCells];
            for (int i = 0; i < kCells; ++i)
            {
                auto& e = env[i];
                if (e.stage == 1)
                {
                    e.ph += riseInc[i];
                    if (e.ph >= 1.f) { e.ph = 0.f; e.stage = 2; e.val = 1.f; onPeak (i, p); }
                    else e.val = e.start + (1.f - e.start) * shapeRise (e.ph, curveExp, p.curve);
                }
                else if (e.stage == 2)
                {
                    e.ph += fallInc[i];
                    if (e.ph >= 1.f) { e.stage = 0; e.val = 0.f; }
                    else e.val = 1.f - shapeRise (e.ph, curveExp, -p.curve);
                }
                const float lf = lfoValue (i, lfoInc[i], p.shape);
                const float osc = std::clamp (p.osc, 0.f, 1.f);
                f[i] = std::clamp (p.strength * e.val * (1.f - osc) + osc * lf, 0.f, 1.f);
            }

            // ---- loop governor
            float govTarget = 1.f;
            const float rms = std::sqrt (energy);
            if (gBase > 0.97f && rms > 0.3f) govTarget = 0.3f / rms;
            gov += (govTarget - gov) * govCoef;

            // ---- read cells
            float y[kCells];
            for (int i = 0; i < kCells; ++i)
            {
                auto& c = cells[i];
                const float diff = target[i] - c.curDelay; // tape glide: pitch stays within 0.25x .. 1.75x
                c.curDelay += std::clamp (diff * 0.0004f, -0.75f, 0.75f);
                const float bend = touch * bendSt * f[i];
                const float dl = std::clamp (c.curDelay * std::exp2 (-bend / 12.f), 4.f, maxDelay);
                float v = c.read (dl);
                // diffusion: two allpasses (lossless)
                v = c.allpass (c.ap1, c.ap1w, c.ap1Len, v, apG);
                v = c.allpass (c.ap2, c.ap2w, c.ap2Len, v, apG * 0.85f);
                // colour tilt
                const float col = (i < 4 ? colL : colR) * filt;
                c.lpHi += (v - c.lpHi) * hiCoef;
                c.lpLo += (v - c.lpLo) * loCoef;
                if (col < 0.f) v = c.lpHi + (1.f + col * 0.95f) * (v - c.lpHi);
                else           v = (v - c.lpLo) + (1.f - col * 0.95f) * c.lpLo;
                // DC block 2 Hz
                const float dcOut = v - c.dcX + dcR * c.dcY; c.dcX = v; c.dcY = dcOut;
                v = v + (dcOut - v) * filt;
                y[i] = v;
            }

            // ---- feedback through the web
            float sumSq = 0.f;
            for (int i = 0; i < kCells; ++i)
            {
                float fb = 0.f;
                for (int j = 0; j < kCells; ++j) fb += M[i][j] * y[j];
                float g = gBase;
                const float bl = std::clamp (p.bloom, -1.f, 1.f) * touch;
                if (bl > 0.f) g = g + bl * f[i] * std::max (0.f, 0.997f - g);
                else          g = g * (1.f + bl * (1.f - f[i]));
                g *= gov;
                g = g + (1.f - g) * sFreeze;

                const float own = i < 4 ? inL : inR;
                const float inCh = own + (0.5f * (inL + inR) - own) * sCouple * 0.5f;
                const float send = (1.f + (f[i] - 1.f) * std::clamp (p.focus, 0.f, 1.f) * touch) * (1.f - sFreeze);
                float w = send * inCh * 0.6f + g * fb;
                if (std::abs (w) > 1.2f) w = std::tanh (w / 1.2f) * 1.2f; // safety
                cells[i].write (w);
                sumSq += y[i] * y[i];
                peakLevel[i] = std::max (peakLevel[i], std::abs (y[i]));
            }
            energy += (sumSq / kCells - energy) * eCoef;

            // ---- VCA (swell), pan, sum
            float wl = 0.f, wr = 0.f;
            const float sw = std::clamp (p.swell, 0.f, 1.f) * touch;
            for (int i = 0; i < kCells; ++i)
            {
                const float vca = 1.f + sw * (2.f * f[i] - 1.f) * 0.85f;
                const float pan = (kPan[i] * 0.5f + 0.5f) * kPi * 0.5f;
                const float v = y[i] * vca;
                wl += v * std::cos (pan); wr += v * std::sin (pan);
            }
            wl *= 0.55f; wr *= 0.55f;
            // limiter
            const float pk = std::max (std::abs (wl), std::abs (wr));
            limEnv = pk > limEnv ? pk : pk + (limEnv - pk) * limRel;
            const float lg = limEnv > 0.9f ? 0.9f / limEnv : 1.f;
            wl = softClip (wl * lg); wr = softClip (wr * lg);
            // mix + output
            const float a = sMix * kPi * 0.5f;
            const float dryG = std::cos (a), wetG = std::sin (a);
            L[s] = (inL * dryG + wl * wetG) * sOut;
            R[s] = (inR * dryG + wr * wetG) * sOut;

            for (int i = 0; i < kCells; ++i) lastF[i] = f[i];
        }

        for (int i = 0; i < kCells; ++i)
        {
            fValue[i].store (lastF[i]);
            cellLevel[i].store (peakLevel[i]);
        }
        energyDb.store (10.f * std::log10 (energy + 1e-12f));
    }

    void fireCell (int i)
    {
        i = ((i % kCells) + kCells) % kCells;
        auto& e = env[i];
        e.start = e.val; e.ph = 0.f; e.stage = 1;
        fireFlashCounter[i].fetch_add (1);
        firesTotal.fetch_add (1);
        lastFired.store (i);
    }

private:
    struct Cell
    {
        std::vector<float> buf, ap1, ap2;
        int w = 0, mask = 0, ap1w = 0, ap2w = 0, ap1Len = 2, ap2Len = 2;
        float curDelay = 0, lpHi = 0, lpLo = 0, dcX = 0, dcY = 0, out = 0;

        float read (float d) const
        {
            const float rp = (float) w - d;
            const int i = (int) std::floor (rp);
            const float t = rp - (float) i;
            const float x0 = buf[(size_t) ((i - 1) & mask)], x1 = buf[(size_t) (i & mask)];
            const float x2 = buf[(size_t) ((i + 1) & mask)], x3 = buf[(size_t) ((i + 2) & mask)];
            const float c1 = 0.5f * (x2 - x0);
            const float c2 = x0 - 2.5f * x1 + 2.f * x2 - 0.5f * x3;
            const float c3 = 0.5f * (x3 - x0) + 1.5f * (x1 - x2);
            return ((c3 * t + c2) * t + c1) * t + x1;
        }
        void write (float v) { buf[(size_t) w] = v; w = (w + 1) & mask; }
        static float allpass (std::vector<float>& b, int& wi, int len, float x, float g)
        {
            const float z = b[(size_t) wi];
            const float v = x + g * z;
            b[(size_t) wi] = v;
            wi = (wi + 1) % len;
            return z - g * v;
        }
    };
    struct Env { int stage = 0; float ph = 0, val = 0, start = 0; };
    struct Lfo { float phase = 0, r0 = 0, r1 = 0, smoothPh = 0; };

    static int nextPow2 (int v) { int p = 1; while (p < v) p <<= 1; return p; }
    static float softClip (float x) { return std::abs (x) < 0.9f ? x : std::tanh ((x - std::copysign (0.9f, x)) / 0.1f) * 0.1f + std::copysign (0.9f, x); }
    static float shapeRise (float x, float ex, float curve)
    {
        if (curve >= 0.f) return std::pow (x, ex);
        return 1.f - std::pow (1.f - x, ex);
    }
    float rnd() { rngState ^= rngState << 13; rngState ^= rngState >> 17; rngState ^= rngState << 5; return (float) (rngState & 0xffffff) / 16777215.f; }

    float lfoValue (int i, float inc, int shape)
    {
        auto& l = lfo[i];
        l.phase += inc;
        bool wrapped = false;
        if (l.phase >= 1.f) { l.phase -= 1.f; wrapped = true; }
        if (wrapped) { l.r0 = l.r1; l.r1 = rnd(); }
        switch (shape)
        {
            case OscRamp:     return l.phase;
            case OscTriangle: return 1.f - std::abs (2.f * l.phase - 1.f);
            case OscStepped:  return l.r1;
            default:          { const float k = 0.5f - 0.5f * std::cos (l.phase * kPi); return l.r0 + (l.r1 - l.r0) * k; }
        }
    }

    void handleRequests (const Params& p)
    {
        if (uint32_t req = cellFireRequest.exchange (0))
            for (int i = 0; i < kCells; ++i) if (req & (1u << i)) fireCell (i);
        if (triggerRequest.exchange (false))
        {
            if (p.mode == ModeCycle) { fireCell (cycleCell < 0 ? 0 : (cycleCell + std::max (1, p.span)) % kCells); }
            else onTrigger (p);
        }
    }

    void onTrigger (const Params& p)
    {
        const int span = std::clamp (p.span, 1, 8);
        ++trigCount;
        switch (p.mode)
        {
            case ModeIndex: fireCell (span - 1); break;
            case ModeRound: fireCell (roundIdx); roundIdx = (roundIdx + span) % kCells; break;
            case ModeParallel:
                for (int i = 0; i < kCells; ++i)
                    if ((trigCount - 1) % (1 + i * span) == 0) fireCell (i);
                break;
            case ModeCascade:
                fireCell (roundIdx); cascadeCell = roundIdx; cascadeLeft = kCells - 1;
                roundIdx = (roundIdx + 1) % kCells;
                break;
            default: break;
        }
    }

    void onPeak (int i, const Params& p)
    {
        if (p.mode == ModeCascade && cascadeLeft > 0 && i == cascadeCell)
        {
            cascadeCell = (i + std::clamp (p.span, 1, 8)) % kCells;
            --cascadeLeft;
            fireCell (cascadeCell);
        }
    }

    void runCycle (const Params& p)
    {
        if (cycleCell < 0) { cycleCell = 0; fireCell (0); return; }
        if (env[cycleCell].stage == 0 || (env[cycleCell].stage == 2 && env[cycleCell].ph > 0.5f))
        {
            cycleCell = (cycleCell + std::clamp (p.span, 1, 8)) % kCells;
            fireCell (cycleCell);
        }
    }

    float sr = 48000.f, maxDelay = 1000.f;
    std::array<Cell, kCells> cells;
    std::array<Env, kCells> env {};
    std::array<Lfo, kCells> lfo {};
    float lastF[kCells] {};
    uint32_t rngState = 0x9e3779b9u;
    bool firstBlock = true;
    float sWeb = 0.5f, sCouple = 0.5f, sSkew = 0.f, sDiffuse = 0.3f, sColor = 0.f, sMix = 0.3f, sOut = 1.f, sFreeze = 0.f, sTouch = 1.f;
    float gov = 1.f, energy = 0.f, limEnv = 0.f, fastEnv = 0.f, slowEnv = 0.f;
    int holdoff = 0;
    long long clockCounter = -1;
    double internalBeats = 0.0;
    int roundIdx = 0, trigCount = 0, cascadeLeft = 0, cascadeCell = 0, cycleCell = -1;
};
} // namespace cortex
