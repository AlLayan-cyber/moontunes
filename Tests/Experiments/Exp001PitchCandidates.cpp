// EXP-001: how the F0 tracker behaves on signals with a known F0.
//
// Synthesises harmonic signals with controlled harmonic balance (weak / missing fundamental,
// dominant 2nd / 3rd harmonic, balance changing within a note), vowel-like source-filter
// signals, vibrato, portamento and a chest-to-head register change, at F0s from 82 Hz to
// 880 Hz. Runs PitchDetector with several longerLagBias / maxCandidates settings and writes one
// CSV row per analysis frame: true F0, detected pitch, all kept candidates, the Viterbi choice.
// Metrics and plots: Tests/Experiments/exp001/metrics.py and plots.py; report: Tests/Experiments/exp001/report.
//
// Usage: MoonTuneExp001 <output.csv>
// Research tool only: it changes nothing in the plug-in.

#include "Analysis/PitchDetector.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <random>
#include <string>
#include <vector>

using namespace moontune;

namespace
{
constexpr double sr = 48000.0;
constexpr double duration = 1.6;
constexpr double pi = 3.14159265358979323846;

struct Scenario
{
    std::string name, group;
    // F0 (Hz) at time t for a base F0
    std::function<double (double base, double t)> f0;
    // amplitude of harmonic k (1-based) at time t, given the harmonic's frequency
    std::function<double (int k, double freq, double t)> amp;
    double jitter = 0.0;    // relative random F0 wobble (slow, ~20 Hz band), plus half as much shimmer
    double breathDb = -200; // aspiration noise (high-passed at 1 kHz) relative to the voice RMS
    double reverbMix = 0.0; // wet share of a Schroeder reverb (RT60 about 1.5 s)
};

// Schroeder reverb: 4 parallel combs + 2 series all-passes.
std::vector<double> reverb (const std::vector<double>& x)
{
    const int combLen[4] { 1557, 1617, 1491, 1422 }, apLen[2] { 225, 556 };
    std::vector<double> y (x.size(), 0.0);
    for (int c = 0; c < 4; ++c)
    {
        const int L = (int) (combLen[c] * 48000.0 / 44100.0);
        std::vector<double> buf ((size_t) L, 0.0);
        size_t i = 0;
        for (size_t n = 0; n < x.size(); ++n)
        {
            const double out = buf[i];
            buf[i] = x[n] + 0.84 * out;
            y[n] += 0.25 * out;
            if (++i == buf.size()) i = 0;
        }
    }
    for (int a = 0; a < 2; ++a)
    {
        std::vector<double> buf ((size_t) apLen[a], 0.0);
        size_t i = 0;
        for (size_t n = 0; n < y.size(); ++n)
        {
            const double b = buf[i], in = y[n];
            const double out = -0.5 * in + b;
            buf[i] = in + 0.5 * b;
            y[n] = out;
            if (++i == buf.size()) i = 0;
        }
    }
    return y;
}

double resonance (double f, double fc, double bw)
{
    // magnitude of a 2-pole resonance, normalised to 1 at DC
    const double r = f / fc, q = fc / bw;
    return 1.0 / std::sqrt ((1.0 - r * r) * (1.0 - r * r) + (r / q) * (r / q));
}

std::function<double (int, double, double)> vowel (double f1, double f2, double f3)
{
    return [=] (int k, double freq, double)
    {
        const double source = 1.0 / std::pow ((double) k, 1.5);   // glottal source, about -9 dB/oct
        return source * resonance (freq, f1, 80.0) * resonance (freq, f2, 100.0) * resonance (freq, f3, 140.0) * 0.05;
    };
}

std::function<double (int, double, double)> balance (double h1, double h2, double h3)
{
    return [=] (int k, double, double)
    {
        if (k == 1) return h1;
        if (k == 2) return h2;
        if (k == 3) return h3;
        return 0.6 / (double) k;
    };
}

std::vector<float> synth (const Scenario& s, double base, std::vector<double>& trueF0AtFrame, double hop)
{
    const int n = (int) (duration * sr);
    std::vector<float> x ((size_t) n, 0.0f);
    std::vector<double> phase (200, 0.0);
    std::mt19937 rng (1234);
    std::normal_distribution<double> noise (0.0, 1.0);
    double peak = 0.0;
    std::vector<double> y ((size_t) n);
    // slow random wobble for jitter / shimmer (one-pole low-passed noise, ~20 Hz)
    std::vector<double> wobble ((size_t) n, 0.0), wobble2 ((size_t) n, 0.0);
    if (s.jitter > 0.0)
    {
        const double a = std::exp (-2.0 * pi * 20.0 / sr);
        double w1 = 0.0, w2 = 0.0;
        for (int i = 0; i < n; ++i)
        {
            w1 = a * w1 + (1.0 - a) * noise (rng) * 9.0;
            w2 = a * w2 + (1.0 - a) * noise (rng) * 9.0;
            wobble[(size_t) i] = w1;
            wobble2[(size_t) i] = w2;
        }
    }
    std::vector<double> trueF0 ((size_t) n);
    for (int i = 0; i < n; ++i)
    {
        const double t = i / sr;
        const double f0 = s.f0 (base, t) * (1.0 + s.jitter * wobble[(size_t) i]);
        trueF0[(size_t) i] = f0;
        double v = 0.0;
        for (int k = 1; k < 200; ++k)
        {
            const double fk = f0 * k;
            if (fk > 0.45 * sr) break;
            phase[(size_t) k] += 2.0 * pi * fk / sr;
            if (phase[(size_t) k] > 2.0 * pi) phase[(size_t) k] -= 2.0 * pi;
            const double a = s.amp (k, fk, t);
            if (a != 0.0) v += a * std::sin (phase[(size_t) k] + 0.3 * k * k);
        }
        // 20 ms fade in / out
        const double fade = std::min (1.0, std::min (t / 0.02, (duration - t) / 0.02));
        y[(size_t) i] = v * fade * (1.0 + 0.5 * s.jitter * wobble2[(size_t) i] * 10.0);
    }
    if (s.breathDb > -100.0)
    {
        double rms = 0.0;
        for (double v : y) rms += v * v;
        rms = std::sqrt (rms / (double) n);
        const double g = rms * std::pow (10.0, s.breathDb / 20.0);
        double hp = 0.0, prev = 0.0;
        const double a = std::exp (-2.0 * pi * 1000.0 / sr);
        std::vector<double> nz ((size_t) n);
        double nrms = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const double w = noise (rng);
            hp = a * (hp + w - prev);   // one-pole high-pass
            prev = w;
            nz[(size_t) i] = hp;
            nrms += hp * hp;
        }
        nrms = std::sqrt (nrms / (double) n);
        for (int i = 0; i < n; ++i)
        {
            const double t = i / sr;
            const double fade = std::min (1.0, std::min (t / 0.02, (duration - t) / 0.02));
            y[(size_t) i] += g * nz[(size_t) i] / std::max (nrms, 1.0e-12) * fade;
        }
    }
    if (s.reverbMix > 0.0)
    {
        auto wet = reverb (y);
        for (int i = 0; i < n; ++i) y[(size_t) i] = (1.0 - s.reverbMix) * y[(size_t) i] + s.reverbMix * 2.0 * wet[(size_t) i];
    }
    for (double v : y) peak = std::max (peak, std::abs (v));
    for (int i = 0; i < n; ++i)
        x[(size_t) i] = (float) (0.3 * y[(size_t) i] / std::max (peak, 1.0e-9) + 0.3 * 0.003 * noise (rng));   // noise ~ -50 dB

