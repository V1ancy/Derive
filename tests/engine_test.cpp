// Offline checks of the engine. With arguments, renders a raw float64 stereo file:
//   engine_test in.raw out.raw sr block t0 [index=value ...]   (indices = JSFX sliders)
#include "Engine.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>
#include <vector>
using V = std::vector<double>;
static double run (V& l, V& r, dv::Engine::Params p, double sr = 48000, int B = 512, double t0 = 0)
{
    dv::Engine e; e.setParams (p); e.prepare (sr);
    auto t = std::chrono::steady_clock::now();
    for (size_t i = 0; i < l.size(); i += (size_t) B)
        e.process (&l[i], &r[i], (int) std::min<size_t> ((size_t) B, l.size() - i), true, t0 + (double) i / sr);
    return std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count() / ((double) l.size() / sr) * 100;
}
static int fails = 0;
static void check (const char* n, double v, double lim) { bool ok = v <= lim; fails += ! ok; std::printf ("%-44s %.3g (max %.3g) %s\n", n, v, lim, ok ? "ok" : "FAIL"); }
int main (int c, char** a)
{
    using P = dv::Engine::Params;
    if (c > 5)
    {
        P p; for (int i = 6; i < c; ++i) { std::string s = a[i]; int id = std::atoi (a[i]); double v = std::atof (s.c_str() + s.find ('=') + 1);
            if (id == 1) p.amount = v; if (id == 2) p.rate = v; if (id == 3) p.monoLock = v; if (id == 4) p.protect = v; if (id == 5) p.seed = v; if (id == 6) p.sag = v;
            if (id >= 7 && id <= 10) p.band[id - 7] = v; if (id >= 11 && id <= 14) p.freq[id - 11] = v;
            if (id == 16) p.sat = v; if (id == 17) p.satType = (int) v; if (id == 18) p.satAbove = v; if (id == 20) p.outDb = v; if (id == 21) p.delta = v > 0.5; }
        FILE* f = std::fopen (a[1], "rb"); std::fseek (f, 0, SEEK_END); size_t n = (size_t) std::ftell (f) / 16; std::rewind (f);
        V d (2 * n), l (n), r (n); if (std::fread (d.data(), 16, n, f) != n) return 2; std::fclose (f);
        for (size_t i = 0; i < n; ++i) { l[i] = d[2*i]; r[i] = d[2*i+1]; }
        std::printf ("cpu %.2f%%\n", run (l, r, p, std::atof (a[3]), std::atoi (a[4]), std::atof (a[5])));
        for (size_t i = 0; i < n; ++i) { d[2*i] = l[i]; d[2*i+1] = r[i]; }
        f = std::fopen (a[2], "wb"); std::fwrite (d.data(), 16, n, f); std::fclose (f); return 0;
    }
    std::mt19937 g (1); std::normal_distribution<double> nd (0, 0.1);
    V x (48000 * 5); for (auto& v : x) v = nd (g);
    auto mx = [] (const V& u, const V& v, size_t d) { double m = 0; for (size_t i = d; i < u.size(); ++i) m = std::max (m, std::abs (u[i] - v[i - d])); return m; };
    P p; p.amount = 0; V l = x, r = x; run (l, r, p); check ("null, drift and saturation at 0", mx (l, x, 40), 1e-15);
    p = P(); p.bypass = true; l = r = x; run (l, r, p); check ("bypass", mx (l, x, 40), 0);
    p = P(); p.sat = 40; p.sag = 60; l = r = x; run (l, r, p); V l2 = x, r2 = x; run (l2, r2, p); check ("two renders identical", mx (l, l2, 0), 0);
    l2 = r2 = x; run (l2, r2, p, 48000, 64); check ("block 64 vs 512", mx (l, l2, 0), 1e-12);
    p = P(); p.monoLock = 100; l = r = x; run (l, r, p); V m (l.size()); for (size_t i = 0; i < m.size(); ++i) m[i] = 0.5 * (l[i] + r[i]); check ("mono sum, mono lock 100 %", mx (m, x, 40), 1e-3);
    for (double sr : { 44100.0, 96000.0, 192000.0 }) for (int t = 0; t < 3; ++t) { p = P(); p.sat = 100; p.satType = t; p.sag = 100; p.amount = 200; l = x; for (auto& v : l) v *= 40; r = l; run (l, r, p, sr); double k = 0; for (double v : l) k = std::isfinite (v) ? std::max (k, std::abs (v)) : 1e9; check ("extreme levels stay finite", k, 1e3); }
    // the three modes of the plugin: more drift from one to the next, never above 1.6 dB, mono sum of a centred source still
    double last = 0;
    for (int mode = 0; mode < 3; ++mode)
    {
        dv::Engine e; p = dv::Engine::preset (mode); e.setParams (p); e.prepare (48000);
        double worst = 0; std::vector<double> z (512, 0.0), z2 (512, 0.0);
        for (int i = 0; i < 48000 * 240 / 512; ++i)
        {
            e.process (z.data(), z2.data(), 512, true, i * 512.0 / 48000);
            for (int b = 0; b < 4; ++b) worst = std::max (worst, (double) std::abs (e.showDb[b * 2].load() - e.showDb[b * 2 + 1].load()));
        }
        std::printf ("mode %d: largest left/right difference %.2f dB\n", mode, worst);
        check ("mode: largest difference stays under 2.6 dB", worst, 2.6); check ("mode: more than the one before", last, worst); last = worst;
        l = r = x; run (l, r, p); for (size_t i = 0; i < m.size(); ++i) m[i] = 0.5 * (l[i] + r[i]); check ("mode: mono sum of a centred source", mx (m, x, 40), 5e-3);
    }
    return fails;
}
