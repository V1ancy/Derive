// Derive - DSP engine: slow, independent L/R level drift on four bands + oversampled saturation residue.
// Line-by-line equivalent of jsfx/Derive.jsfx. No JUCE dependency.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>

namespace dv
{
constexpr double pi = 3.14159265358979323846;

struct Engine
{
    static constexpr int OS = 4, NT = 161, RN = 164, UP = 41, LAT = 40, STEP = 16, numBands = 4;

    struct Params
    {
        double amount = 100, rate = 0.3, monoLock = 70, protect = 120, seed = 1, sag = 0;
        double band[numBands] { 0.25, 0.35, 0.4, 0.5 };
        double freq[numBands] { 220, 800, 3000, 9000 };
        double sat = 0; int satType = 0; double satAbove = 120;
        double outDb = 0; bool delta = false, bypass = false;
    };

    // The three modes of the plugin. The speed, the size of the drift in every band and the protection of
    // the low end are set together; what one channel gains the other loses, so the mono sum of a centred
    // source does not move.
    static Params preset (int mode)
    {
        static constexpr double rates[3] { 0.08, 0.15, 0.25 };
        static constexpr double bands[3][numBands] { { 0.25, 0.35, 0.45, 0.5 }, { 0.4, 0.6, 0.75, 0.9 }, { 0.6, 0.9, 1.15, 1.3 } };
        Params q; q.rate = rates[mode]; q.monoLock = 100; q.protect = 150; q.sag = 0; q.satType = 0;
        for (int b = 0; b < numBands; ++b) q.band[b] = bands[mode][b];
        return q;
    }

    // for the display: drift in dB, band*2 + channel
    std::atomic<float> showDb[numBands * 2] {};
    std::atomic<float> showDepth { 1.0f };

    static constexpr int latency() { return LAT; }

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        double full[NT], sum = 0; const double c = (NT - 1) / 2.0, fc = 0.465 / OS;
        for (int i = 0; i < NT; ++i)
        {
            const double n = i - c, r = n / c;
            full[i] = (n == 0 ? 2 * fc : std::sin (2 * pi * fc * n) / (pi * n))
                      * bessi0 (10 * std::sqrt (std::max (0.0, 1 - r * r))) / bessi0 (10);
            sum += full[i];
        }
        for (auto& v : full) v /= sum;
        for (int i = 0; i < NT; ++i) h[i] = full[i];                 // symmetric: also its own reverse
        for (int ph = 0; ph < OS; ++ph)
            for (int m = 0; m < UP; ++m)                              // m = 0 is the oldest sample
            {
                const int j = ph + OS * (UP - 1 - m);
                poly[ph][m] = j < NT ? full[j] * OS : 0.0;
            }
        sm = 1 - std::exp (-STEP / (0.03 * sr)); ks = 1 - std::exp (-1 / (0.02 * sr));
        satk = 1 - std::exp (-STEP / (0.15 * sr)); srel = 1 - std::exp (-STEP / (0.8 * sr));
        setParams (p);
        reset();
    }

    void reset()
    {
        for (auto& c : ch) c = Channel();
        for (int i = 0; i < 8; ++i) cur[i] = inc[i] = 0;
        first = true; cnt = upos = dpos = dpw = 0; freeTime = sagp = pacc = 0; depth = 1;
        drive = 0; outG = outTarget; byp = p.bypass ? 1 : 0; wasOs = false;
    }

    void setParams (const Params& np)
    {
        p = np;
        for (int b = 0; b < 3; ++b)
        {
            g[b] = std::tan (pi * std::min (p.freq[b] / sr, 0.45));
            a[b] = 1 / (1 + g[b] * (g[b] + k));
        }
        gs = onePole (p.freq[3]); gp = onePole (p.protect); gh = onePole (p.satAbove);
        gt = onePole (250); gdc = onePole (4); gd = onePole (300);
        driveTarget = p.sat * 0.01 * (p.satType == 2 ? 2 : 1);
        outTarget = std::pow (10.0, p.outDb / 20);
    }

