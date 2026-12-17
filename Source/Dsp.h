#pragma once
// Reiner DSP-Kern ohne JUCE-Abhaengigkeit: Biquad + Notch-Bank.
// Alles echtzeitsicher (keine Allokationen, keine Locks).
#include <array>
#include <cmath>
#include <algorithm>

struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    // RBJ "peaking EQ"; negative gainDb = schmale Absenkung (Notch)
    void setPeaking (double fs, double f, double q, double gainDb)
    {
        const double A     = std::pow (10.0, gainDb / 40.0);
        const double w0    = 2.0 * 3.14159265358979323846 * f / fs;
        const double alpha = std::sin (w0) / (2.0 * q);
        const double c     = std::cos (w0);
        const double a0    = 1.0 + alpha / A;
        b0 = (1.0 + alpha * A) / a0;
        b1 = (-2.0 * c) / a0;
        b2 = (1.0 - alpha * A) / a0;
        a1 = (-2.0 * c) / a0;
        a2 = (1.0 - alpha / A) / a0;
    }

    void reset() { z1 = z2 = 0.0; }

    // Betragsgang in dB bei Frequenz f (fuer die Anzeige)
    double magnitudeDb (double fs, double f) const
    {
        const double w = 2.0 * 3.14159265358979323846 * f / fs;
        const double c1 = std::cos (w), s1 = std::sin (w), c2 = std::cos (2 * w), s2 = std::sin (2 * w);
        const double nr = b0 + b1 * c1 + b2 * c2, ni = -(b1 * s1 + b2 * s2);
        const double dr = 1.0 + a1 * c1 + a2 * c2, di = -(a1 * s1 + a2 * s2);
        const double mag = std::sqrt ((nr * nr + ni * ni) / (dr * dr + di * di));
        return 20.0 * std::log10 (std::max (mag, 1.0e-9));
    }

    // Transposed Direct Form II, 0 Samples Latenz
    inline float process (float x)
    {
        const double in  = x;
        const double out = b0 * in + z1;
        z1 = b1 * in - a1 * out + z2;
        z2 = b2 * in - a2 * out;
        return (float) out;
    }
};

class NotchBank
{
public:
    static constexpr int maxFilters = 10;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (auto& s : slots) s = Slot {};
    }

    // Feedback bei 'freq' gemeldet: vorhandenen Notch vertiefen oder neuen setzen
    void reinforce (float freq, float stepDb, float maxDb, float q)
    {
        Slot* target = nullptr;
        for (auto& s : slots)
            if (s.active && std::fabs (std::log2 (freq / s.freq)) < 1.0f / 6.0f) { target = &s; break; }

        if (target == nullptr)
        {
            for (auto& s : slots) if (! s.active) { target = &s; break; }
            if (target == nullptr)   // alle belegt: aeltesten (laengste Ruhe) ersetzen
            {
                target = &slots[0];
                for (auto& s : slots) if (s.idle > target->idle) target = &s;
            }
            target->active  = true;
            target->freq    = freq;
            target->depthDb = 0.0f;
            target->bq.reset();
        }

        target->idle    = 0;
        target->depthDb = std::min (target->depthDb + stepDb, maxDb);
        update (*target, q);
    }

    // Einmal pro Block: Release-Logik
    void endBlock (int numSamples, float releaseSec, float q)
    {
        const int releaseSamples = (int) (releaseSec * fs);
        for (auto& s : slots)
        {
            if (! s.active) continue;
            s.idle += numSamples;
            if (s.idle > releaseSamples)
            {
                s.depthDb -= (float) (kDecayDbPerSec * numSamples / fs);
                if (s.depthDb <= 0.1f) { s.active = false; s.bq.reset(); continue; }
                update (s, q);
            }
        }
    }

    inline float process (float x)
    {
        for (auto& s : slots)
            if (s.active) x = s.bq.process (x);
        return x;
    }

    // Fuer die Anzeige: Frequenz und Absenkung von Slot i (depth = 0, wenn inaktiv)
    void getSlot (int i, float& freq, float& depthDb) const
    {
        const auto& s = slots[(size_t) i];
        freq    = s.active ? s.freq : 0.0f;
        depthDb = s.active ? s.depthDb : 0.0f;
    }

    int numActive() const { int n = 0; for (auto& s : slots) n += s.active ? 1 : 0; return n; }

private:
    struct Slot { bool active = false; float freq = 0, depthDb = 0; int idle = 0; Biquad bq; };

    void update (Slot& s, float q) { s.bq.setPeaking (fs, s.freq, q, -s.depthDb); }

    static constexpr double kDecayDbPerSec = 6.0;
    double fs = 48000.0;
    std::array<Slot, maxFilters> slots;
};
