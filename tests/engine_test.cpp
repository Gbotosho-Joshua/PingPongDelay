// Standalone DSP checks for PingPongEngine. No JUCE needed:
//   g++ -std=c++17 -O2 -I Source tests/engine_test.cpp -o engine_test && ./engine_test
#include "PingPongEngine.h"

#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace ppd;

static int failures = 0;
static void check (bool ok, const std::string& what)
{
    std::printf ("  [%s] %s\n", ok ? "PASS" : "FAIL", what.c_str());
    if (! ok) ++failures;
}

struct Result { std::vector<float> l, r; };

static Result run (const PingPongEngine::Params& p, const std::vector<float>& in, double sr, int blockSize = 256)
{
    PingPongEngine e;
    e.prepare (sr);
    e.setParams (p);
    Result out { std::vector<float> (in.size()), std::vector<float> (in.size()) };
    for (size_t pos = 0; pos < in.size(); pos += (size_t) blockSize)
    {
        const int n = (int) std::min<size_t> ((size_t) blockSize, in.size() - pos);
        e.setParams (p);
        e.process (in.data() + pos, in.data() + pos, out.l.data() + pos, out.r.data() + pos, n);
    }
    return out;
}

static int peakIndex (const std::vector<float>& x, int from, int to)
{
    int best = from;
    for (int i = from; i < to && i < (int) x.size(); ++i)
        if (std::abs (x[(size_t) i]) > std::abs (x[(size_t) best])) best = i;
    return best;
}