    const int frames = (int) std::floor (duration / hop) + 1;
    trueF0AtFrame.assign ((size_t) frames, 0.0);
    for (int f = 0; f < frames; ++f)
        trueF0AtFrame[(size_t) f] = trueF0[(size_t) std::min (n - 1, (int) std::lround (f * hop * sr))];
    return x;
}

double hzToMidi (double hz) { return 69.0 + 12.0 * std::log2 (hz / 440.0); }
} // namespace

// Edge cases for the detector's boundary handling (run under AddressSanitizer/UBSan):
// empty and very short buffers, odd lengths, all decimation factors, a start offset.
static int safety()
{
    int runs = 0;
    for (double rate : { 8000.0, 22050.0, 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 })
        for (int n : { 0, 1, 2, 3, 7, 31, 64, 255, 256, 1023, 4097, 12345 })
        {
            std::vector<float> x ((size_t) std::max (n, 1));
            for (int i = 0; i < n; ++i) x[(size_t) i] = (float) std::sin (2.0 * pi * 220.0 * i / rate);
            const int factor = PitchDetector::decimationFactor (rate);
            const auto y = PitchDetector::decimate (x.data(), n, factor);
            if ((int) y.size() != (factor <= 1 ? n : n / factor)) { std::fprintf (stderr, "decimate size\n"); return 1; }
            for (double start : { 0.0, 0.0123 })
            {
                PitchDetectorSettings st;
                std::vector<AnalysisFrame> frames ((size_t) ((start + n / rate) / st.hopSeconds) + 3);
                for (auto& f : frames) f.levelDb = -20.0f;
                PitchDetector::analyse (x.data(), n, rate, start, st, frames, -60.0f);
                ++runs;
            }
        }
    std::fprintf (stderr, "safety: %d runs finished\n", runs);
    return 0;
}

