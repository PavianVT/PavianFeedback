#pragma once
// Audio-Callback der Standalone-App: bis zu 16 Kanalzuege (Eingang -> Filter -> Ausgang)
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>
#include "Engine.h"

struct Strip
{
    ChannelEngine engine;
    std::atomic<bool>  active { false }, bypass { false };
    std::atomic<int>   inCh { 0 }, outCh { 0 }, mode { 1 };
    std::atomic<float> amount { 1.0f };      // 0..1
};

class AppAudio : public juce::AudioIODeviceCallback
{
public:
    static constexpr int maxStrips = 16;

    AppAudio() : analyser ([this] { for (auto& s : strips) if (s.active.load()) s.engine.analyse(); }) {}
    ~AppAudio() override { analyser.stopThread (2000); }

    void audioDeviceAboutToStart (juce::AudioIODevice* d) override
    {
        analyser.stopThread (2000);
        const double sr = d->getCurrentSampleRate();
        for (auto& s : strips) s.engine.prepare (sr);
        tmp.assign ((size_t) juce::jmax (512, d->getCurrentBufferSizeSamples()), 0.0f);
        analyser.startThread();
    }

    void audioDeviceStopped() override { analyser.stopThread (2000); }

    void audioDeviceIOCallbackWithContext (const float* const* in, int numIn,
                                           float* const* out, int numOut, int n,
                                           const juce::AudioIODeviceCallbackContext&) override
    {
        juce::ScopedNoDenormals noDenormals;

        for (int c = 0; c < numOut; ++c)
            if (out[c] != nullptr) juce::FloatVectorOperations::clear (out[c], n);

        const int chunk = (int) tmp.size();
        for (auto& s : strips)
        {
            if (! s.active.load()) continue;

            const int inC = s.inCh.load(), outC = s.outCh.load();
            if (inC < 0 || inC >= numIn || in[inC] == nullptr) continue;

            const auto params = makeParams (s.mode.load(), s.amount.load());
            const bool byp = s.bypass.load();

            for (int off = 0; off < n; off += chunk)
            {
                const int m = juce::jmin (chunk, n - off);
                juce::FloatVectorOperations::copy (tmp.data(), in[inC] + off, m);
                s.engine.process (tmp.data(), m, params, byp);
                if (outC >= 0 && outC < numOut && out[outC] != nullptr)
                    juce::FloatVectorOperations::add (out[outC] + off, tmp.data(), m);
            }
        }
    }

    std::array<Strip, maxStrips> strips;

private:
    std::vector<float> tmp;
    AnalysisThread analyser;
};
