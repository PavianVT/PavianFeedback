#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <memory>
#include "AppAudio.h"
#include "Ui.h"

// Eine Zeile der Kanalliste links
class StripRow : public juce::Component
{
public:
    StripRow (int idx, std::function<void (int)> onSelect);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override { if (select) select (index); }

    juce::ComboBox inBox, outBox;
    juce::String summary, status;
    bool selected = false;
    int index;

private:
    std::function<void (int)> select;
};

class MainComponent : public juce::Component, private juce::Timer, private juce::ChangeListener
{
public:
    MainComponent();
    ~MainComponent() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct StripUi { std::array<float, 10> lastFreq {}; juce::StringArray log; };

    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override { rebuildChannelLists(); }

    void selectStrip (int idx);
    void addStrip();
    void removeStrip();
    void layoutRows();
    void rebuildChannelLists();
    void syncControlsFromStrip();
    void showAudioSettings();
    void markDirty() { dirty = true; }
    void loadSettings();
    void saveSettings();
    juce::File settingsFile() const;
    juce::String stripSummary (const Strip&) const;

    PavianLNF lnf;
    juce::AudioDeviceManager deviceManager;
    AppAudio audio;

    std::unique_ptr<juce::Drawable> logo;
    juce::TextButton audioBtn { "Audio-Einstellungen" }, addBtn { "+" }, removeBtn { "-" };
    juce::Label deviceLabel, cpuLabel;
    juce::Rectangle<int> cpuBar;
    float cpuLoad = 0.0f;

    juce::Viewport viewport;
    juce::Component listContent;
    std::vector<std::unique_ptr<StripRow>> rows;

    LevelMeter inMeter { "Eingang" }, outMeter { "Ausgang" };
    juce::ComboBox modeBox;
    juce::Slider amountSlider;
    juce::Label amountLabel, bypassLabel, engagedLabel, filterTitle;
    SwitchToggle engageSwitch;
    FreqView freqView;
    juce::TextEditor logView;

    std::array<StripUi, AppAudio::maxStrips> ui;
    int selected = 0;
    float inDb = -60.0f, outDb = -60.0f;
    bool dirty = false;
    int saveCounter = 0;
};