int main (int argc, char** argv)
{
    if (argc >= 2 && std::string (argv[1]) == "--safety") return safety();
    if (argc < 2) { std::fprintf (stderr, "usage: %s out.csv | --safety\n", argv[0]); return 1; }
    FILE* out = std::fopen (argv[1], "w");
    if (out == nullptr) return 1;
    std::fprintf (out, "group,scenario,base_hz,bias,maxc,frame,t,true_hz,det_midi,voiced,chosen,true_idx,n_cand,dropped,cand_midi,cand_cmndf\n");

    auto steady = [] (double base, double) { return base; };
    auto vibrato = [] (double base, double t) { return base * std::pow (2.0, 0.6 / 12.0 * std::sin (2.0 * pi * 5.5 * t)); };
    auto glideUp = [] (double base, double t)   // one octave up in 250 ms at 0.6 s
    {
        const double x = std::clamp ((t - 0.6) / 0.25, 0.0, 1.0);
        return base * std::pow (2.0, 0.5 - 0.5 * std::cos (pi * x));
    };
    auto stepFifth = [] (double base, double t) { return t < 0.8 ? base : base * std::pow (2.0, 7.0 / 12.0); };

    std::vector<Scenario> scenarios =
    {
        { "normal",            "A balance", steady, balance (1.0, 0.5, 0.33) },
        { "weak_h1",           "A balance", steady, balance (0.2, 0.5, 0.33) },
        { "dominant_h2",       "A balance", steady, balance (0.3, 1.0, 0.3) },
        { "dominant_h3",       "A balance", steady, balance (0.3, 0.4, 1.0) },
        { "missing_h1",        "A balance", steady, balance (0.0, 1.0, 0.6) },
        { "balance_change",    "A balance", steady, [] (int k, double, double t)
            {
                const double x = std::clamp (t / duration, 0.0, 1.0);
                if (k == 1) return 1.0 - 0.95 * x;   // h1 fades to 0.05
                if (k == 2) return 0.5 + 0.5 * x;
                if (k == 3) return 0.33;
                return 0.6 / (double) k;
            } },
        { "vowel_a",           "B vowels",  steady, vowel (730, 1090, 2440) },
        { "vowel_i",           "B vowels",  steady, vowel (270, 2290, 3010) },
        { "vowel_u",           "B vowels",  steady, vowel (300, 870, 2240) },
        { "vibrato_normal",    "C movement", vibrato, balance (1.0, 0.5, 0.33) },
        { "vibrato_weak_h1",   "C movement", vibrato, balance (0.2, 0.5, 0.33) },
        { "portamento_octave", "C movement", glideUp, balance (1.0, 0.5, 0.33) },
        { "portamento_vowel_a","C movement", glideUp, vowel (730, 1090, 2440) },
        { "jitter_shimmer",    "D real-life", steady, balance (1.0, 0.5, 0.33), 0.02 },
        { "breathy_weak_h1",   "D real-life", steady, balance (0.3, 0.5, 0.33), 0.01, -10.0 },
        { "reverb_vibrato_a",  "D real-life", vibrato, vowel (730, 1090, 2440), 0.01, -200, 0.4 },
        { "reverb_notes_a",    "D real-life", stepFifth, vowel (730, 1090, 2440), 0.01, -200, 0.4 },
        { "register_change",   "C movement", stepFifth, [] (int k, double, double t)
            {
                // chest (rich, 1/k) -> head (strong fundamental, few weak harmonics) at 0.8 s
                if (t < 0.8) return 1.0 / (double) k;
                return k == 1 ? 1.0 : 0.12 / ((double) k * k);
            } },
    };
    const std::vector<double> bases { 82.4, 110.0, 146.8, 196.0, 261.6, 349.2, 466.2, 622.3, 880.0 };
    struct Config { float bias; int maxc; };
    std::vector<Config> configs { { 0.0f, 5 }, { 0.075f, 5 }, { 0.15f, 5 }, { 0.30f, 5 }, { 0.15f, 20 } };
    if (const char* sweep = std::getenv ("EXP_BIAS_SWEEP"))   // e.g. "0,0.025,0.05" (maxCandidates 5)
    {
        configs.clear();
        for (const char* p = sweep; *p != 0;)
        {
            configs.push_back ({ (float) std::atof (p), 5 });
            while (*p != 0 && *p != ',') ++p;
            if (*p == ',') ++p;
        }
    }

    PitchDetectorSettings base;
    for (const auto& s : scenarios)
        for (double b : bases)
        {
            std::vector<double> truth;
            const auto x = synth (s, b, truth, base.hopSeconds);
            for (const auto& cfg : configs)
            {
                PitchDetectorSettings st = base;
                st.longerLagBias = cfg.bias;
                st.maxCandidates = cfg.maxc;
                std::vector<AnalysisFrame> frames (truth.size());
                for (auto& f : frames) { f.levelDb = -20.0f; f.cls = FrameClass::Unvoiced; }
                PitchDetectorDiagnostics diag;
                PitchDetector::analyse (x.data(), (int) x.size(), sr, 0.0, st, frames, -60.0f, &diag);
                for (const auto& df : diag.frames)
                {
                    const auto& f = frames[(size_t) df.frameIndex];
                    const double tr = truth[(size_t) df.frameIndex];
                    int trueIdx = -1;
                    std::string cm, cc;
                    for (size_t i = 0; i < df.candidates.size(); ++i)
                    {
                        const auto& c = df.candidates[i];
                        if (trueIdx < 0 && std::abs (c.pitch - hzToMidi (tr)) < 0.5) trueIdx = (int) i;
                        cm += (i ? ";" : "") + std::to_string (c.pitch);
                        cc += (i ? ";" : "") + std::to_string (c.cmndf);
                    }
                    std::fprintf (out, "%s,%s,%.1f,%.3f,%d,%d,%.4f,%.3f,%.4f,%d,%d,%d,%d,%d,%s,%s\n",
                                  s.group.c_str(), s.name.c_str(), b, cfg.bias, cfg.maxc, df.frameIndex,
                                  df.frameIndex * base.hopSeconds, tr,
                                  f.cls == FrameClass::Voiced ? (double) f.pitch : std::nan (""),
                                  f.cls == FrameClass::Voiced ? 1 : 0, df.chosen, trueIdx,
                                  (int) df.candidates.size(), df.droppedCandidates, cm.c_str(), cc.c_str());
                }
            }
            std::fprintf (stderr, "%s %.0f Hz done\n", s.name.c_str(), b);
        }
    std::fclose (out);
    return 0;
}
