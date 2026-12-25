// Test du moteur de Tolana (sans JUCE) : stabilite, gain, compression, distorsion, souffle, latence.
#include "TapeEngine.h"
#include <cstdio>
#include <chrono>
using namespace tolana;

static double rmsDb (const std::vector<float>& v, size_t from)
{
    double s = 0; size_t n = 0;
    for (size_t i = from; i < v.size(); ++i) { s += (double) v[i] * v[i]; ++n; }
    return 10 * std::log10 (s / std::max<size_t> (1, n) + 1e-30);
}

// THD approchee : energie restante apres retrait de la fondamentale (projection)
static double thd (const std::vector<float>& v, size_t from, double f, double fs)
{
    double a = 0, b = 0; size_t n = 0;
    for (size_t i = from; i < v.size(); ++i) { a += v[i] * std::sin (2 * pi * f * i / fs); b += v[i] * std::cos (2 * pi * f * i / fs); ++n; }
    a *= 2.0 / n; b *= 2.0 / n;
    double tot = 0, res = 0;
    for (size_t i = from; i < v.size(); ++i)
    {
        const double fund = a * std::sin (2 * pi * f * i / fs) + b * std::cos (2 * pi * f * i / fs);
        tot += fund * fund; res += (v[i] - fund) * (v[i] - fund);
    }
    return 100.0 * std::sqrt (res / std::max (1e-30, tot));
}

