#pragma once
/*
    PingPongEngine.h
    ----------------
    Plain C++17 DSP core for the Ping-Pong Delay. It has no JUCE dependency, so it can be
    unit-tested on its own (see tests/engine_test.cpp) and reused in any framework.

    Signal flow (per sample):

        in L ─┐
              ├─► mono ─► [ delay L ] ──┬──► wet tap ─┐
        in R ─┘              ▲          │             │   ping-pong amount mixes the
                             │          ▼             ├─► two taps across L/R, then
                       fb · sat · LP · HP        [ delay R ] ─┬─► wet tap ─┘   dry/wet and output gain
                             ▲                                │
                             └──────── fb · sat · LP · HP ◄───┘

    The input enters the LEFT line only. Each line feeds the OTHER line through a high-pass,
    a low-pass and a soft clipper, so echoes alternate L, R, L, R... and get darker and
    thinner every time round.

    Real-time rules: prepare() allocates, nothing else does. No locks, no I/O in process().
*/

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace ppd
{
//==============================================================================
constexpr int    kNumDivisions    = 6;
constexpr int    kNumFeels        = 3;
constexpr double kMaxDelaySeconds = 4.9;   // 1/2 dotted at 40 BPM is 4.5 s
constexpr float  kMaxFeedback     = 0.95f; // hard ceiling, the loop can never run away

inline constexpr std::array<double, kNumDivisions> kDivisionFraction { 1.0 / 2, 1.0 / 4, 1.0 / 8, 1.0 / 16, 1.0 / 32, 1.0 / 64 };
inline constexpr std::array<double, kNumFeels>     kFeelMultiplier   { 1.0, 1.5, 2.0 / 3.0 };

/** Echo spacing in seconds: one whole note is 4 beats = 240 / BPM seconds. */
inline double delaySeconds (double bpm, int division, int feel)
{
    bpm      = std::clamp (bpm, 20.0, 400.0);
    division = std::clamp (division, 0, kNumDivisions - 1);
    feel     = std::clamp (feel, 0, kNumFeels - 1);
    return std::min (kMaxDelaySeconds, 240.0 / bpm * kDivisionFraction[(size_t) division] * kFeelMultiplier[(size_t) feel]);
}

//==============================================================================
/** One-pole parameter smoother (exponential approach). */
struct Smoother
{
    void prepare (double sampleRate, double seconds)
    {
        coef = 1.0 - std::exp (-1.0 / (seconds * sampleRate));
    }
    void snap (double v)        { cur = target = v; }
    void setTarget (double v)   { target = v; }
    double next()
    {
        cur += (target - cur) * coef;
        return cur;
    }
    /** Advance by n samples at once (used for control-rate values). */
    double advance (int n)
    {
        cur += (target - cur) * (1.0 - std::pow (1.0 - coef, (double) n));
        return cur;
    }
    double current() const { return cur; }

    double cur = 0.0, target = 0.0, coef = 0.01;
};

//==============================================================================
/** Circular buffer with 4-point cubic Hermite fractional-delay reads. */
class DelayLine
{
public:
    void prepare (int maxDelaySamples)
    {
        int size = 1;
        while (size < maxDelaySamples + 8) size <<= 1;
        buffer.assign ((size_t) size, 0.0f);
        mask     = size - 1;
        maxDelay = (double) (size - 4);
        writePos = 0;
    }
    void clear()
    {
        std::fill (buffer.begin(), buffer.end(), 0.0f);
        writePos = 0;
    }

    /** Write the newest sample. Call AFTER read() for this sample (feedback loops need it). */
    void push (float x)
    {
        buffer[(size_t) writePos] = x;
        writePos = (writePos + 1) & mask;
    }

    /** Value written `delay` samples ago (delay >= 2, may be fractional). Read before push(). */
    float read (double delay) const
    {
        delay = std::clamp (delay, 2.0, maxDelay);
        const int    i = (int) delay;
        const float  f = (float) (delay - (double) i);
        const int    base = writePos - i;

        const float y0 = buffer[(size_t) ((base + 1) & mask)]; // newer neighbour
        const float y1 = buffer[(size_t) ((base)     & mask)];
        const float y2 = buffer[(size_t) ((base - 1) & mask)];
        const float y3 = buffer[(size_t) ((base - 2) & mask)]; // older neighbour

        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }

private:
    std::vector<float> buffer;
    int    mask = 0, writePos = 0;
    double maxDelay = 0.0;
};

//==============================================================================
struct BiquadCoeffs
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
};

