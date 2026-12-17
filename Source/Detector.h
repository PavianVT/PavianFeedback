#pragma once
#include <juce_dsp/juce_dsp.h>
#include <vector>

// Laeuft im Analyse-Thread (NICHT im Audio-Thread).
// Sucht schmale, stabile, nicht fallende Spektralspitzen = Feedback-Kandidaten.
class Detector
{
public:
    static constexpr int fftOrder = 11;                 // 2048 Punkte
    static constexpr int fftSize  = 1 << fftOrder;
    static constexpr int half     = fftSize / 2;
    static constexpr int requiredFrames = 4;            // Persistenz

    Detector() : fft (fftOrder),
                 window ((size_t) fftSize, juce::dsp::WindowingFunction<float>::hann, false)
    {
        data.assign (2 * fftSize, 0.0f);
        db.assign (half + 1, -120.0f);
        prevDb.assign (half + 1, -120.0f);
        persist.assign (half + 1, 0);
        newPersist.assign (half + 1, 0);
    }

    void analyse (const float* in, double fs, float thresholdDb,
                  float minHz, float maxHz, std::vector<float>& found)
    {
        std::copy (in, in + fftSize, data.begin());
        std::fill (data.begin() + fftSize, data.end(), 0.0f);
        window.multiplyWithWindowingTable (data.data(), (size_t) fftSize);
        fft.performFrequencyOnlyForwardTransform (data.data(), true);

        const float norm = (float) fftSize * 0.25f;     // Hann-Korrektur -> ca. dBFS
        for (int k = 0; k <= half; ++k)
            db[(size_t) k] = 20.0f * std::log10 (data[(size_t) k] / norm + 1.0e-9f);

        const int kmin = std::max (16, (int) (minHz * fftSize / fs));
        const int kmax = std::min (half - 16, (int) (maxHz * fftSize / fs));
        std::fill (newPersist.begin(), newPersist.end(), 0);

        for (int k = kmin; k <= kmax; ++k)
        {
            const float v = db[(size_t) k];
            const bool peak = v > db[(size_t) k - 1] && v >= db[(size_t) k + 1]
                           && v > db[(size_t) k - 2] && v >= db[(size_t) k + 2];
            if (! peak || v < -55.0f) continue;

            float sum = 0; int cnt = 0;
            for (int j = 4; j <= 12; ++j) { sum += db[(size_t) (k - j)] + db[(size_t) (k + j)]; cnt += 2; }
            if (v - sum / (float) cnt < thresholdDb) continue;

            int p = std::max ({ persist[(size_t) k - 1], persist[(size_t) k], persist[(size_t) k + 1] });
            const float prevMax = std::max ({ prevDb[(size_t) k - 1], prevDb[(size_t) k], prevDb[(size_t) k + 1] });
            if (v < prevMax - 1.5f) p = 0;              // Pegel faellt -> kein Feedback
            newPersist[(size_t) k] = p + 1;

            if (p + 1 >= requiredFrames)
            {
                const float a = db[(size_t) k - 1], b = v, c = db[(size_t) k + 1];
                const float denom = a - 2.0f * b + c;
                const float delta = std::abs (denom) > 1.0e-6f ? 0.5f * (a - c) / denom : 0.0f;
                found.push_back ((float) ((k + delta) * fs / fftSize));
            }
        }
        persist.swap (newPersist);
        prevDb = db;
    }

private:
    juce::dsp::FFT fft;
    juce::dsp::WindowingFunction<float> window;
    std::vector<float> data, db, prevDb;
    std::vector<int> persist, newPersist;
};