int main()
{
    const double fs = 48000; const int N = (int) fs * 2, B = 256;
    int fails = 0;
    for (int fmt = 0; fmt < numFormats; ++fmt)
    {
        std::printf ("%-18s", format (fmt).longName);
        for (double lvl : { -24.0, -12.0, -6.0, 0.0, 6.0 })
        {
            Engine e; e.prepare (fs, B);
            Engine::Settings st; st.format = fmt; st.wow = 0; st.flutter = 0; st.hiss = 0; st.age = 0; st.link = false; st.machineWF = 0;
            std::vector<float> L (N), R (N);
            const double A = std::pow (10.0, lvl / 20.0);
            for (int i = 0; i < N; ++i) L[i] = R[i] = (float) (A * std::sin (2 * pi * 1000.0 * i / fs));
            for (int i = 0; i < N; i += B) { float* io[2] { L.data() + i, R.data() + i }; e.process (io, 2, std::min (B, N - i), st); }
            const double g = rmsDb (L, N / 2) - (20 * std::log10 (A) - 3.0103);
            std::printf ("  %+5.0f dB: %+5.1f dB %5.2f%%", lvl, g, thd (L, N / 2, 1000.0, fs));
            for (auto v : L) if (! std::isfinite (v) || std::abs (v) > 8.0f) { ++fails; break; }
        }
        // souffle seul (HISS a midi)
        Engine e; e.prepare (fs, B);
        Engine::Settings st; st.format = fmt; st.hiss = 0.5; st.wow = 0.3; st.flutter = 0.3; st.age = 0.5;
        std::vector<float> L (N, 0.f), R (N, 0.f);
        for (int i = 0; i < N; i += B) { float* io[2] { L.data() + i, R.data() + i }; e.process (io, 2, std::min (B, N - i), st); }
        std::printf ("  | hiss %6.1f dBFS\n", rmsDb (L, N / 4));
    }
    // stress : bruit fort, reglages extremes
    {
        Engine e; e.prepare (44100, 512);
        Engine::Settings st; st.format = 6; st.inputDb = 18; st.bias = 0; st.wow = 1; st.flutter = 1; st.age = 1; st.hiss = 1; st.nr = true; st.bump = 1; st.tone = 1;
        Rng r (3); std::vector<float> L (44100 * 4), R (44100 * 4);
        for (size_t i = 0; i < L.size(); ++i) { L[i] = (float) (1.5 * r.uni()); R[i] = (float) (1.5 * r.uni()); }
        auto t0 = std::chrono::steady_clock::now();
        for (size_t i = 0; i < L.size(); i += 512) { float* io[2] { L.data() + i, R.data() + i }; e.process (io, 2, (int) std::min<size_t> (512, L.size() - i), st); }
        const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
        double peak = 0; for (auto v : L) { if (! std::isfinite (v)) { ++fails; break; } peak = std::max (peak, (double) std::abs (v)); }
        std::printf ("stress : crete %.2f, %.1f ms de calcul pour 4 s stereo (%.1f %% d'un coeur)\n", peak, ms, ms / 40.0);
    }
    // latence : impulsion sur le chemin sec (MIX 0) et sur le chemin bande (studio 30 IPS, rien d'autre)
    {
        for (double mix : { 0.0, 1.0 })
        {
            Engine e; e.prepare (48000, 256);
            Engine::Settings st; st.format = 0; st.mix = mix; st.wow = 0; st.flutter = 0; st.hiss = 0; st.inputDb = -12; st.link = true;
            std::vector<float> L (4096, 0.f), R (4096, 0.f); L[100] = R[100] = 0.25f;
            for (int i = 0; i < 4096; i += 256) { float* io[2] { L.data() + i, R.data() + i }; e.process (io, 2, 256, st); }
            int pk = 0; for (int i = 0; i < 4096; ++i) if (std::abs (L[i]) > std::abs (L[pk])) pk = i;
            std::printf ("latence (mix %.0f) : pic a %d (attendu %d)\n", mix, pk - 100, e.latencySamples());
            if (std::abs (pk - 100 - e.latencySamples()) > 3) ++fails;
        }
    }
    // scratch : bobine tenue (arret), en arriere, lacher -> retour au direct sans saut ni NaN
    {
        Engine e; e.prepare (48000, 256);
        Engine::Settings st; st.format = 1; st.wow = 0; st.flutter = 0; st.hiss = 0; st.machineWF = 0;
        const int N2 = 48000 * 4; std::vector<float> L (N2), R (N2);
        for (int i = 0; i < N2; ++i) L[i] = R[i] = (float) (0.3 * std::sin (2 * pi * 440.0 * i / 48000.0));
        double maxStep = 0, peak = 0;
        for (int i = 0; i < N2; i += 256)
        {
            const double t = i / 48000.0;
            st.hold = t > 0.5 && t < 1.6; st.holdSpeed = t < 1.0 ? 0.0 : -1.0;
            float* io[2] { L.data() + i, R.data() + i }; e.process (io, 2, 256, st);
        }
        for (int i = 1; i < N2; ++i) { if (! std::isfinite (L[i])) { ++fails; break; } maxStep = std::max (maxStep, (double) std::abs (L[i] - L[i - 1])); peak = std::max (peak, (double) std::abs (L[i])); }
        // a la fin (apres recalage) : sinus continu, meme niveau qu'au debut
        double a = 0, b = 0; for (int i = 0; i < 19200; ++i) { a += L[i + 2400] * L[i + 2400]; b += L[N2 - 19200 + i] * L[N2 - 19200 + i]; }
        std::printf ("scratch : crete %.2f, plus grand saut %.3f, niveau fin / debut %.2f dB\n", peak, maxStep, 10 * std::log10 (b / a));
        if (maxStep > 0.2 || std::abs (10 * std::log10 (b / a)) > 1.0) ++fails;
    }
    // qualite : repliement, reducteur de bruit transparent, aucun clic au changement de reglage
    {
        auto run = [] (Engine& e, const Engine::Settings& st, std::vector<float>& L, std::vector<float>& R, size_t from, size_t to)
        { for (size_t i = from; i < to; i += 256) { float* io[2] { L.data() + i, R.data() + i }; e.process (io, 2, (int) std::min<size_t> (256, to - i), st); } };
        auto mag = [] (const std::vector<float>& v, double f)
        { double a = 0, b = 0, w = 0; const size_t n = 12000; for (size_t i = 0; i < n; ++i) { const double k = 0.5 - 0.5 * std::cos (2 * pi * i / n), ph = 2 * pi * f * i / 48000.0;
          a += k * v[24000 + i] * std::cos (ph); b += k * v[24000 + i] * std::sin (ph); w += k; } return 2 * std::sqrt (a * a + b * b) / w; };
        Engine::Settings st; st.format = 0; st.wow = 0; st.flutter = 0; st.hiss = 0; st.machineWF = 0;
        const size_t n = 48000;
        std::vector<float> L (n), R (n);
        auto sine = [&] (double f, double a) { for (size_t i = 0; i < n; ++i) L[i] = R[i] = (float) (a * std::sin (2 * pi * f * i / 48000.0)); };
        { Engine e; e.prepare (48000, 256); auto s = st; s.inputDb = 9; sine (7000, 1.0); run (e, s, L, R, 0, n);
          const double al = 20 * std::log10 ((mag (L, 5000) + 1e-12) / mag (L, 7000));      // harmonique 35 kHz repliee a 13 kHz / 5 kHz
          std::printf ("repliement 7 kHz fort : %.1f dB\n", al); if (al > -60) ++fails; }
        for (double lvl : { -35.0, -25.0, -15.0 })
        {
            double m[2];
            for (int nr = 0; nr < 2; ++nr) { Engine e; e.prepare (48000, 256); auto s = st; s.format = 4; s.nr = nr != 0; sine (3000, std::pow (10.0, lvl / 20)); run (e, s, L, R, 0, n); m[nr] = mag (L, 3000); }
            const double d = 20 * std::log10 (m[1] / m[0]);
            std::printf ("reducteur de bruit a %.0f dBFS : %+.2f dB\n", lvl, d); if (std::abs (d) > 1.0) ++fails;
        }
        { Engine e; e.prepare (48000, 256); auto s = st; s.format = 1; sine (200, 0.3); run (e, s, L, R, 0, 24064);
          s.format = 6; s.tone = 1; s.bias = 0; s.nr = true; run (e, s, L, R, 24064, n);
          double mx = 0; for (size_t i = 20000; i < n; ++i) mx = std::max (mx, (double) std::abs (L[i] - L[i - 1]));
          std::printf ("changement de reglages : plus grand saut %.3f\n", mx); if (mx > 0.03) ++fails; }
    }
    std::printf (fails ? "ECHEC (%d)\n" : "OK\n", fails);
    return fails ? 1 : 0;
}
