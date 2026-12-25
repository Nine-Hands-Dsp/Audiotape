#pragma once
// TOLANA (NINE HANDS | DSP) - moteur de bande magnetique : magnetophones de studio (30 / 15 / 7,5 / 3,75 IPS),
// cassettes (chrome type II, ferrique type I) et microcassette.
// Chaine (par canal), dans l'ordre physique :
//   niveau d'enregistrement -> [codeur NR] -> pre-accentuation d'enregistrement
//   -> hysteresis magnetique de Jiles-Atherton (resolution RK2, surechantillonnage 8x jusqu'a 50 kHz, 4x jusqu'a 100 kHz)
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
    bool cassette;         // pour l'affichage (bobines lentes), le NR et l'azimut
    double crossDb;        // diaphonie entre pistes
};

inline const Format& format (int i)
{
    static const Format f[] = {
        { "30 IPS", "Studio 30 IPS",    30.0,  6000.0,  4.0, 32000.0,  92.0, 1.8, 26.0, -79.0, 0.00025, 0.00025, 15.6,  2.0, false, -58.0 },
        { "15 IPS", "Studio 15 IPS",    15.0,  3200.0,  6.0, 25000.0,  54.0, 3.0, 20.0, -73.0, 0.00040, 0.00045,  9.8,  0.0, false, -55.0 },
        { "7½ IPS", "Studio 7½ IPS",     7.5,  1800.0,  8.0, 20000.0,  38.0, 3.2, 17.0, -66.0, 0.00090, 0.00100,  6.2, -1.0, false, -50.0 },
        { "3¾ IPS", "Home deck 3¾ IPS",  3.75, 1300.0, 10.0, 14000.0,  27.0, 2.6, 16.0, -59.0, 0.00200, 0.00220,  4.1, -2.0, false, -45.0 },
        { "CHROME", "Cassette chrome",   1.875, 2270.0,  9.0, 18500.0,  72.0, 1.5, 28.0, -57.0, 0.00160, 0.00150, 11.0, -2.0, true,  -40.0 },
        { "FERRIC", "Cassette ferric",   1.875, 1330.0, 10.0, 15500.0,  66.0, 1.6, 30.0, -53.0, 0.00220, 0.00200, 11.0, -4.0, true,  -37.0 },
        { "MICRO",  "Microcassette",     0.94, 1000.0, 10.0,  5600.0, 140.0, 1.2, 110.0, -45.0, 0.00500, 0.00450, 19.0, -7.0, true,  -30.0 },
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

//------------------------------------------------------------------------------ surechantillonnage (demi-bandes en cascade, phase lineaire)
// Un etage 2x a N = 4k+3 coefficients : un sur deux est nul, seuls les impairs (+ le central 0,5) sont calcules.
class HalfBand
{
public:
    static constexpr int maxTaps = 95;
    void design (int n)
    {
        taps = n; half = (n - 1) / 2; pairs = (half + 1) / 2;
        double sum = 0;
        for (int j = 0; j < pairs; ++j)
        {
            const int k = 2 * j + 1, i = half + k;
            const double sinc = std::sin (pi * k / 2.0) / (pi * k);
            const double w = 0.42 - 0.5 * std::cos (2 * pi * i / (taps - 1)) + 0.08 * std::cos (4 * pi * i / (taps - 1));   // Blackman
            h[j] = sinc * w; sum += h[j];
        }
        for (int j = 0; j < pairs; ++j) h[j] *= 0.25 / sum;      // gain continu exactement 1
        reset();
    }
    void reset() { std::fill (std::begin (bu), std::end (bu), 0.0); std::fill (std::begin (bd), std::end (bd), 0.0); pu = pd = 0; }
    // une entree -> deux sorties a la frequence double
    inline void up (double x, double& o0, double& o1)
    {
        push (bu, pu, 2.0 * x); o0 = conv (bu, pu);
        push (bu, pu, 0.0);     o1 = conv (bu, pu);
    }
    inline double down (double a, double b)
    {
        push (bd, pd, a); push (bd, pd, b);
        return conv (bd, pd);
    }
    int delayHigh() const { return 2 * half; }        // montee + descente, en echantillons a la frequence haute
private:
    double h[(maxTaps + 1) / 4] {};
    double bu[maxTaps * 2] {}, bd[maxTaps * 2] {};
    int taps = 3, half = 1, pairs = 1, pu = 0, pd = 0;
    inline void push (double* b, int& p, double v) const { if (++p == taps) p = 0; b[p] = v; b[p + taps] = v; }
    inline double conv (const double* b, int p) const
    {
        const double* x = b + p + 1;                  // x[0] = le plus ancien
        double s = 0.5 * x[half];
        for (int j = 0; j < pairs; ++j) s += h[j] * (x[half - 2 * j - 1] + x[half + 2 * j + 1]);
        return s;
    }
};

// cascade 2x / 4x / 8x selon la frequence du projet : le traitement non lineaire tourne toujours vers 350-400 kHz
class Oversampler
{
public:
    static constexpr int maxFactor = 8;
    void prepare (double fs)
    {
        stages = fs <= 50000.0 ? 3 : (fs <= 100000.0 ? 2 : 1);
        const int n[3] = { 95, 31, 15 };
        int delayTop = 0;                             // retard total en echantillons a la frequence la plus haute
        for (int s = 0; s < stages; ++s) { st[s].design (n[s]); delayTop += st[s].delayHigh() << (stages - 1 - s); }
        const int f = factor();
        pad = (f - delayTop % f) % f;                 // complete a un nombre entier d'echantillons de base
        delay = (delayTop + pad) / f;
        reset();
    }
    void reset() { for (auto& s : st) s.reset(); std::fill (std::begin (pd), std::end (pd), 0.0); pp = 0; }
    int factor() const { return 1 << stages; }
    int delayBase() const { return delay; }
    inline void up (double x, double* out)
    {
        out[0] = x;
        for (int s = 0, n = 1; s < stages; ++s, n *= 2)
        {
            double t[maxFactor];
            for (int i = 0; i < n; ++i) st[s].up (out[i], t[2 * i], t[2 * i + 1]);
            for (int i = 0; i < 2 * n; ++i) out[i] = t[i];
        }
    }
    inline double down (double* v)
    {
        if (pad > 0)
            for (int i = 0; i < factor(); ++i) { const double t = pd[pp]; pd[pp] = v[i]; v[i] = t; if (++pp == pad) pp = 0; }
        for (int s = stages - 1; s >= 0; --s)
            for (int i = 0; i < (1 << s); ++i) v[i] = st[s].down (v[2 * i], v[2 * i + 1]);
        return v[0];
    }
private:
    HalfBand st[3];
    double pd[maxFactor] {};
    int stages = 3, pad = 0, pp = 0, delay = 0;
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
        for (auto& ch : chans) ch.os.prepare (fs);
        const int osDelay = chans[0].os.delayBase();
        latency = (int) std::lround (baseDelayMs * 0.001 * fs) + osDelay;
        baseDelay = latency - osDelay;                // nombre entier : aucune perte d'aigus a l'interpolation
        const int dl = latency + 8;
        const int tl = (int) std::ceil (fs * (0.045 + maxScratchSec)) + 16;
        for (auto& ch : chans)
        {
            ch.line.assign ((size_t) tl, 0.0f);
            ch.dry.assign ((size_t) dl, 0.0);
            ch.hy.prepare (fs * ch.os.factor());
        }
        maxLag = maxScratchSec * fs;
        kHand = tc (0.006);                                // la bande suit la main en ~6 ms
        kMotor = tc (0.11);                                // moteur : retour a la vitesse en ~0,35 s
        kXf = 1.0 / (0.05 * fs);                           // recalage sur le direct : fondu de 50 ms
        kEnv = tc (0.042); nrAtt = tc (0.005); nrRel = tc (0.05);
        kCtl = 1.0 - std::exp (-ctlPeriod / (0.02 * fs));
        hissRate = std::sqrt (fs / 48000.0);               // meme souffle dans la bande audio a toute frequence
        wowN.set (fs, 0.9); flutN.set (fs, 14.0); scrapeN.set (fs, 90.0); ageN.set (fs, 0.6); crinkleN.set (fs, 25.0); aziN.set (fs, 1.3);
        calibrate();
        reset();
    }

    // vide la memoire de bande et les filtres (arret / saut du transport) ; aucune allocation
    void reset()
    {
        for (auto& ch : chans)
        {
            std::fill (ch.line.begin(), ch.line.end(), 0.0f);
            std::fill (ch.dry.begin(), ch.dry.end(), 0.0);
            ch.wp = ch.dwp = 0;
            resetFilters (ch);
            ch.vu = 0;
        }
        tapeV = 1.0; extraLag = 0.0; xf = -1.0;
        dly = 0; phaseW = phaseW2 = phaseF = 0;
        dropT = 0; dropLen = 0; dropDepth = 0;
        ctlCount = 0; playMix = 1.0; fmtFade = 1.0; fmtHold = 0; first = true; dirtyFilters = true;
    }

    int latencySamples() const { return latency; }

    // vitesse instantanee de la bande (1 = nominale) et lecture en cours : pour les bobines de l'interface
    double speedVisual() const { return speedNow; }
    double vuLevel (int ch) const { return chans[(size_t) std::clamp (ch, 0, 1)].vu; }

    void process (float* const* io, int numCh, int n, const Settings& st)
    {
        const double mix = std::clamp (st.mix, 0.0, 1.0);
        const double ageT = std::clamp (st.age, 0.0, 1.0);
        const int wanted = std::clamp (st.format, 0, numFormats - 1);
        if (first)
        {
            fmt = wanted; sBias = st.bias; sBump = st.bump; sTone = st.tone; sAge = ageT; nrMix = st.nr ? 1.0 : 0.0;
            dirtyFilters = true;
        }

        const double ts = 1.0 / fs;
        const double leak = 1.0 - 2 * pi * 0.04 / fs;     // l'ecart de retard revient doucement au centre
        const double playTarget = st.play ? 1.0 : 0.0;
        const double kSmooth = tc (0.02);
        const double kPlay = tc (0.03);
        const double fadeOut = 1.0 / (0.012 * fs), fadeIn = 1.0 / (0.025 * fs);
        const double vuK = tc (0.3 / 2.2);                 // VU : 300 ms pour 99 %
        const int nc = std::min (2, numCh);

        const Format* F = &format (fmt);
        double inG = 1, outG = 1, wowDev = 0, flutDev = 0, hissAmp = 0, dropRate = 0, ageWobble = 0, cross = 0, wowHz = 0.55;
        bool refresh = true;

        for (int i = 0; i < n; ++i)
        {
            // ---- changement de machine / de bande : court silence de la bande, comme sur la vraie machine
            if (wanted != fmt)
            {
                fmtFade -= fadeOut;
                if (fmtFade <= 0.0)
                {
                    fmtFade = 0.0; fmt = wanted; F = &format (fmt);
                    for (auto& ch : chans) resetFilters (ch);
                    dirtyFilters = true; refresh = true;
                    fmtHold = latency;                      // laisse passer la bande enregistree avec l'ancien reglage
                }
            }
            else if (fmtHold > 0) --fmtHold;
            else if (fmtFade < 1.0) fmtFade = std::min (1.0, fmtFade + fadeIn);

            // ---- reglages lents : lisses et recalcules tous les 32 echantillons (aucun clic en automation)
            if (--ctlCount <= 0)
            {
                ctlCount = ctlPeriod; refresh = true;
                auto glide = [this] (double& v, double t) { if (std::abs (t - v) < 2.0e-4) { if (v != t) { v = t; dirtyFilters = true; } return; } v += (t - v) * kCtl; dirtyFilters = true; };
                glide (sBias, st.bias); glide (sBump, st.bump); glide (sTone, st.tone); glide (sAge, ageT);
            }
            if (refresh)
            {
                refresh = false;
                if (dirtyFilters) { dirtyFilters = false; updateFilters(); }
                const double age = sAge;
                inG  = std::pow (10.0, (st.inputDb - F->headroomDb) / 20.0);
                const double outDb = st.outputDb - (st.link ? st.inputDb : 0.0);
                outG = std::pow (10.0, (outDb + F->headroomDb) / 20.0);     // la marge de la bande ne change pas le niveau petit signal
                wowDev = F->wow * st.machineWF + 0.022 * st.wow * st.wow + 0.004 * age;
                flutDev = F->flutter * st.machineWF + 0.0075 * st.flutter * st.flutter + 0.0025 * age;
                wowHz = 0.55 + 0.25 * st.wow;
                hissAmp = st.hiss <= 0.0005 ? 0.0
                    : std::pow (10.0, (F->hissDb + 4.0 * age) / 20.0) * std::pow (st.hiss / 0.5, 2.0) * hissRate;
                dropRate = 3.0 * age * age;                 // decrochages par seconde
                ageWobble = 0.09 * age;
                cross = std::pow (10.0, F->crossDb / 20.0);
            }
            if (first) { gIn = inG; gOut = outG; gMix = mix; first = false; }

            gIn += (inG - gIn) * kSmooth; gOut += (outG - gOut) * kSmooth; gMix += (mix - gMix) * kSmooth;
            playMix += (playTarget - playMix) * kPlay;
            nrMix += ((st.nr ? 1.0 : 0.0) - nrMix) * kSmooth;

            // ---- vitesse de la bande (meme support pour les deux pistes)
            phaseW += wowHz * ts; if (phaseW >= 1) phaseW -= 1;
            phaseW2 += wowHz * 1.73 * ts; if (phaseW2 >= 1) phaseW2 -= 1;
            phaseF += F->flutHz * ts; if (phaseF >= 1) phaseF -= 1;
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

            // azimut : sur une cassette usee, la piste droite arrive avec un tres leger retard qui flotte
            const double azi = F->cassette ? sAge * (2.2 + 1.2 * std::clamp (aziN.next (rng), -1.5, 1.5)) * fs / 48000.0 : 0.0;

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
                dropDepth = (0.35 + 0.6 * rng.unit01()) * (0.4 + 0.6 * sAge);
            }
            const double wob = 1.0 + ageWobble * ageN.next (rng) * 0.35 + 0.02 * sAge * crinkleN.next (rng);

            double wet[2] {}, dryOut[2] {};
            for (int c = 0; c < nc; ++c)
            {
                auto& ch = chans[(size_t) c];
                const double x = io[c][i];
                // chemin sec retarde de la meme latence
                ch.dry[(size_t) ch.dwp] = x;
                const int L = (int) ch.dry.size();
                int ri = ch.dwp - latency; if (ri < 0) ri += L;
                dryOut[c] = ch.dry[(size_t) ri];
                ch.dwp = (ch.dwp + 1) % L;

                // ---- enregistrement (tout le non lineaire et l'egalisation tournent en surechantillonne)
                const double v0 = nrEncode (ch, x * gIn);
                double o[Oversampler::maxFactor];
                ch.os.up (v0, o);
                for (int k = 0, f = ch.os.factor(); k < f; ++k)
                {
                    double u = ch.preEmph.process (o[k]);
                    u = ch.hy.process (u * hScale) * makeup;
                    u = ch.deEmph.process (u);
                    u = ch.loss1.process (u);
                    if (fmt == numFormats - 1) u = ch.loss2.process (u);    // microcassette : bande passante tres etroite
                    o[k] = u;
                }
                double v = ch.os.down (o);

                // ---- support : pleurage / scintillement (ligne a retard, interpolation de Lagrange d'ordre 3)
                ch.line[(size_t) ch.wp] = (float) v;
                const double off = c == 1 ? azi : 0.0;
                v = readLine (ch, readDelay + off) * xb;
                if (xf >= 0.0) v += readLine (ch, liveDelay + off) * xa;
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

                // souffle de bande (lu par la meme tete : meme egalisation), un peu module par le signal
                ch.env += (std::abs (v) - ch.env) * kEnv;
                if (hissAmp > 0)
                {
                    double w = ch.hissHp.process (rngs[(size_t) c].gauss()) * hissAmp * (1.0 + 1.5 * std::min (1.0, ch.env * 3.0));
                    w = ch.hissLoss.process (ch.hissDe.process (w));
                    v += w;
                }

                // ---- lecture
                v = ch.bump.process (v);
                v = ch.dip.process (v);
                v = ch.hp.process (v);
                v = nrDecode (ch, v);
                v = ch.biasShelf.process (v);
                v = ch.toneShelf.process (v);
                wet[c] = ch.dc.process (v);
            }
            if (nc == 2)
            {
                const double l = wet[0];
                wet[0] += cross * wet[1];
                wet[1] += cross * l;
            }
            for (int c = 0; c < nc; ++c)
            {
                auto& ch = chans[(size_t) c];
                double out = wet[c] * gOut * fmtFade * gMix + dryOut[c] * (1.0 - gMix);
                out = out * playMix + dryOut[c] * (1.0 - playMix);
                if (! std::isfinite (out)) { out = 0.0; std::fill (ch.line.begin(), ch.line.end(), 0.0f); resetFilters (ch); dirtyFilters = true; }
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
        Oversampler os;
        Hysteresis hy;
        Biquad preEmph, deEmph, loss1, loss2, bump, dip, hp, biasShelf, toneShelf, dc, hissHp, hissDe, hissLoss, dropLp;
        Biquad nrEncHf, nrDecHf;
        double env = 0, nrEncEnv = 0, nrDecEnv = 0, vu = 0;
    };

    static void resetFilters (Chan& ch)
    {
        ch.hy.reset(); ch.os.reset();
        for (auto* b : { &ch.preEmph, &ch.deEmph, &ch.loss1, &ch.loss2, &ch.bump, &ch.dip, &ch.hp, &ch.biasShelf,
                         &ch.toneShelf, &ch.dc, &ch.hissHp, &ch.hissDe, &ch.hissLoss, &ch.dropLp, &ch.nrEncHf, &ch.nrDecHf })
            b->reset();
        ch.env = ch.nrEncEnv = ch.nrDecEnv = 0;
    }

    double tc (double seconds) const { return 1.0 - std::exp (-1.0 / (seconds * fs)); }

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

    // Reduction de bruit a compandeur (type B) : plateau aigu glissant, jusqu'a +10 dB a bas niveau a l'enregistrement.
    // Le decodeur resout exactement l'equation inverse du codeur : a bande parfaite, le son ressort intact ;
    // seuls les defauts de la bande (pertes, saturation, decrochages) le font « respirer », comme en vrai.
    // +10 dB sous -42 dBFS, puis compression 2:1 jusqu'a 0 dB a -22 dBFS. Le niveau code monte toujours avec l'entree
    // (loi monotone) : le decodeur n'a donc qu'une seule solution et suit le codeur a tous les niveaux.
    static double nrGain (double env) { return env <= 0.008 ? 3.1623 : (env >= 0.08 ? 1.0 : std::sqrt (0.08 / env)); }
    inline double nrEncode (Chan& ch, double v)
    {
        const double g = 1.0 + nrMix * (nrGain (ch.nrEncEnv) - 1.0);
        const double hf = ch.nrEncHf.process (v);
        ch.nrEncEnv += (std::abs (hf) - ch.nrEncEnv) * (std::abs (hf) > ch.nrEncEnv ? nrAtt : nrRel);
        return v + hf * (g - 1.0);
    }
    inline double nrDecode (Chan& ch, double x)
    {
        const double g = 1.0 + nrMix * (nrGain (ch.nrDecEnv) - 1.0);
        const double y = (x - (g - 1.0) * ch.nrDecHf.z1) / (1.0 + (g - 1.0) * ch.nrDecHf.b0);
        const double hf = ch.nrDecHf.process (y);
        ch.nrDecEnv += (std::abs (hf) - ch.nrDecEnv) * (std::abs (hf) > ch.nrDecEnv ? nrAtt : nrRel);
        return y;
    }

    void updateFilters()
    {
        const auto& F = format (fmt);
        const double age = sAge;
        // biais : sous-polarise (gauche) = plus brillant et plus de distorsion ; sur-polarise (droite) = plus sombre, plus propre
        const double b = std::clamp (sBias, 0.0, 1.0);
        const double width = 0.30 + 0.55 * b;
        const double drive = 0.35 + 0.25 * (1.0 - b);
        const double lossFc = F.lossFc * (1.0 - 0.55 * age) * (0.85 + 0.3 * (1.0 - b));
        const double bumpK = 2.0 * std::clamp (sBump, 0.0, 1.0);
        for (auto& ch : chans)
        {
            const double ofs = fs * ch.os.factor();
            ch.hy.setParams (drive, width);
            ch.preEmph.highShelf (ofs, F.emphFc, F.emphDb, 0.7);
            ch.deEmph.highShelf (ofs, F.emphFc, -F.emphDb, 0.7);
            ch.loss1.lowpass (ofs, lossFc, 0.62);
            ch.loss2.lowpass (ofs, lossFc * 1.6, 0.55);
            ch.hissDe.highShelf (fs, F.emphFc, -F.emphDb, 0.7);
            ch.hissLoss.lowpass (fs, lossFc, 0.62);
            ch.bump.peak (fs, F.bumpF, 1.1, F.bumpDb * bumpK);
            ch.dip.peak (fs, F.bumpF * 2.1, 1.3, -0.45 * F.bumpDb * bumpK);
            ch.hp.highpass (fs, F.hpF, 0.62);
            ch.biasShelf.highShelf (fs, 6500.0, (0.5 - b) * 5.0, 0.7);
            ch.toneShelf.highShelf (fs, 2600.0, (std::clamp (sTone, 0.0, 1.0) - 0.5) * 14.0, 0.6);
            ch.dc.highpass (fs, 8.0, 0.7071);
            ch.hissHp.highpass (fs, 250.0, 0.6);
            ch.dropLp.lowpass (fs, 1600.0, 0.6);
            ch.nrEncHf.highpass (fs, 1500.0, 0.6);
            ch.nrDecHf.highpass (fs, 1500.0, 0.6);
        }
        // compensation de gain de l'hysteresis (gain petit signal = 1) pour ce biais
        makeup = interpMakeup (width);
    }

    // mesure du gain petit signal de l'hysteresis sur une grille de reglages (fait une fois dans prepare)
    void calibrate()
    {
        for (int i = 0; i < calN; ++i)
        {
            const double b = (double) i / (calN - 1);
            const double width = 0.30 + 0.55 * b, drive = 0.35 + 0.25 * (1.0 - b);
            Hysteresis h; h.prepare (fs * chans[0].os.factor()); h.setParams (drive, width);
            double sIn = 0, sOut = 0;
            const double cr = fs * chans[0].os.factor();
            const int len = (int) (cr * 0.1);
            for (int t = 0; t < len; ++t)
            {
                const double xin = 0.05 * std::sin (2 * pi * 500.0 * t / cr);
                const double y = h.process (xin * hScale);
                if (t >= len / 2) { sIn += xin * xin; sOut += y * y; }
            }
            calGain[i] = std::sqrt (sIn / std::max (1e-12, sOut));
        }
    }
    double interpMakeup (double width) const
    {
        const double t = std::clamp ((width - 0.30) / 0.55, 0.0, 1.0) * (calN - 1);
        const int i = std::min (calN - 2, (int) t); const double f = t - i;
        return calGain[i] * (1 - f) + calGain[i + 1] * f;
    }

    static constexpr int calN = 9;
    static constexpr int ctlPeriod = 32;
    double calGain[calN] {};
    static constexpr double hScale = 0.85;           // niveau d'entree -> champ H (0 dBFS ~ saturation douce)
    double makeup = 1.0, hissRate = 1.0;
    double fs = 48000.0, baseDelay = 576.0;
    int latency = 0;
    Chan chans[2];
    Rng rng { 7 };
    Rng rngs[2] { Rng (11), Rng (23) };
    SlowNoise wowN, flutN, scrapeN, ageN, crinkleN, aziN;
    double maxLag = 384000.0, tapeV = 1.0, extraLag = 0.0, xf = -1.0, kHand = 0.003, kMotor = 0.0002, kXf = 0.0005;
    double dly = 0, phaseW = 0, phaseW2 = 0, phaseF = 0, speedNow = 1.0;
    double dropT = 0, dropLen = 0, dropDepth = 0;
    double gIn = 1, gOut = 1, gMix = 1, playMix = 1;
    bool first = true;
    int fmt = 1, fmtHold = 0, ctlCount = 0;
    bool dirtyFilters = true;
    double sBias = 0.5, sBump = 0.5, sTone = 0.5, sAge = 0, nrMix = 0, fmtFade = 1.0;
    double kEnv = 0.0005, kCtl = 0.03, nrAtt = 0.004, nrRel = 0.0004;
};
} // namespace tolana