int main()
{
    std::printf ("Delay formula\n");
    check (std::abs (delaySeconds (120, 2, 0) - 0.250) < 1e-9,  "1/8  @ 120 BPM = 250 ms");
    check (std::abs (delaySeconds (120, 1, 0) - 0.500) < 1e-9,  "1/4  @ 120 BPM = 500 ms (one beat)");
    check (std::abs (delaySeconds (120, 0, 0) - 1.000) < 1e-9,  "1/2  @ 120 BPM = 1000 ms");
    check (std::abs (delaySeconds (120, 5, 0) - 0.03125) < 1e-9, "1/64 @ 120 BPM = 31.25 ms");
    check (std::abs (delaySeconds (120, 2, 1) - 0.375) < 1e-9,  "1/8 dotted @ 120 BPM = 375 ms");
    check (std::abs (delaySeconds (120, 2, 2) - 1.0 / 6.0) < 1e-9, "1/8 triplet @ 120 BPM = 166.7 ms");
    check (delaySeconds (40, 0, 1) <= kMaxDelaySeconds,         "slowest tempo stays inside the buffer");

    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        std::printf ("Ping-pong timing at %.0f Hz\n", sr);
        PingPongEngine::Params p;
        p.division = 2; p.feedback = 0.8f; p.mix = 1.0f; p.pingPong = 1.0f;
        p.lowCutHz = 20; p.highCutHz = 20000;
        std::vector<float> in ((size_t) (sr * 2.2), 0.0f);
        in[100] = 1.0f;
        const auto out = run (p, in, sr);
        const int d = (int) std::lround (0.25 * sr);

        const int e1 = peakIndex (out.l, 100 + d - 40, 100 + d + 40);
        const int e2 = peakIndex (out.r, 100 + 2 * d - 40, 100 + 2 * d + 40);
        const int e3 = peakIndex (out.l, 100 + 3 * d - 40, 100 + 3 * d + 40);
        check (std::abs (e1 - (100 + d))     <= 2, "echo 1 lands on LEFT at 250 ms");
        check (std::abs (e2 - (100 + 2 * d)) <= 2, "echo 2 lands on RIGHT at 500 ms");
        check (std::abs (e3 - (100 + 3 * d)) <= 2, "echo 3 lands on LEFT at 750 ms");

        const float l1 = std::abs (out.l[(size_t) e1]), r1 = std::abs (out.r[(size_t) e1]);
        const float r2 = std::abs (out.r[(size_t) e2]), l2 = std::abs (out.l[(size_t) e2]);
        check (r1 < 0.01f * l1 && l2 < 0.01f * r2, "echoes are fully on one side at 100% ping-pong");
        check (r2 < l1 && std::abs (out.l[(size_t) e3]) < r2, "each repeat is quieter than the last");
    }

    std::printf ("Ping-pong amount\n");
    {
        PingPongEngine::Params p;
        p.feedback = 0.6f; p.mix = 1.0f; p.pingPong = 0.0f; p.lowCutHz = 20; p.highCutHz = 20000;
        std::vector<float> in (48000, 0.0f);
        in[100] = 1.0f;
        const auto out = run (p, in, 48000.0);
        double diff = 0;
        for (size_t i = 0; i < out.l.size(); ++i) diff = std::max (diff, (double) std::abs (out.l[i] - out.r[i]));
        check (diff < 1e-5, "0% ping-pong gives identical left and right (mono echoes)");
    }

    std::printf ("Dry/wet and output gain\n");
    {
        PingPongEngine::Params p;
        p.mix = 0.0f; p.outputDb = -6.0206f;
        std::vector<float> in (4800, 0.5f);
        const auto out = run (p, in, 48000.0);
        check (std::abs (out.l.back() - 0.25f) < 0.002f, "mix 0% passes the dry signal, -6 dB halves it");
    }

    std::printf ("Stability\n");
    {
        PingPongEngine::Params p;
        p.feedback = 1.0f;                // user asks for the maximum, engine clamps to 0.95
        p.mix = 1.0f; p.division = 5;     // 1/64: tightest loop
        std::mt19937 rng (7);
        std::uniform_real_distribution<float> dist (-1.0f, 1.0f);
        std::vector<float> in (48000 * 30);
        for (auto& v : in) v = dist (rng);
        const auto out = run (p, in, 48000.0);
        float peak = 0; bool finite = true;
        for (size_t i = 0; i < out.l.size(); ++i)
        {
            peak = std::max ({ peak, std::abs (out.l[i]), std::abs (out.r[i]) });
            finite = finite && std::isfinite (out.l[i]) && std::isfinite (out.r[i]);
        }
        check (finite, "30 s of full-scale noise at maximum feedback: no NaN or inf");
        check (peak < 4.0f, "output stays bounded (peak " + std::to_string (peak) + ")");

        // silence in: tail must decay to nothing
        std::vector<float> burst (48000 * 40, 0.0f);
        for (int i = 0; i < 4800; ++i) burst[(size_t) i] = dist (rng);
        p.division = 2; p.feedback = 0.95f;
        const auto tail = run (p, burst, 48000.0);
        float late = 0;
        for (size_t i = 48000 * 39; i < tail.l.size(); ++i) late = std::max (late, std::abs (tail.l[i]));
        check (late < 0.05f, "tail decays after the input stops (level at 39 s: " + std::to_string (late) + ")");
    }

    std::printf ("Tempo change while playing\n");
    {
        PingPongEngine e;
        e.prepare (48000.0);
        PingPongEngine::Params p;
        p.mix = 0.5f; p.feedback = 0.7f;
        std::mt19937 rng (3);
        std::uniform_real_distribution<float> dist (-0.5f, 0.5f);
        std::vector<float> buf (512), outL (512), outR (512);
        bool ok = true; float peak = 0;
        for (int block = 0; block < 600; ++block)
        {
            p.bpm = 40.0 + (block * 7) % 200;           // jump around 40..240 BPM
            p.division = block % kNumDivisions;
            p.feel = block % kNumFeels;
            e.setParams (p);
            for (auto& v : buf) v = dist (rng);
            e.process (buf.data(), buf.data(), outL.data(), outR.data(), 512);
            for (int i = 0; i < 512; ++i)
            {
                ok = ok && std::isfinite (outL[(size_t) i]) && std::isfinite (outR[(size_t) i]);
                peak = std::max (peak, std::abs (outL[(size_t) i]));
            }
        }
        check (ok && peak < 4.0f, "rapid tempo, division and feel changes stay finite and bounded");
    }

    std::printf ("Block size independence\n");
    {
        PingPongEngine::Params p;
        p.feedback = 0.7f; p.mix = 0.6f;
        std::mt19937 rng (11);
        std::uniform_real_distribution<float> dist (-0.5f, 0.5f);
        std::vector<float> in (48000);
        for (auto& v : in) v = dist (rng);
        const auto a = run (p, in, 48000.0, 1);
        const auto b = run (p, in, 48000.0, 480);
        const auto c = run (p, in, 48000.0, 1000);
        double d1 = 0, d2 = 0;
        for (size_t i = 0; i < in.size(); ++i)
        {
            d1 = std::max (d1, (double) std::abs (a.l[i] - b.l[i]));
            d2 = std::max (d2, (double) std::abs (b.r[i] - c.r[i]));
        }
        check (d1 < 1e-4 && d2 < 1e-4, "same output with 1, 480 and 1000 sample blocks");
    }

    std::printf ("Onset detector\n");
    {
        const double sr = 48000.0;
        OnsetDetector det; det.prepare (sr);
        // four plucks, 0.5 s apart
        std::vector<float> x ((size_t) (sr * 2.2), 0.0f);
        for (int k = 0; k < 4; ++k)
            for (int i = 0; i < (int) (0.3 * sr); ++i)
                x[(size_t) (k * 0.5 * sr + i)] = 0.4f * std::sin (6.2831853f * 440.0f * (float) i / (float) sr) * std::exp (-6.0f * (float) i / (float) sr);
        check (det.process (x.data(), x.data(), (int) x.size()) == 4, "four plucks give four onsets");

        // a sustained 55 Hz tone must not retrigger
        OnsetDetector det2; det2.prepare (sr);
        std::vector<float> s ((size_t) (sr * 3.0));
        for (size_t i = 0; i < s.size(); ++i) s[i] = 0.5f * std::sin (6.2831853f * 55.0f * (float) i / (float) sr);
        const int n = det2.process (s.data(), s.data(), (int) s.size());
        check (n <= 1, "a sustained low tone gives at most one onset (got " + std::to_string (n) + ")");
    }

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL CHECKS PASSED" : "CHECKS FAILED", failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
