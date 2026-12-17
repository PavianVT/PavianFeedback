#include "PluginProcessor.h"

juce::AudioProcessorValueTreeState::ParameterLayout FeedbackProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<AudioParameterBool>  (ParameterID { "bypass",  1 }, "Bypass", false));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "thresh",  1 }, "Schwelle (dB)",
           NormalisableRange<float> (6.0f, 30.0f, 0.5f), 15.0f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "depth",   1 }, "Max. Absenkung (dB)",
           NormalisableRange<float> (3.0f, 24.0f, 0.5f), 12.0f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "q",       1 }, "Notch-Guete (Q)",
           NormalisableRange<float> (4.0f, 60.0f, 0.5f, 0.5f), 20.0f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "release", 1 }, "Release (s)",
           NormalisableRange<float> (1.0f, 60.0f, 0.5f, 0.5f), 10.0f));
    return l;
}

FeedbackProcessor::FeedbackProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout()),
      analyser (*this)
{
    pBypass  = apvts.getRawParameterValue ("bypass");
    pThresh  = apvts.getRawParameterValue ("thresh");
    pDepth   = apvts.getRawParameterValue ("depth");
    pQ       = apvts.getRawParameterValue ("q");
    pRelease = apvts.getRawParameterValue ("release");
}

FeedbackProcessor::~FeedbackProcessor() { analyser.stopThread (2000); }

bool FeedbackProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    return in == out && ! in.isDisabled() && in.size() <= 8;   // 1..8 Kanaele
}

void FeedbackProcessor::prepareToPlay (double sr, int)
{
    analyser.stopThread (2000);
    sampleRate = sr;
    channels.clear();
    for (int i = 0; i < getTotalNumInputChannels(); ++i)
    {
        auto c = std::make_unique<Channel>();
        c->bank.prepare (sr);
        channels.push_back (std::move (c));
    }
    analyser.startThread();
}

void FeedbackProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    if (pBypass->load() > 0.5f) return;

    const int n   = buffer.getNumSamples();
    const int nch = std::min (buffer.getNumChannels(), (int) channels.size());
    const float depth = pDepth->load(), q = pQ->load(), rel = pRelease->load();

    for (int ch = 0; ch < nch; ++ch)
    {
        auto& c = *channels[(size_t) ch];
        float* d = buffer.getWritePointer (ch);

        // 1) Neue Feedback-Meldungen vom Analyse-Thread uebernehmen
        int s1, z1, s2, z2;
        c.fifo.prepareToRead (c.fifo.getNumReady(), s1, z1, s2, z2);
        for (int i = 0; i < z1; ++i) c.bank.reinforce (c.requests[(size_t) (s1 + i)], 3.0f, depth, q);
        for (int i = 0; i < z2; ++i) c.bank.reinforce (c.requests[(size_t) (s2 + i)], 3.0f, depth, q);
        c.fifo.finishedRead (z1 + z2);

        // 2) Eingang fuer die Analyse mitschreiben, dann filtern (0 Samples Latenz)
        int w = c.writePos.load (std::memory_order_relaxed);
        for (int i = 0; i < n; ++i)
        {
            c.ring[(size_t) (w & ringMask)] = d[i];
            ++w;
            d[i] = c.bank.process (d[i]);
        }
        c.writePos.store (w, std::memory_order_release);

        // 3) Release
        c.bank.endBlock (n, rel, q);
    }
}

void FeedbackProcessor::Analyser::run()
{
    std::vector<float> frame ((size_t) Detector::fftSize), found;
    found.reserve (64);

    while (! threadShouldExit())
    {
        wait (10);   // ca. alle 10 ms eine Analyse pro Kanal
        const float thresh = owner.pThresh->load();

        for (auto& cp : owner.channels)
        {
            auto& c = *cp;
            const int w = c.writePos.load (std::memory_order_acquire);
            for (int i = 0; i < Detector::fftSize; ++i)
                frame[(size_t) i] = c.ring[(size_t) ((w - Detector::fftSize + i) & ringMask)];

            found.clear();
            c.detector.analyse (frame.data(), owner.sampleRate, thresh, 100.0f, 12000.0f, found);

            for (float f : found)
            {
                int s1, z1, s2, z2;
                c.fifo.prepareToWrite (1, s1, z1, s2, z2);
                if (z1 > 0) { c.requests[(size_t) s1] = f; c.fifo.finishedWrite (1); }
            }
        }
    }
}

juce::AudioProcessorEditor* FeedbackProcessor::createEditor()
{
    return new juce::GenericAudioProcessorEditor (*this);
}

void FeedbackProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void FeedbackProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new FeedbackProcessor(); }