/** 12 dB/oct Butterworth high-pass or low-pass (RBJ cookbook). */
inline BiquadCoeffs makeButterworth (bool highPass, double freq, double sampleRate)
{
    freq = std::clamp (freq, 10.0, sampleRate * 0.45);
    const double w0 = 2.0 * 3.14159265358979323846 * freq / sampleRate;
    const double cw = std::cos (w0), sw = std::sin (w0);
    const double alpha = sw / (2.0 * 0.70710678118654752);

    double b0, b1, b2;
    if (highPass) { b0 = (1 + cw) / 2; b1 = -(1 + cw); b2 = (1 + cw) / 2; }
    else          { b0 = (1 - cw) / 2; b1 =  (1 - cw); b2 = (1 - cw) / 2; }
    const double a0 = 1 + alpha, a1 = -2 * cw, a2 = 1 - alpha;

    return { (float) (b0 / a0), (float) (b1 / a0), (float) (b2 / a0), (float) (a1 / a0), (float) (a2 / a0) };
}

struct BiquadState
{
    float z1 = 0, z2 = 0;
    float process (const BiquadCoeffs& c, float x)
    {
        const float y = c.b0 * x + z1;
        z1 = c.b1 * x - c.a1 * y + z2;
        z2 = c.b2 * x - c.a2 * y;
        return y;
    }
    void reset() { z1 = z2 = 0; }
};

/** Smooth saturator: almost perfectly linear below ~0.5, gently bounded at +-1. */
inline float softClip (float x)
{
    const float x2 = x * x;
    return x / std::sqrt (std::sqrt (1.0f + x2 * x2));
}

//==============================================================================
class PingPongEngine
{
public:
    struct Params
    {
        double bpm      = 120.0;
        int    division = 2;      // index into kDivisionFraction
        int    feel     = 0;      // 0 straight, 1 dotted, 2 triplet
        float  feedback = 0.55f;  // 0 .. 0.95
        float  mix      = 0.4f;   // 0 dry .. 1 wet
        float  pingPong = 1.0f;   // 0 mono echoes .. 1 full left/right bounce
        float  lowCutHz  = 120.0f;
        float  highCutHz = 5000.0f;
        float  outputDb  = 0.0f;
    };

    void prepare (double newSampleRate)
    {
        sampleRate = newSampleRate;
        const int maxSamples = (int) std::ceil (kMaxDelaySeconds * sampleRate) + 8;
        lineL.prepare (maxSamples);
        lineR.prepare (maxSamples);

        for (Smoother* s : { &smDelay })                                   s->prepare (sampleRate, 0.060); // glide when the note changes
        for (Smoother* s : { &smFeedback, &smWet, &smDry, &smA, &smB, &smGain }) s->prepare (sampleRate, 0.030);
        for (Smoother* s : { &smLow, &smHigh })                            s->prepare (sampleRate, 0.030);

        needsSnap = true;
        reset();
    }

    void reset()
    {
        lineL.clear();
        lineR.clear();
        for (auto* st : { &hpA, &lpA, &hpB, &lpB }) st->reset();
        needsSnap = true;
    }

    void setParams (const Params& p)
    {
        const double d = delaySeconds (p.bpm, p.division, p.feel);
        targetDelaySeconds = d;

        const double ang = (1.0 - (double) std::clamp (p.pingPong, 0.0f, 1.0f)) * 0.78539816339744831; // pi/4
        const double mix = (double) std::clamp (p.mix, 0.0f, 1.0f);

        smDelay.setTarget (d * sampleRate);
        smFeedback.setTarget (std::clamp (p.feedback, 0.0f, kMaxFeedback));
        smWet.setTarget (std::sin (mix * 1.57079632679489662));   // equal-power
        smDry.setTarget (std::cos (mix * 1.57079632679489662));
        smA.setTarget (std::cos (ang));                            // same-side tap
        smB.setTarget (std::sin (ang));                            // cross-side tap
        smGain.setTarget (std::pow (10.0, (double) p.outputDb / 20.0));
        smLow.setTarget (std::clamp ((double) p.lowCutHz, 20.0, 1000.0));
        smHigh.setTarget (std::clamp ((double) p.highCutHz, 1000.0, 20000.0));

        if (needsSnap)
        {
            for (Smoother* s : { &smDelay, &smFeedback, &smWet, &smDry, &smA, &smB, &smGain, &smLow, &smHigh })
                s->snap (s->target);
            updateFilters (true);
            needsSnap = false;
        }
    }

