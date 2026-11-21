#pragma once
// TOLANA (NINE HANDS | DSP) - moteur de bande magnetique : magnetophones de studio (30 / 15 / 7,5 / 3,75 IPS),
// cassettes (chrome type II, ferrique type I) et microcassette.
//
// Chaine (par canal), dans l'ordre physique :
//   niveau d'enregistrement -> [codeur NR] -> pre-accentuation d'enregistrement
//   -> hysteresis magnetique de Jiles-Atherton (resolution RK2, suréchantillonnage 2x, comme ChowTape)
//   -> support : variations de vitesse (wow / flutter, ligne a retard interpolee), decrochages, souffle de bande
//   -> lecture : desaccentuation, pertes de tete (entrefer / espacement), bosse de tete + creux, coupe-bas
//   -> [decodeur NR] -> biais (brillance), TONE -> sortie, MIX (chemin sec compense en latence).
// Aucun appel a JUCE : ce fichier se compile seul (test du moteur, dsp_test.cpp).
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>
#include <algorithm>

namespace tolana
{
constexpr double pi = 3.14159265358979323846;

//------------------------------------------------------------------------------ formats
struct Format
{
    const char* name;      // nom court (selecteur)
    const char* longName;  // nom de la ligne d'etat
    double ips;            // vitesse de defilement (pouces / s), pour les bobines
    double emphFc, emphDb; // pre-accentuation (plateau aigu) : NAB / IEC / 120 us / 70 us
    double lossFc;         // pertes de lecture (entrefer + espacement), Hz
    double bumpF, bumpDb;  // bosse de tete
    double hpF;            // coupe-bas de la tete de lecture
    double hissDb;         // souffle (dBFS RMS, HISS a midi)
    double wow, flutter;   // pleurage / scintillement propres a la machine (fraction de vitesse)
    double flutHz;         // frequence du cabestan
    double headroomDb;     // marge avant saturation (negatif = sature plus tot)
    bool cassette;         // pour l'affichage (bobines lentes) et le NR
};

inline const Format& format (int i)
{
    static const Format f[] = {
        { "30 IPS", "Studio 30 IPS",    30.0,  6000.0,  4.0, 24000.0,  92.0, 1.8, 26.0, -79.0, 0.00025, 0.00025, 15.6,  2.0, false },
        { "15 IPS", "Studio 15 IPS",    15.0,  3200.0,  6.0, 19500.0,  54.0, 3.0, 20.0, -73.0, 0.00040, 0.00045,  9.8,  0.0, false },
        { "7½ IPS", "Studio 7½ IPS",     7.5,  1800.0,  8.0, 14500.0,  38.0, 3.2, 17.0, -66.0, 0.00090, 0.00100,  6.2, -1.0, false },
        { "3¾ IPS", "Home deck 3¾ IPS",  3.75, 1300.0, 10.0,  9500.0,  27.0, 2.6, 16.0, -59.0, 0.00200, 0.00220,  4.1, -2.0, false },
        { "CHROME", "Cassette chrome",   1.875, 2270.0,  9.0, 14500.0,  72.0, 1.5, 28.0, -57.0, 0.00160, 0.00150, 11.0, -2.0, true  },
        { "FERRIC", "Cassette ferric",   1.875, 1330.0, 10.0, 11500.0,  66.0, 1.6, 30.0, -53.0, 0.00220, 0.00200, 11.0, -4.0, true  },
        { "MICRO",  "Microcassette",     0.94, 1000.0, 10.0,  5600.0, 140.0, 1.2, 110.0, -45.0, 0.00500, 0.00450, 19.0, -7.0, true  },
    };
    return f[std::clamp (i, 0, 6)];
}
constexpr int numFormats = 7;

//------------------------------------------------------------------------------ outils
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    inline double process (double x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void reset() { z1 = z2 = 0; }
    void set (double nb0, double nb1, double nb2, double a0, double na1, double na2)
    {
        b0 = nb0 / a0; b1 = nb1 / a0; b2 = nb2 / a0; a1 = na1 / a0; a2 = na2 / a0;
    }
    void identity() { set (1, 0, 0, 1, 0, 0); }
    void lowpass (double fs, double f, double q)
    {
        f = std::min (f, fs * 0.47);
        const double w = 2 * pi * f / fs, c = std::cos (w), al = std::sin (w) / (2 * q);
        set ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void highpass (double fs, double f, double q)
    {
        const double w = 2 * pi * f / fs, c = std::cos (w), al = std::sin (w) / (2 * q);
        set ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void peak (double fs, double f, double q, double db)
    {
        f = std::min (f, fs * 0.47);
        const double A = std::pow (10.0, db / 40.0), w = 2 * pi * f / fs, c = std::cos (w), al = std::sin (w) / (2 * q);
        set (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    void highShelf (double fs, double f, double db, double s = 0.8)
    {
        f = std::min (f, fs * 0.45);
        const double A = std::pow (10.0, db / 40.0), w = 2 * pi * f / fs, c = std::cos (w), sn = std::sin (w);
        const double al = sn / 2 * std::sqrt ((A + 1 / A) * (1 / s - 1) + 2), sq = 2 * std::sqrt (A) * al;
        set (A * ((A + 1) + (A - 1) * c + sq), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - sq),
             (A + 1) - (A - 1) * c + sq, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - sq);
    }
};

struct Rng
{
    uint64_t s = 0x9E3779B97F4A7C15ull;
    explicit Rng (uint64_t seed = 1) { s ^= seed * 0xD1B54A32D192ED03ull; if (! s) s = 1; }
    inline double uni()      // [-1, 1)
    {
        s ^= s << 13; s ^= s >> 7; s ^= s << 17;
        return (double) (s >> 11) * (2.0 / 9007199254740992.0) - 1.0;
    }
    inline double gauss() { return (uni() + uni() + uni() + uni()) * 0.8660254; }   // ~N(0,1)
    inline double unit01() { return 0.5 * (uni() + 1.0); }
};

// bruit basse frequence normalise (~ variance 1) : bruit blanc filtre passe-bas 2 poles
struct SlowNoise
{
    double a = 0, y1 = 0, y2 = 0, norm = 1;
    void set (double fs, double fc)
    {
        a = 1.0 - std::exp (-2 * pi * fc / fs);
        norm = std::sqrt (2.0 / std::max (1e-9, a)) * 0.7;     // compense la baisse de variance due au filtrage
    }
    inline double next (Rng& r)
    {
        y1 += a * (r.gauss() - y1);
        y2 += a * (y1 - y2);
        return y2 * norm;
    }
};

//------------------------------------------------------------------------------ suréchantillonnage 2x (demi-bande, phase lineaire)
class HalfBand
{
public:
    static constexpr int taps = 63, half = (taps - 1) / 2;
    HalfBand()
    {
        double sum = 0;
        for (int i = 0; i < taps; ++i)
        {
            const int n = i - half;
            const double sinc = n == 0 ? 0.5 : std::sin (pi * n / 2.0) / (pi * n);
            const double w = 0.42 - 0.5 * std::cos (2 * pi * i / (taps - 1)) + 0.08 * std::cos (4 * pi * i / (taps - 1));   // Blackman
            h[i] = sinc * w; sum += h[i];
        }
        for (auto& v : h) v /= sum;
        reset();
    }
    void reset() { std::fill (std::begin (bu), std::end (bu), 0.0); std::fill (std::begin (bd), std::end (bd), 0.0); pu = pd = 0; }
    // une entree -> deux sorties a 2 fs
    inline void up (double x, double& o0, double& o1)
    {
        // insertion de zeros : x a l'instant pair, 0 a l'instant impair (gain 2)
        push (bu, pu, 2.0 * x); o0 = conv (bu, pu);
        push (bu, pu, 0.0);     o1 = conv (bu, pu);
    }
    // deux entrees a 2 fs -> une sortie
    inline double down (double a, double b)
    {
        push (bd, pd, a);
        push (bd, pd, b);
        return conv (bd, pd);
    }
    static constexpr int latencyBase = half;    // en echantillons a fs (montee + descente)
private:
    double h[taps];
    double bu[taps * 2], bd[taps * 2];
    int pu = 0, pd = 0;
    static inline void push (double* b, int& p, double v) { p = (p + 1) % taps; b[p] = v; b[p + taps] = v; }
    inline double conv (const double* b, int p) const
    {
        // b[p] = plus recent ; b[p+1 ... p+taps-1] (via doublement) = plus anciens
        double s = 0;
        const double* x = b + p + 1;   // x[0] = le plus ancien
        for (int i = 0; i < taps; ++i) s += h[i] * x[i];
        return s;
    }
};

//------------------------------------------------------------------------------ hysteresis de Jiles-Atherton
class Hysteresis
{
public:
    void prepare (double fsOver) { T = 1.0 / fsOver; reset(); }
    void reset() { M = Hn = Hdn = 0; }
    void setParams (double drive01, double width01)
    {
        Ms = 1.0;
        a = Ms / (0.01 + 6.0 * drive01);
        c = std::sqrt (std::max (0.0, 1.0 - width01)) - 0.01;
        if (c < 0.0) c = 0.0;
    }
    inline double process (double H)
    {
        const double Hd = (1.0 + dAlpha) / T * (H - Hn) - dAlpha * Hdn;
        const double k1 = T * dMdt (M, Hn, Hdn);
        const double k2 = T * dMdt (M + 0.5 * k1, 0.5 * (H + Hn), 0.5 * (Hd + Hdn));
        double Mn = M + k2;
        if (! std::isfinite (Mn)) Mn = 0.0;
        M = std::clamp (Mn, -1.2 * Ms, 1.2 * Ms);
        Hn = H; Hdn = Hd;
        return M;
    }
private:
    static inline double langevin (double x)
    {
        if (std::abs (x) < 1.0e-4) return x / 3.0;
        return 1.0 / std::tanh (x) - 1.0 / x;
    }
    static inline double langevinD (double x)
    {
        if (std::abs (x) < 1.0e-4) return 1.0 / 3.0;
        const double t = std::tanh (x);
        return 1.0 / (x * x) - 1.0 / (t * t) + 1.0;
    }
    inline double dMdt (double m, double h, double hd) const
    {
        const double Q = (h + alpha * m) / a;
        const double Mdiff = Ms * langevin (Q) - m;
        const double delta = hd >= 0.0 ? 1.0 : -1.0;
        const double deltaM = ((delta > 0) == (Mdiff > 0)) ? 1.0 : 0.0;
        const double Lp = langevinD (Q);
        const double den = 1.0 - c * alpha * (Ms / a) * Lp;
        const double t1den = (1.0 - c) * delta * k - alpha * Mdiff;
        const double t1 = std::abs (t1den) > 1.0e-12 ? ((1.0 - c) * deltaM * Mdiff / t1den) * hd : 0.0;
        const double t2 = c * (Ms / a) * hd * Lp;
        return std::abs (den) > 1.0e-12 ? (t1 + t2) / den : 0.0;
    }
    double T = 1.0 / 96000.0, M = 0, Hn = 0, Hdn = 0;
    double Ms = 1.0, a = 0.4, c = 0.3;
    static constexpr double k = 0.47875, alpha = 1.6e-3, dAlpha = 0.75;
};

//------------------------------------------------------------------------------ moteur
class Engine
{
public:
    struct Settings
    {
        int format = 1;
        double inputDb = 0, outputDb = 0;
        double bias = 0.5, bump = 0.5, tone = 0.5, wow = 0.1, flutter = 0.1, hiss = 0.25, age = 0.0, mix = 1.0;
        bool play = true, nr = false, link = true;
        double machineWF = 1.0;    // pleurage / scintillement propres a la machine (1 = reel ; 0 pour les mesures)
        // bobine tenue a la main (scratch) : la bande suit la main (1 = vitesse normale, 0 = arretee, < 0 = en arriere) ;
        // au lacher, le moteur la ramene a sa vitesse puis la lecture se recale (fondu) sur le direct
        bool hold = false;
        double holdSpeed = 0.0;
    };

    static constexpr double maxScratchSec = 8.0;    // memoire de bande disponible pour le scratch

    static constexpr double baseDelayMs = 12.0;     // retard moyen de la ligne de pleurage (latence)

    void prepare (double sampleRate, int /*maxBlock*/)
    {
        fs = sampleRate;
        const int dl = (int) std::ceil (fs * 0.045) + 8;
        const int tl = (int) std::ceil (fs * (0.045 + maxScratchSec)) + 16;
        for (auto& ch : chans)
        {
            ch.line.assign ((size_t) tl, 0.0f);
            ch.dry.assign ((size_t) dl, 0.0);
            ch.wp = ch.dwp = 0;
            ch.hb.reset(); ch.hy.prepare (2.0 * fs);
            ch.env = ch.nrEncEnv = ch.nrDecEnv = 0;
            ch.vu = 0;
        }
        baseDelay = baseDelayMs * 0.001 * fs;
        maxLag = maxScratchSec * fs;
        kHand = 1.0 - std::exp (-1.0 / (0.006 * fs));      // la bande suit la main en ~6 ms
        kMotor = 1.0 - std::exp (-1.0 / (0.11 * fs));      // moteur : retour a la vitesse en ~0,35 s
        kXf = 1.0 / (0.05 * fs);                            // recalage sur le direct : fondu de 50 ms
        tapeV = 1.0; extraLag = 0.0; xf = -1.0;
        latency = (int) std::lround (baseDelay) + HalfBand::latencyBase;
        wowN.set (fs, 0.9); flutN.set (fs, 14.0); scrapeN.set (fs, 90.0); ageN.set (fs, 0.6); crinkleN.set (fs, 25.0);
        lastFormat = -1; lastBias = lastBump = lastTone = lastAge = -1;
        dly = 0; phaseW = phaseW2 = phaseF = 0;
        dropT = 0; dropLen = 0; dropDepth = 0;
        playMix = 1.0; first = true;
        calibrate();
    }

    int latencySamples() const { return latency; }

    // vitesse instantanee de la bande (1 = nominale) et lecture en cours : pour les bobines de l'interface
    double speedVisual() const { return speedNow; }
    double vuLevel (int ch) const { return chans[(size_t) std::clamp (ch, 0, 1)].vu; }

    void process (float* const* io, int numCh, int n, const Settings& st)
    {
        updateFilters (st);
        const auto& F = format (st.format);
        const double inG  = std::pow (10.0, (st.inputDb + F.headroomDb * -1.0) / 20.0);
        const double outDb = st.outputDb - (st.link ? st.inputDb : 0.0);
        const double outG = std::pow (10.0, (outDb + F.headroomDb) / 20.0);     // la marge de la bande ne change pas le niveau petit signal
        const double mix = std::clamp (st.mix, 0.0, 1.0);
        if (first) { gIn = inG; gOut = outG; gMix = mix; first = false; }

        // vitesses : pleurage + scintillement (machine + reglages + usure)
        const double age = std::clamp (st.age, 0.0, 1.0);
        const double wowDev = F.wow * st.machineWF + 0.022 * st.wow * st.wow + 0.004 * age;
        const double flutDev = F.flutter * st.machineWF + 0.0075 * st.flutter * st.flutter + 0.0025 * age;
        const double wowHz = 0.55 + 0.25 * st.wow;
        const double hissAmp = st.hiss <= 0.0005 ? 0.0
            : std::pow (10.0, (F.hissDb + 4.0 * age) / 20.0) * std::pow (st.hiss / 0.5, 2.0) * hissCal;
        const double dropRate = 3.0 * age * age;           // decrochages par seconde
        const double ageWobble = 0.09 * age;
        const double ts = 1.0 / fs;
        const double leak = 1.0 - 2 * pi * 0.04 / fs;     // l'ecart de retard revient doucement au centre
        const double playTarget = st.play ? 1.0 : 0.0;
        const double kSmooth = 1.0 - std::exp (-1.0 / (0.02 * fs));
        const double kPlay = 1.0 - std::exp (-1.0 / (0.03 * fs));
        const double vuK = 1.0 - std::exp (-1.0 / (0.3 * fs / 2.2));   // VU : 300 ms pour 99 %
        const int nc = std::min (2, numCh);

        for (int i = 0; i < n; ++i)
        {
            gIn += (inG - gIn) * kSmooth; gOut += (outG - gOut) * kSmooth; gMix += (mix - gMix) * kSmooth;
            playMix += (playTarget - playMix) * kPlay;

            // ---- vitesse de la bande (meme support pour les deux pistes)
            phaseW += wowHz * ts; if (phaseW >= 1) phaseW -= 1;
            phaseW2 += wowHz * 1.73 * ts; if (phaseW2 >= 1) phaseW2 -= 1;
            phaseF += F.flutHz * ts; if (phaseF >= 1) phaseF -= 1;
            const double s = wowDev * (0.62 * std::sin (2 * pi * phaseW) + 0.22 * std::sin (2 * pi * phaseW2) + 0.55 * wowN.next (rng))
                           + flutDev * (0.55 * std::sin (2 * pi * phaseF) + 0.45 * flutN.next (rng) + 0.12 * scrapeN.next (rng));
            dly = dly * leak - s;          // retard (en echantillons) = - integrale de l'ecart de vitesse
            dly = std::clamp (dly, -0.9 * baseDelay, 0.9 * baseDelay);

            // ---- bobine tenue a la main (scratch) / moteur
            tapeV += ((st.hold ? std::clamp (st.holdSpeed, -4.0, 4.0) : 1.0) - tapeV) * (st.hold ? kHand : kMotor);
            extraLag = std::clamp (extraLag + (1.0 - tapeV), 0.0, maxLag);
            if (! st.hold && xf < 0.0 && extraLag > 0.5 && std::abs (1.0 - tapeV) < 0.02) xf = 0.0;   // recalage apres le lacher
            if (xf >= 0.0 && (xf += kXf) >= 1.0) { xf = -1.0; extraLag = 0.0; }
            if (st.hold) xf = -1.0;
            speedNow = (1.0 + s) * tapeV;
            const double readDelay = baseDelay + dly + extraLag;
            const double liveDelay = baseDelay + dly;
            const double headGain = std::min (1.5, std::pow (std::abs (tapeV), 0.6));   // tension de lecture ~ vitesse de la bande
            const double xa = xf >= 0.0 ? std::sin (0.5 * pi * xf) : 0.0, xb = xf >= 0.0 ? std::cos (0.5 * pi * xf) : 1.0;

            // ---- decrochages (usure) : creux de niveau + perte d'aigus, meme support pour les deux pistes
            double drop = 0.0;
            if (dropLen > 0)
            {
                const double t = dropT / dropLen;
                drop = dropDepth * std::sin (pi * t) * std::sin (pi * t);
                if (++dropT >= dropLen) dropLen = 0;
            }
            else if (dropRate > 0 && rng.unit01() < dropRate / fs)
            {
                dropLen = fs * (0.03 + 0.22 * rng.unit01());
                dropT = 0;
                dropDepth = (0.35 + 0.6 * rng.unit01()) * (0.4 + 0.6 * age);
            }
            const double wob = 1.0 + ageWobble * ageN.next (rng) * 0.35 + 0.02 * age * crinkleN.next (rng);

            for (int c = 0; c < nc; ++c)
            {
                auto& ch = chans[(size_t) c];
                const double x = io[c][i];
                // chemin sec retarde de la meme latence
                ch.dry[(size_t) ch.dwp] = x;
                const int L = (int) ch.dry.size();
                int ri = ch.dwp - latency; if (ri < 0) ri += L;
                const double dryOut = ch.dry[(size_t) ri];
                ch.dwp = (ch.dwp + 1) % L;

                // ---- enregistrement
                double v = x * gIn;
                if (st.nr) v = nrEncode (ch, v);
                v = ch.preEmph.process (v);
                double o0, o1;
                ch.hb.up (v, o0, o1);
                o0 = ch.hy.process (o0 * hScale) * makeup;
                o1 = ch.hy.process (o1 * hScale) * makeup;
                v = ch.hb.down (o0, o1);

                // ---- support : pleurage / scintillement (ligne a retard, interpolation de Lagrange d'ordre 3)
                ch.line[(size_t) ch.wp] = (float) v;
                v = readLine (ch, readDelay) * xb;
                if (xf >= 0.0) v += readLine (ch, liveDelay) * xa;
                v *= headGain;
                ch.wp = (ch.wp + 1) % (int) ch.line.size();

                // decrochage : niveau + aigus
                if (drop > 1e-6)
                {
                    const double lp = ch.dropLp.process (v);
                    v = (v * (1.0 - drop) + lp * drop) * (1.0 - 0.75 * drop);
                }
                else ch.dropLp.process (v);
                v *= wob;

                // souffle de bande (apparait sur le support, avant l'egalisation de lecture), un peu module par le signal
                ch.env += (std::abs (v) - ch.env) * 0.0005;
                if (hissAmp > 0)
                {
                    const double w = ch.hissHp.process (rngs[(size_t) c].gauss());
                    v += w * hissAmp * (1.0 + 1.5 * std::min (1.0, ch.env * 3.0));
                }

                // ---- lecture
                v = ch.deEmph.process (v);
                v = ch.loss1.process (v);
                v = ch.loss2.process (v);
                v = ch.bump.process (v);
                v = ch.dip.process (v);
                v = ch.hp.process (v);
                if (st.nr) v = nrDecode (ch, v);
                v = ch.biasShelf.process (v);
                v = ch.toneShelf.process (v);
                v = ch.dc.process (v);
                v *= gOut;

                double out = v * gMix + dryOut * (1.0 - gMix);
                out = out * playMix + dryOut * (1.0 - playMix);
                if (! std::isfinite (out)) { out = 0.0; resetChannel (ch); }
                // VU (apres le gain de sortie, sur le signal entendu)
                ch.vu += (std::abs (out) * 1.11 - ch.vu) * vuK;
                io[c][i] = (float) out;
            }
        }
    }

private:
    struct Chan
    {
        std::vector<float> line;
        std::vector<double> dry;
        int wp = 0, dwp = 0;
        HalfBand hb;
        Hysteresis hy;
        Biquad preEmph, deEmph, loss1, loss2, bump, dip, hp, biasShelf, toneShelf, dc, hissHp, dropLp;
        Biquad nrEncHf, nrDecHf, nrEncSh, nrDecSh;
        double env = 0, nrEncEnv = 0, nrDecEnv = 0, vu = 0;
    };

    void resetChannel (Chan& ch)
    {
        ch.hy.reset(); ch.hb.reset();
        for (auto* b : { &ch.preEmph, &ch.deEmph, &ch.loss1, &ch.loss2, &ch.bump, &ch.dip, &ch.hp, &ch.biasShelf,
                         &ch.toneShelf, &ch.dc, &ch.hissHp, &ch.dropLp, &ch.nrEncHf, &ch.nrDecHf })
            b->reset();
        std::fill (ch.line.begin(), ch.line.end(), 0.0f);
    }

    // lecture interpolee (Lagrange d'ordre 3) a « delay » echantillons derriere l'ecriture
    static inline double readLine (const Chan& ch, double delay)
    {
        const int LL = (int) ch.line.size();
        double rp = (double) ch.wp - delay;
        while (rp < 0) rp += LL;
        const int i1 = (int) rp; const double fr = rp - i1;
        const double y0 = ch.line[(size_t) ((i1 - 1 + LL) % LL)], y1 = ch.line[(size_t) (i1 % LL)],
                     y2 = ch.line[(size_t) ((i1 + 1) % LL)], y3 = ch.line[(size_t) ((i1 + 2) % LL)];
        return y1 + fr * (0.5 * (y2 - y0) + fr * ((y0 - 2.5 * y1 + 2 * y2 - 0.5 * y3) + fr * (0.5 * (y3 - y0) + 1.5 * (y1 - y2))));
    }

    // Reduction de bruit facon Dolby B : plateau aigu glissant, +10 dB a bas niveau a l'enregistrement,
    // l'inverse a la lecture (le souffle est abaisse ; l'usure et les pertes de la bande font « respirer » le decodage)
    inline double nrEncode (Chan& ch, double v)
    {
        const double hf = ch.nrEncHf.process (v);
        ch.nrEncEnv += (std::abs (hf) - ch.nrEncEnv) * (std::abs (hf) > ch.nrEncEnv ? nrAtt : nrRel);
        const double g = 1.0 + 2.16 * std::clamp (1.0 - ch.nrEncEnv / 0.06, 0.0, 1.0);    // jusqu'a +10 dB
        return v + hf * (g - 1.0);
    }
    inline double nrDecode (Chan& ch, double v)
    {
        const double hf = ch.nrDecHf.process (v);
        ch.nrDecEnv += (std::abs (hf) / 2.0 - ch.nrDecEnv) * (std::abs (hf) / 2.0 > ch.nrDecEnv ? nrAtt : nrRel);
        const double g = 1.0 + 2.16 * std::clamp (1.0 - ch.nrDecEnv / 0.06, 0.0, 1.0);
        return v - hf * (1.0 - 1.0 / g);
    }

    void updateFilters (const Settings& st)
    {
        const double age = std::clamp (st.age, 0.0, 1.0);
        if (st.format == lastFormat && st.bias == lastBias && st.bump == lastBump && st.tone == lastTone && age == lastAge) return;
        lastFormat = st.format; lastBias = st.bias; lastBump = st.bump; lastTone = st.tone; lastAge = age;
        const auto& F = format (st.format);
        // biais : sous-polarise (gauche) = plus brillant et plus de distorsion ; sur-polarise (droite) = plus sombre, plus propre
        const double b = std::clamp (st.bias, 0.0, 1.0);
        const double width = 0.30 + 0.55 * b;
        const double drive = 0.35 + 0.25 * (1.0 - b);
        const double lossFc = F.lossFc * (1.0 - 0.55 * age) * (0.85 + 0.3 * (1.0 - b));
        const double bumpK = 2.0 * std::clamp (st.bump, 0.0, 1.0);
        for (auto& ch : chans)
        {
            ch.hy.setParams (drive, width);
            ch.preEmph.highShelf (fs, F.emphFc, F.emphDb, 0.7);
            ch.deEmph.highShelf (fs, F.emphFc, -F.emphDb, 0.7);
            ch.loss1.lowpass (fs, lossFc, 0.62);
            ch.loss2.lowpass (fs, std::min (fs * 0.45, lossFc * 1.6), 0.55);
            ch.bump.peak (fs, F.bumpF, 1.1, F.bumpDb * bumpK);
            ch.dip.peak (fs, F.bumpF * 2.1, 1.3, -0.45 * F.bumpDb * bumpK);
            ch.hp.highpass (fs, F.hpF, 0.62);
            ch.biasShelf.highShelf (fs, 6500.0, (0.5 - b) * 5.0, 0.7);
            ch.toneShelf.highShelf (fs, 2600.0, (std::clamp (st.tone, 0.0, 1.0) - 0.5) * 14.0, 0.6);
            ch.dc.highpass (fs, 8.0, 0.7071);
            ch.hissHp.highpass (fs, 250.0, 0.6);
            ch.dropLp.lowpass (fs, 1600.0, 0.6);
            ch.nrEncHf.highpass (fs, 1500.0, 0.6);
            ch.nrDecHf.highpass (fs, 1500.0, 0.6);
        }
        // compensation de gain de l'hysteresis (gain petit signal = 1) pour ce biais
        makeup = interpMakeup (width, drive);
    }

    // mesure du gain petit signal de l'hysteresis sur une grille de reglages (fait une fois dans prepare)
    void calibrate()
    {
        for (int i = 0; i < calN; ++i)
        {
            const double b = (double) i / (calN - 1);
            const double width = 0.30 + 0.55 * b, drive = 0.35 + 0.25 * (1.0 - b);
            Hysteresis h; h.prepare (96000.0); h.setParams (drive, width);
            double sIn = 0, sOut = 0;
            for (int t = 0; t < 9600; ++t)
            {
                const double xin = 0.05 * std::sin (2 * pi * 500.0 * t / 96000.0);
                const double y = h.process (xin * hScale);
                if (t > 4800) { sIn += xin * xin; sOut += y * y; }
            }
            calWidth[i] = width; calGain[i] = std::sqrt (sIn / std::max (1e-12, sOut));
        }
        // souffle : etalonnage de la chaine de lecture (le souffle passe par la desaccentuation et les pertes)
        hissCal = 1.0;
    }
    double interpMakeup (double width, double) const
    {
        const double t = std::clamp ((width - 0.30) / 0.55, 0.0, 1.0) * (calN - 1);
        const int i = std::min (calN - 2, (int) t); const double f = t - i;
        return calGain[i] * (1 - f) + calGain[i + 1] * f;
    }

    static constexpr int calN = 9;
    double calWidth[calN] {}, calGain[calN] {};
    static constexpr double hScale = 0.85;           // niveau d'entree -> champ H (0 dBFS ~ saturation douce)
    double makeup = 1.0, hissCal = 1.0;
    double fs = 48000.0, baseDelay = 576.0;
    int latency = 0;
    Chan chans[2];
    Rng rng { 7 };
    Rng rngs[2] { Rng (11), Rng (23) };
    SlowNoise wowN, flutN, scrapeN, ageN, crinkleN;
    double maxLag = 384000.0, tapeV = 1.0, extraLag = 0.0, xf = -1.0, kHand = 0.003, kMotor = 0.0002, kXf = 0.0005;
    double dly = 0, phaseW = 0, phaseW2 = 0, phaseF = 0, speedNow = 1.0;
    double dropT = 0, dropLen = 0, dropDepth = 0;
    double gIn = 1, gOut = 1, gMix = 1, playMix = 1;
    bool first = true;
    int lastFormat = -1;
    double lastBias = -1, lastBump = -1, lastTone = -1, lastAge = -1;
    static constexpr double nrAtt = 0.004, nrRel = 0.0004;
};
} // namespace tolana