    // time: host position in seconds of the first sample; ignored when not playing
    template <typename F>
    void process (F* L, F* R, int n, bool playing, double time)
    {
        double t = playing ? time : freeTime;
        for (int i = 0; i < n; ++i)
        {
            if (cnt <= 0) control (t + STEP / sr);
            --cnt; t += 1 / sr;
            for (int j = 0; j < 8; ++j) cur[j] += inc[j];

            const double in[2] { (double) L[i], (double) R[i] };
            double out[2];
            drive += (driveTarget - drive) * ks;
            if (std::abs (driveTarget - drive) < 1e-6) drive = driveTarget;
            const bool os = drive > 1e-4;
            const double tn = os ? 1 / (drive * (1 - tb * tb)) : 0;

            for (int c = 0; c < 2; ++c)
            {
                auto& s = ch[c];
                const double kd = s.d1.hp (s.d2.hp (in[c], gd), gd);
                pacc += kd * kd;
                const double x = in[c] + s.p1.hp (s.p2.hp (bandSum (in[c], c), gp), gp);
                double r = 0;
                if (os)
                {
                    double q = s.s1.hp (s.s2.hp (x, gh), gh);
                    if (p.satType == 2) q -= s.t.hp (q, gt);
                    r = s.dc.hp (osResidue (s, q, tn), gdc);
                }
                const double dry = s.dry[dpw], ref = s.ref[dpw];
                s.dry[dpw] = x; s.ref[dpw] = in[c];
                out[c] = dry + r;
                if (p.delta) out[c] -= ref;
                refOut[c] = ref;
            }
            if (os) { if (++upos >= UP) upos = 0; dpos += OS; if (dpos >= RN) dpos = 0; wasOs = true; }
            else if (wasOs)
            {
                for (auto& s : ch) { std::memset (s.up, 0, sizeof (s.up)); std::memset (s.dn, 0, sizeof (s.dn)); }
                wasOs = false;
            }
            if (++dpw >= LAT) dpw = 0;

            outG += (outTarget - outG) * ks;
            if (std::abs (outTarget - outG) < 1e-7) outG = outTarget;
            const double bt = p.bypass ? 1.0 : 0.0;
            byp += (bt - byp) * ks;
            if (std::abs (bt - byp) < 1e-6) byp = bt;
            L[i] = (F) (byp == 0 ? out[0] * outG : byp == 1 ? refOut[0] : out[0] * outG * (1 - byp) + refOut[0] * byp);
            R[i] = (F) (byp == 0 ? out[1] * outG : byp == 1 ? refOut[1] : out[1] * outG * (1 - byp) + refOut[1] * byp);
        }
        freeTime = t;
        for (int j = 0; j < 8; ++j) showDb[j].store ((float) (20 * std::log10 (1 + cur[j])), std::memory_order_relaxed);
        showDepth.store ((float) depth, std::memory_order_relaxed);
    }

private:
    struct OnePole
    {
        double s = 0;
        double hp (double x, double gg) { const double v = (x - s) * gg, lp = v + s; s = lp + v; return x - lp; }
    };
    struct Channel
    {
        OnePole d1, d2, p1, p2, s1, s2, t, dc, shelf;
        double ic1[3] {}, ic2[3] {}, up[UP * 2] {}, dn[RN * 2] {}, dry[LAT] {}, ref[LAT] {};
    };

    static double bessi0 (double x)
    {
        double s = 1, t = 1;
        for (int i = 1; i <= 40; ++i) { t *= x / (2 * i); s += t * t; }
        return s;
    }
    double onePole (double f) const { const double w = std::tan (pi * std::min (f / sr, 0.45)); return w / (1 + w); }