    /** In-place processing is allowed (in and out pointers may be equal). */
    void process (const float* inL, const float* inR, float* outL, float* outR, int numSamples)
    {
        constexpr int chunk = 32;
        int done = 0;

        while (done < numSamples)
        {
            const int m = std::min (chunk, numSamples - done);
            smLow.advance (m);
            smHigh.advance (m);
            updateFilters (false);

            for (int i = done; i < done + m; ++i)
            {
                const double d  = smDelay.next();
                const float  fb = (float) smFeedback.next();
                const float  wet = (float) smWet.next(), dry = (float) smDry.next();
                const float  a = (float) smA.next(), b = (float) smB.next();
                const float  g = (float) smGain.next();

                const float l = inL[i], r = inR[i];
                const float mono = 0.5f * (l + r);

                const float yL = lineL.read (d);
                const float yR = lineR.read (d);

                // Each line feeds the opposite one: this is the ping-pong.
                float fA = hpA.process (hpC, yL);  fA = lpA.process (lpC, fA);  fA = softClip (fA) * fb;
                float fB = hpB.process (hpC, yR);  fB = lpB.process (lpC, fB);  fB = softClip (fB) * fb;

                lineL.push (mono + fB);   // input enters the left line first
                lineR.push (fA);

                const float wetL = a * yL + b * yR;
                const float wetR = a * yR + b * yL;

                outL[i] = (l * dry + wetL * wet) * g;
                outR[i] = (r * dry + wetR * wet) * g;
            }
            done += m;
        }
    }

    double getDelaySeconds() const { return targetDelaySeconds; }

private:
    void updateFilters (bool force)
    {
        const double lo = smLow.current(), hi = smHigh.current();
        if (force || std::abs (lo - lastLow) > lastLow * 0.002 || std::abs (hi - lastHigh) > lastHigh * 0.002)
        {
            hpC = makeButterworth (true,  lo, sampleRate);
            lpC = makeButterworth (false, hi, sampleRate);
            lastLow = lo;
            lastHigh = hi;
        }
    }

    double sampleRate = 44100.0;
    double targetDelaySeconds = 0.25;
    bool   needsSnap = true;

    DelayLine lineL, lineR;
    Smoother  smDelay, smFeedback, smWet, smDry, smA, smB, smGain, smLow, smHigh;
    BiquadCoeffs hpC, lpC;
    BiquadState  hpA, lpA, hpB, lpB;
    double lastLow = 0.0, lastHigh = 0.0;
};

//==============================================================================
/** Finds note starts in the input so the UI can launch a bouncing ball for each one.
    Compares a fast envelope (about 2 ms) with a slow one (about 60 ms): a sustained tone,
    however low, never triggers it, a pluck or drum hit does. */
class OnsetDetector
{
public:
    void prepare (double sampleRate)
    {
        fastCoef = 1.0f - std::exp (-1.0f / (0.002f * (float) sampleRate));
        slowCoef = 1.0f - std::exp (-1.0f / (0.060f * (float) sampleRate));
        holdoff  = (int) (0.12 * sampleRate);
        reset();
    }
    void reset() { fast = slow = 0.0f; sinceOnset = holdoff; }

    /** Returns the number of onsets found in this block. */
    int process (const float* l, const float* r, int n)
    {
        int found = 0;
        for (int i = 0; i < n; ++i)
        {
            const float x = std::abs (0.5f * (l[i] + r[i]));
            fast += (x - fast) * fastCoef;
            slow += (x - slow) * slowCoef;
            if (sinceOnset < holdoff) ++sinceOnset;

            if (fast > 0.03f && fast > slow * 2.0f + 0.01f && sinceOnset >= holdoff)
            {
                ++found;
                sinceOnset = 0;
            }
        }
        return found;
    }

private:
    float fast = 0, slow = 0, fastCoef = 0.01f, slowCoef = 0.001f;
    int   holdoff = 5000, sinceOnset = 5000;
};

} // namespace ppd
