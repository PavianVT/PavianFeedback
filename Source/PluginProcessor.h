#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <memory>
#include <vector>
#include "Dsp.h"
#include "Detector.h"

class FeedbackProcessor : public juce::AudioProcessor
{
public:
    FeedbackProcessor();
    ~FeedbackProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "AntiFeedback"; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;

private:
    static constexpr int ringSize = 8192;               // Zweierpotenz
    static constexpr int ringMask = ringSize - 1;
    static constexpr int fifoSize = 32;

    struct Channel
    {
        std::vector<float> ring = std::vector<float> ((size_t) ringSize, 0.0f);
        std::atomic<int> writePos { 0 };
        NotchBank bank;                                  // nur Audio-Thread
        Detector detector;                               // nur Analyse-Thread
        juce::AbstractFifo fifo { fifoSize };            // Analyse -> Audio
        std::array<float, fifoSize> requests {};
    };

    struct Analyser : juce::Thread
    {
        explicit Analyser (FeedbackProcessor& o) : juce::Thread ("AntiFeedback Analyse"), owner (o) {}
        void run() override;
        FeedbackProcessor& owner;
    };

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    std::vector<std::unique_ptr<Channel>> channels;
    double sampleRate = 48000.0;

    std::atomic<float> *pBypass = nullptr, *pThresh = nullptr, *pDepth = nullptr,
                       *pQ = nullptr, *pRelease = nullptr;

    Analyser analyser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FeedbackProcessor)
};