    double rnd (double n, double key) const
    {
        double v = std::sin (n * 12.9898 + key * 78.233 + p.seed * 37.719) * 43758.5453;
        v -= std::floor (v);
        return 2 * v - 1;
    }
    double noise (double x, double key) const
    {
        const double n = std::floor (x); double f = x - n;
        f = f * f * f * (f * (6 * f - 15) + 10);
        const double u = rnd (n, key), v = rnd (n + 1, key);
        return u + (v - u) * f;
    }
    double drift (double t, int b, int c) const
    {
        static constexpr double mul[4] { 0.71, 1.0, 1.31, 1.73 };
        const double x = t * p.rate * mul[b];
        return 0.7 * noise (x + 0.37 * b, b * 4 + c) + 0.3 * noise (x * 2.37 + 0.5 * c, b * 4 + c + 100);
    }

    void control (double t)
    {
        const double pw = pacc / (2 * STEP); pacc = 0;
        sagp += (pw - sagp) * (pw > sagp ? satk : srel);
        depth = 1 + p.sag * 0.01 * (2 * sagp / (sagp + 0.0158489) - 1);
        for (int b = 0; b < numBands; ++b)
        {
            const double l = drift (t, b, 0), r = drift (t, b, 1), m = 0.5 * (l + r) * p.monoLock * 0.01;
            const double amt = p.band[b] * p.amount * 0.01 * depth / 20;
            const double tgt[2] { std::pow (10.0, (l - m) * amt) - 1, std::pow (10.0, (r - m) * amt) - 1 };
            for (int c = 0; c < 2; ++c)
            {
                const int i = b * 2 + c;
                if (first) cur[i] = tgt[c];
                inc[i] = (tgt[c] - cur[i]) * sm / STEP;
            }
        }
        first = false; cnt = STEP;
    }

    double bandSum (double x, int c)
    {
        auto& s = ch[c]; double y = 0;
        for (int b = 0; b < 3; ++b)
        {
            const double v3 = x - s.ic2[b], v1 = a[b] * s.ic1[b] + g[b] * a[b] * v3, v2 = s.ic2[b] + g[b] * v1;
            s.ic1[b] = 2 * v1 - s.ic1[b]; s.ic2[b] = 2 * v2 - s.ic2[b];
            y += cur[b * 2 + c] * k * v1;
        }
        return y + cur[6 + c] * s.shelf.hp (x, gs);
    }

    static double dot (const double* x, const double* y, int n)
    {
        double s0 = 0, s1 = 0, s2 = 0, s3 = 0; int i = 0;
        for (; i + 4 <= n; i += 4) { s0 += x[i] * y[i]; s1 += x[i+1] * y[i+1]; s2 += x[i+2] * y[i+2]; s3 += x[i+3] * y[i+3]; }
        for (; i < n; ++i) s0 += x[i] * y[i];
        return s0 + s1 + s2 + s3;
    }

    // only f(x) - x goes through the oversampler; it vanishes as drive -> 0
    double osResidue (Channel& s, double x, double tn)
    {
        s.up[upos] = s.up[upos + UP] = x;
        for (int ph = 0; ph < OS; ++ph)
        {
            const double u = dot (poly[ph], s.up + upos + 1, UP);
            const double r = p.satType == 1 ? (std::tanh (drive * u + 0.3) - tb) * tn - u : std::tanh (drive * u) / drive - u;
            s.dn[dpos + ph] = s.dn[dpos + ph + RN] = r;
        }
        return dot (h, s.dn + dpos + RN - (NT - 1), NT);
    }

    static constexpr double k = 1.4;
    const double tb = std::tanh (0.3);
    Params p;
    double sr = 48000, h[NT] {}, poly[OS][UP] {};
    double g[3] {}, a[3] {}, gs = 0, gp = 0, gh = 0, gt = 0, gdc = 0, gd = 0;
    double sm = 0, ks = 0, satk = 0, srel = 0;
    double cur[8] {}, inc[8] {}, refOut[2] {};
    double freeTime = 0, sagp = 0, pacc = 0, depth = 1, drive = 0, driveTarget = 0, outG = 1, outTarget = 1, byp = 0;
    int cnt = 0, upos = 0, dpos = 0, dpw = 0;
    bool first = true, wasOs = false;
    Channel ch[2];
};
} // namespace dv
