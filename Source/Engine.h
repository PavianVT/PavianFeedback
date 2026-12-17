#pragma once
// Gemeinsamer Kern fuer App UND Plugin: eine Engine pro Audiokanal.
#include <juce_core/juce_core.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <functional>
#include <vector>
#include "Dsp.h"
#include "Detector.h"

struct EngineParams { float thresholdDb = 15.0f, maxDepthDb = 12.0f, q = 20.0f, releaseSec = 10.0f; };

struct ModeInfo { const char* name; float thresh, maxDepth, q, release; };

inline constexpr ModeInfo kModes[] = {
    { "Lite",     18.0f,  9.0f, 30.0f,  6.0f },   // zurueckhaltend, schmale Notches
    { "Standard", 15.0f, 12.0f, 20.0f, 10.0f },
    { "Stark",    11.0f, 18.0f, 14.0f, 15.0f }    // greift frueh und tief ein
};
inline constexpr int kNumModes = 3;

// amount 0..1 (der grosse Regler): skaliert Empfindlichkeit und maximale Absenkung
inline EngineParams makeParams (int mode, float amount)
{
    mode   = juce::jlimit (0, kNumModes - 1, mode);
    amount = juce::jlimit (0.0f, 1.0f, amount);
    const auto& m = kModes[mode];
    EngineParams p;
    p.thresholdDb = m.thresh + (1.0f - amount) * 8.0f;
    p.maxDepthDb  = 3.0f + (m.maxDepth - 3.0f) * amount;
    p.q           = m.q;
    p.releaseSec  = m.release;
    return p;
}

class ChannelEngine
{
public:
    static constexpr int ringSize  = 8192;               // Zweierpotenz
    static constexpr int ringMask  = ringSize - 1;
    static constexpr int fifoSize  = 32;
    static constexpr int numSlots  = NotchBank::maxFilters;

    ChannelEngine()
    {
        ring.assign ((size_t) ringSize, 0.0f);
        frame.assign ((size_t) Detector::fftSize, 0.0f);
        found.reserve (64);
    }

    // Nur aufrufen, solange der Analyse-Thread NICHT laeuft
    void prepare (double sr)
    {
        sampleRate = sr;
        bank.prepare (sr);
        std::fill (ring.begin(), ring.end(), 0.0f);
        writePos.store (0);
        fifo.reset();
        inPeak.store (0.0f);
        outPeak.store (0.0f);
        publishUi (true);
    }

    void requestReset() { resetFlag.store (true); }

    // ---- Audio-Thread ----
    void process (float* d, int n, const EngineParams& p, bool bypass)
    {
        float inPk = 0.0f;
        for (int i = 0; i < n; ++i) inPk = std::max (inPk, std::fabs (d[i]));
        raiseTo (inPeak, inPk);

        if (bypass)
        {
            analysing.store (false, std::memory_order_relaxed);
            raiseTo (outPeak, inPk);
            publishUi (true);
            return;
        }

        analysing.store (true, std::memory_order_relaxed);
        thresh.store (p.thresholdDb, std::memory_order_relaxed);
        if (resetFlag.exchange (false)) bank.prepare (sampleRate);

        // 1) Meldungen vom Analyse-Thread uebernehmen
        int s1, z1, s2, z2;
        fifo.prepareToRead (fifo.getNumReady(), s1, z1, s2, z2);
        for (int i = 0; i < z1; ++i) bank.reinforce (requests[(size_t) (s1 + i)], 3.0f, p.maxDepthDb, p.q);
        for (int i = 0; i < z2; ++i) bank.reinforce (requests[(size_t) (s2 + i)], 3.0f, p.maxDepthDb, p.q);
        fifo.finishedRead (z1 + z2);

        // 2) Eingang fuer die Analyse mitschreiben, filtern (0 Samples Latenz)
        int w = writePos.load (std::memory_order_relaxed);
        float outPk = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            ring[(size_t) (w & ringMask)] = d[i];
            ++w;
            d[i] = bank.process (d[i]);
            outPk = std::max (outPk, std::fabs (d[i]));
        }
        writePos.store (w, std::memory_order_release);
        raiseTo (outPeak, outPk);

        // 3) Release + Anzeige-Daten
        bank.endBlock (n, p.releaseSec, p.q);
        publishUi (false);
    }

    // ---- Analyse-Thread ----
    void analyse()
    {
        if (! analysing.load (std::memory_order_relaxed)) return;

        const int w = writePos.load (std::memory_order_acquire);
        for (int i = 0; i < Detector::fftSize; ++i)
            frame[(size_t) i] = ring[(size_t) ((w - Detector::fftSize + i) & ringMask)];

        found.clear();
        detector.analyse (frame.data(), sampleRate, thresh.load (std::memory_order_relaxed), 100.0f, 12000.0f, found);

        for (float f : found)
        {
            int s1, z1, s2, z2;
            fifo.prepareToWrite (1, s1, z1, s2, z2);
            if (z1 > 0) { requests[(size_t) s1] = f; fifo.finishedWrite (1); }
        }
    }

    // ---- UI-Thread (nur lesen) ----
    std::array<std::atomic<float>, numSlots> uiFreq {}, uiDepth {};
    std::atomic<float> inPeak { 0.0f }, outPeak { 0.0f };    // vom UI mit exchange (0) abholen

private:
    static void raiseTo (std::atomic<float>& a, float v)
    {
        if (v > a.load (std::memory_order_relaxed)) a.store (v, std::memory_order_relaxed);
    }

    void publishUi (bool clear)
    {
        for (int i = 0; i < numSlots; ++i)
        {
            float f = 0.0f, dep = 0.0f;
            if (! clear) bank.getSlot (i, f, dep);
            uiFreq[(size_t) i].store (f, std::memory_order_relaxed);
            uiDepth[(size_t) i].store (dep, std::memory_order_relaxed);
        }
    }

    double sampleRate = 48000.0;
    std::vector<float> ring, frame, found;
    std::atomic<int> writePos { 0 };
    NotchBank bank;                         // nur Audio-Thread
    Detector detector;                      // nur Analyse-Thread
    juce::AbstractFifo fifo { fifoSize };   // Analyse -> Audio
    std::array<float, fifoSize> requests {};
    std::atomic<float> thresh { 15.0f };
    std::atomic<bool> analysing { false }, resetFlag { false };
};

// Hintergrund-Thread, der alle ~10 ms 'step' aufruft
class AnalysisThread : public juce::Thread
{
public:
    explicit AnalysisThread (std::function<void()> s) : juce::Thread ("PavianFeedback Analyse"), step (std::move (s)) {}
    ~AnalysisThread() override { stopThread (2000); }

    void run() override
    {
        while (! threadShouldExit())
        {
            wait (10);
            if (threadShouldExit()) break;
            step();
        }
    }

private:
    std::function<void()> step;
};
