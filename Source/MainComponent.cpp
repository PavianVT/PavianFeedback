#include "MainComponent.h"
#include <BinaryData.h>

// ============================================================ StripRow
StripRow::StripRow (int idx, std::function<void (int)> onSelect)
    : index (idx), select (std::move (onSelect))
{
    addAndMakeVisible (inBox);
    addAndMakeVisible (outBox);
}

void StripRow::resized()
{
    auto r = getLocalBounds().reduced (10, 0);
    r.removeFromTop (22);
    auto a = r.removeFromTop (26);
    a.removeFromLeft (34);
    inBox.setBounds (a.reduced (0, 1));
    r.removeFromTop (4);
    auto b = r.removeFromTop (26);
    b.removeFromLeft (34);
    outBox.setBounds (b.reduced (0, 1));
}

void StripRow::paint (juce::Graphics& g)
{
    g.setColour (selected ? Pf::sel : Pf::panel2);
    g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (4.0f, 2.0f), 6.0f);

    g.setColour (Pf::text);
    g.setFont (juce::Font (juce::FontOptions (14.0f, juce::Font::bold)));
    g.drawText ("#" + juce::String (index + 1), 12, 3, 40, 18, juce::Justification::centredLeft);
    g.setFont (13.0f);
    g.drawText (summary, 50, 3, getWidth() - 62, 18, juce::Justification::centredRight);

    g.setColour (selected ? juce::Colours::white.withAlpha (0.85f) : Pf::dim);
    g.setFont (12.0f);
    g.drawText ("Ein", 12, 22, 30, 26, juce::Justification::centredLeft);
    g.drawText ("Aus", 12, 52, 30, 26, juce::Justification::centredLeft);
    g.setFont (11.0f);
    g.drawText (status, 12, 82, getWidth() - 24, 14, juce::Justification::centredLeft);
}

// ============================================================ MainComponent
MainComponent::MainComponent()
{
    setLookAndFeel (&lnf);
    logo = juce::Drawable::createFromImageData (BinaryData::logo_svg, BinaryData::logo_svgSize);

    addAndMakeVisible (audioBtn);
    audioBtn.onClick = [this] { showAudioSettings(); };

    deviceLabel.setJustificationType (juce::Justification::centred);
    deviceLabel.setFont (juce::Font (juce::FontOptions (14.0f)));
    addAndMakeVisible (deviceLabel);

    cpuLabel.setJustificationType (juce::Justification::centredRight);
    cpuLabel.setFont (juce::Font (juce::FontOptions (13.0f, juce::Font::bold)));
    cpuLabel.setTooltip ("Audio-CPU-Last: Anteil der verfuegbaren Zeit pro Puffer, den die Verarbeitung braucht");
    addAndMakeVisible (cpuLabel);

    viewport.setViewedComponent (&listContent, false);
    viewport.setScrollBarsShown (true, false);
    addAndMakeVisible (viewport);

    for (int i = 0; i < AppAudio::maxStrips; ++i)
    {
        auto row = std::make_unique<StripRow> (i, [this] (int k) { selectStrip (k); });
        auto* rp = row.get();
        row->inBox.onChange  = [this, i, rp] { audio.strips[(size_t) i].inCh  = rp->inBox.getSelectedId()  - 1; markDirty(); };
        row->outBox.onChange = [this, i, rp] { audio.strips[(size_t) i].outCh = rp->outBox.getSelectedId() - 1; markDirty(); };
        listContent.addChildComponent (*row);
        rows.push_back (std::move (row));
    }

    addAndMakeVisible (addBtn);
    addAndMakeVisible (removeBtn);
    addBtn.onClick    = [this] { addStrip(); };
    removeBtn.onClick = [this] { removeStrip(); };

    for (int i = 0; i < kNumModes; ++i) modeBox.addItem (kModes[i].name, i + 1);
    modeBox.onChange = [this]
    {
        audio.strips[(size_t) selected].mode = modeBox.getSelectedItemIndex();
        markDirty();
    };
    addAndMakeVisible (modeBox);

    amountSlider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    amountSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    amountSlider.setRange (0.0, 100.0, 1.0);
    amountSlider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                                      juce::MathConstants<float>::pi * 2.75f, true);
    amountSlider.setValue (100.0, juce::dontSendNotification);
    amountSlider.onValueChange = [this]
    {
        const auto v = amountSlider.getValue();
        audio.strips[(size_t) selected].amount = (float) (v / 100.0);
        amountLabel.setText (juce::String ((int) v) + " %", juce::dontSendNotification);
        markDirty();
    };
    addAndMakeVisible (amountSlider);

    amountLabel.setJustificationType (juce::Justification::centred);
    amountLabel.setFont (juce::Font (juce::FontOptions (22.0f, juce::Font::bold)));
    addAndMakeVisible (amountLabel);

    bypassLabel.setText ("Bypass", juce::dontSendNotification);
    bypassLabel.setJustificationType (juce::Justification::centredRight);
    bypassLabel.setColour (juce::Label::textColourId, Pf::dim);
    engagedLabel.setText ("Aktiv", juce::dontSendNotification);
    engagedLabel.setJustificationType (juce::Justification::centredLeft);
    engagedLabel.setColour (juce::Label::textColourId, Pf::dim);
    addAndMakeVisible (bypassLabel);
    addAndMakeVisible (engagedLabel);

    engageSwitch.onChange = [this] (bool on) { audio.strips[(size_t) selected].bypass = ! on; markDirty(); };
    addAndMakeVisible (engageSwitch);

    filterTitle.setText ("Aktive Filter (abgesenkte Frequenzen)", juce::dontSendNotification);
    filterTitle.setColour (juce::Label::textColourId, Pf::dim);
    filterTitle.setFont (juce::Font (juce::FontOptions (13.0f, juce::Font::bold)));
    addAndMakeVisible (filterTitle);
    addAndMakeVisible (freqView);

    logView.setMultiLine (true, true);
    logView.setReadOnly (true);
    logView.setScrollbarsShown (true);
    logView.setFont (juce::Font (juce::FontOptions (12.0f)));
    logView.setColour (juce::TextEditor::textColourId, Pf::text);
    addAndMakeVisible (logView);

    addAndMakeVisible (inMeter);
    addAndMakeVisible (outMeter);

    loadSettings();
    deviceManager.addAudioCallback (&audio);
    deviceManager.addChangeListener (this);

    rebuildChannelLists();
    layoutRows();
    selectStrip (selected);

    setSize (980, 700);
    startTimerHz (30);
}

MainComponent::~MainComponent()
{
    stopTimer();
    deviceManager.removeAudioCallback (&audio);
    deviceManager.removeChangeListener (this);
    saveSettings();
    setLookAndFeel (nullptr);
}

// ------------------------------------------------------------ Layout / Zeichnen
void MainComponent::paint (juce::Graphics& g)
{
    g.fillAll (Pf::bg);
    g.setColour (Pf::panel);
    g.fillRect (0, 0, getWidth(), 44);
    g.fillRect (0, 44, 220, getHeight() - 44);

    if (! cpuBar.isEmpty())
    {
        g.setColour (juce::Colour (0xff3d434d));
        g.fillRoundedRectangle (cpuBar.toFloat(), 2.0f);
        const auto col = cpuLoad > 0.9f ? juce::Colour (0xffe0452f)
                       : cpuLoad > 0.7f ? juce::Colour (0xffe0a52f) : juce::Colour (0xff3fbf3f);
        g.setColour (col);
        g.fillRoundedRectangle (cpuBar.toFloat().withWidth (cpuBar.getWidth() * juce::jlimit (0.0f, 1.0f, cpuLoad)), 2.0f);
    }

    auto area = getLocalBounds();
    area.removeFromTop (44);
    area.removeFromLeft (220);
    area.reduce (12, 8);
    auto header = area.removeFromTop (64).toFloat();

    const float total = 52.0f + 10.0f + 290.0f;
    const float x0 = header.getCentreX() - total / 2.0f;
    if (logo != nullptr)
        logo->drawWithin (g, juce::Rectangle<float> (x0, header.getY() + 6.0f, 52.0f, 52.0f),
                          juce::RectanglePlacement::centred, 1.0f);

    juce::AttributedString as;
    as.setJustification (juce::Justification::centredLeft);
    const juce::Font f (juce::FontOptions (36.0f, juce::Font::bold));
    as.append ("Pavian", f, Pf::accent);
    as.append ("Feedback", f, Pf::text);
    as.draw (g, juce::Rectangle<float> (x0 + 62.0f, header.getY(), 300.0f, header.getHeight()));
}

void MainComponent::resized()
{
    auto r = getLocalBounds();
    auto top = r.removeFromTop (44);
    audioBtn.setBounds (top.removeFromLeft (180).reduced (8, 8));
    auto cpuArea = top.removeFromRight (230);
    cpuLabel.setBounds (cpuArea.withTrimmedBottom (10).reduced (8, 2));
    cpuBar = cpuArea.removeFromBottom (12).reduced (12, 4).withTrimmedTop (0);
    deviceLabel.setBounds (top.reduced (8, 4));

    auto left = r.removeFromLeft (220);
    auto lb = left.removeFromBottom (40);
    addBtn.setBounds (lb.removeFromLeft (lb.getWidth() / 2).reduced (8, 6));
    removeBtn.setBounds (lb.reduced (8, 6));
    viewport.setBounds (left);
    layoutRows();

    r.reduce (12, 8);
    r.removeFromTop (64);                                   // Kopfzeile (Logo + Name)

    auto bottom = r.removeFromBottom (210);
    filterTitle.setBounds (bottom.removeFromTop (22));
    logView.setBounds (bottom.removeFromRight (bottom.getWidth() * 35 / 100).withTrimmedLeft (8));
    freqView.setBounds (bottom);

    r.removeFromBottom (8);
    inMeter.setBounds (r.removeFromLeft (110));
    outMeter.setBounds (r.removeFromRight (110));

    modeBox.setBounds (r.removeFromTop (30).withSizeKeepingCentre (180, 30));
    r.removeFromTop (6);

    auto sw = r.removeFromBottom (36).withSizeKeepingCentre (230, 30);
    bypassLabel.setBounds (sw.removeFromLeft (75));
    engagedLabel.setBounds (sw.removeFromRight (75));
    engageSwitch.setBounds (sw.reduced (4, 0));

    amountLabel.setBounds (r.removeFromBottom (30));
    const int s = juce::jmin (r.getWidth(), r.getHeight());
    amountSlider.setBounds (r.withSizeKeepingCentre (s, s));
}

void MainComponent::layoutRows()
{
    const int w = viewport.getMaximumVisibleWidth();
    const int rowH = 104;
    int y = 0;
    for (int i = 0; i < AppAudio::maxStrips; ++i)
    {
        auto& row = *rows[(size_t) i];
        if (audio.strips[(size_t) i].active.load())
        {
            row.setVisible (true);
            row.setBounds (0, y, w, rowH);
            y += rowH + 2;
        }
        else row.setVisible (false);
    }
    listContent.setSize (w, juce::jmax (y, viewport.getHeight()));
}

// ------------------------------------------------------------ Kanalverwaltung
void MainComponent::selectStrip (int idx)
{
    if (idx < 0 || idx >= AppAudio::maxStrips || ! audio.strips[(size_t) idx].active.load()) return;
    selected = idx;
    for (int i = 0; i < AppAudio::maxStrips; ++i)
    {
        rows[(size_t) i]->selected = (i == selected);
        rows[(size_t) i]->repaint();
    }
    inDb = outDb = -60.0f;
    syncControlsFromStrip();
}

void MainComponent::syncControlsFromStrip()
{
    auto& s = audio.strips[(size_t) selected];
    modeBox.setSelectedItemIndex (s.mode.load(), juce::dontSendNotification);
    amountSlider.setValue (s.amount.load() * 100.0, juce::dontSendNotification);
    amountLabel.setText (juce::String ((int) std::round (s.amount.load() * 100.0f)) + " %", juce::dontSendNotification);
    engageSwitch.setOn (! s.bypass.load());
    logView.setText (ui[(size_t) selected].log.joinIntoString ("\n"), false);
    logView.moveCaretToEnd();
}

void MainComponent::addStrip()
{
    for (int i = 0; i < AppAudio::maxStrips; ++i)
    {
        auto& s = audio.strips[(size_t) i];
        if (s.active.load()) continue;

        const int nIn  = rows[0]->inBox.getNumItems();
        const int nOut = rows[0]->outBox.getNumItems();
        s.mode = 1; s.amount = 1.0f; s.bypass = false;
        s.inCh  = nIn  > 0 ? i % nIn  : 0;
        s.outCh = nOut > 0 ? i % nOut : 0;
        ui[(size_t) i] = StripUi {};
        s.engine.requestReset();
        s.active = true;

        rows[(size_t) i]->inBox.setSelectedId  (s.inCh.load()  + 1, juce::dontSendNotification);
        rows[(size_t) i]->outBox.setSelectedId (s.outCh.load() + 1, juce::dontSendNotification);
        layoutRows();
        selectStrip (i);
        markDirty();
        return;
    }
}

void MainComponent::removeStrip()
{
    int count = 0;
    for (auto& s : audio.strips) count += s.active.load() ? 1 : 0;
    if (count <= 1) return;                                // mindestens ein Kanal bleibt

    audio.strips[(size_t) selected].active = false;
    layoutRows();
    for (int i = 0; i < AppAudio::maxStrips; ++i)
        if (audio.strips[(size_t) i].active.load()) { selectStrip (i); break; }
    markDirty();
}

void MainComponent::rebuildChannelLists()
{
    juce::StringArray ins, outs;
    if (auto* d = deviceManager.getCurrentAudioDevice())
    {
        const auto inNames = d->getInputChannelNames(), outNames = d->getOutputChannelNames();
        const auto inAct = d->getActiveInputChannels(), outAct = d->getActiveOutputChannels();
        for (int i = 0; i < inNames.size(); ++i)  if (inAct[i])  ins.add (inNames[i]);
        for (int i = 0; i < outNames.size(); ++i) if (outAct[i]) outs.add (outNames[i]);
    }

    for (int i = 0; i < AppAudio::maxStrips; ++i)
    {
        auto& row = *rows[(size_t) i];
        auto& s = audio.strips[(size_t) i];
        row.inBox.clear (juce::dontSendNotification);
        row.outBox.clear (juce::dontSendNotification);
        for (int k = 0; k < ins.size(); ++k)  row.inBox.addItem (ins[k], k + 1);
        for (int k = 0; k < outs.size(); ++k) row.outBox.addItem (outs[k], k + 1);
        if (ins.size()  > 0 && s.inCh.load()  >= ins.size())  s.inCh  = 0;
        if (outs.size() > 0 && s.outCh.load() >= outs.size()) s.outCh = 0;
        row.inBox.setSelectedId  (s.inCh.load()  + 1, juce::dontSendNotification);
        row.outBox.setSelectedId (s.outCh.load() + 1, juce::dontSendNotification);
    }
}

void MainComponent::showAudioSettings()
{
    // false = einzelne Kanaele (Mono) statt Stereopaare
    auto* sel = new juce::AudioDeviceSelectorComponent (deviceManager, 0, 32, 0, 32, false, false, false, false);
    sel->setSize (540, 480);

    juce::DialogWindow::LaunchOptions o;
    o.content.setOwned (sel);
    o.dialogTitle = "Audio-Einstellungen";
    o.componentToCentreAround = this;
    o.dialogBackgroundColour = Pf::panel;
    o.escapeKeyTriggersCloseButton = true;
    o.useNativeTitleBar = true;
    o.resizable = false;
    o.launchAsync();
}

juce::String MainComponent::stripSummary (const Strip& s) const
{
    if (s.bypass.load()) return "Bypass";
    return juce::String (kModes[juce::jlimit (0, kNumModes - 1, s.mode.load())].name)
         + " - " + juce::String ((int) std::round (s.amount.load() * 100.0f)) + " %";
}

// ------------------------------------------------------------ Timer: Anzeige aktualisieren
void MainComponent::timerCallback()
{
    // Geraetezeile
    double sr = 48000.0;
    if (auto* d = deviceManager.getCurrentAudioDevice())
    {
        sr = d->getCurrentSampleRate();
        const int buf = d->getCurrentBufferSizeSamples();
        deviceLabel.setText (d->getName() + "  (" + juce::String (buf) + " samples, "
                             + juce::String (buf * 1000.0 / sr, 1) + " ms, "
                             + juce::String (sr / 1000.0, 1) + " kHz)", juce::dontSendNotification);
        deviceLabel.setColour (juce::Label::textColourId, Pf::text);
    }
    else
    {
        deviceLabel.setText ("Kein Audio-Interface aktiv - bitte Audio-Einstellungen oeffnen", juce::dontSendNotification);
        deviceLabel.setColour (juce::Label::textColourId, juce::Colour (0xffe0604f));
    }

    // CPU-Last (Audio-Callback) und Aussetzer
    {
        cpuLoad = (float) deviceManager.getCpuUsage();
        const int xruns = deviceManager.getCurrentAudioDevice() != nullptr
                              ? deviceManager.getCurrentAudioDevice()->getXRunCount() : -1;
        juce::String t = "CPU " + juce::String ((int) std::round (cpuLoad * 100.0f)) + " %";
        if (xruns >= 0) t << "  |  Aussetzer " << xruns;
        cpuLabel.setText (t, juce::dontSendNotification);
        cpuLabel.setColour (juce::Label::textColourId, cpuLoad > 0.9f ? juce::Colour (0xffe0452f)
                                                    : cpuLoad > 0.7f ? juce::Colour (0xffe0a52f) : Pf::text);
        repaint (cpuBar);
    }

    // Pegel des gewaehlten Kanals
    {
        auto& s = audio.strips[(size_t) selected];
        const float ip = s.engine.inPeak.exchange (0.0f), op = s.engine.outPeak.exchange (0.0f);
        inDb  = std::max (juce::Decibels::gainToDecibels (ip, -60.0f), inDb  - 2.0f);
        outDb = std::max (juce::Decibels::gainToDecibels (op, -60.0f), outDb - 2.0f);
        inMeter.setLevelDb (inDb);
        outMeter.setLevelDb (outDb);
        inMeter.setCaption  ("Eingang: " + rows[(size_t) selected]->inBox.getText());
        outMeter.setCaption ("Ausgang: " + rows[(size_t) selected]->outBox.getText());
    }

    // Filterzustand aller Kanaele
    const auto stamp = juce::Time::getCurrentTime().toString (false, true, true, true);
    for (int i = 0; i < AppAudio::maxStrips; ++i)
    {
        auto& s = audio.strips[(size_t) i];
        if (! s.active.load()) continue;

        std::array<float, 10> f {}, dp {};
        for (size_t k = 0; k < 10; ++k)
        {
            f[k]  = s.engine.uiFreq[k].load (std::memory_order_relaxed);
            dp[k] = s.engine.uiDepth[k].load (std::memory_order_relaxed);
        }

        auto& u = ui[(size_t) i];
        auto sameFreq = [] (float a, float b) { return a > 0.0f && b > 0.0f && std::fabs (std::log2 (a / b)) < 1.0f / 6.0f; };
        bool logChanged = false;

        for (size_t k = 0; k < 10; ++k)                       // neu gesetzte Filter
        {
            if (dp[k] <= 0.05f) continue;
            bool known = false;
            for (size_t j = 0; j < 10; ++j) known = known || sameFreq (f[k], u.lastFreq[j]);
            if (! known) { u.log.add (stamp + "  Filter gesetzt bei " + Pf::formatFreq (f[k])); logChanged = true; }
        }
        for (size_t j = 0; j < 10; ++j)                       // freigegebene Filter
        {
            if (u.lastFreq[j] <= 0.0f) continue;
            bool still = false;
            for (size_t k = 0; k < 10; ++k) still = still || (dp[k] > 0.05f && sameFreq (f[k], u.lastFreq[j]));
            if (! still) { u.log.add (stamp + "  Filter freigegeben: " + Pf::formatFreq (u.lastFreq[j])); logChanged = true; }
        }
        for (size_t k = 0; k < 10; ++k) u.lastFreq[k] = dp[k] > 0.05f ? f[k] : 0.0f;
        while (u.log.size() > 200) u.log.remove (0);

        // Zeile in der Kanalliste
        int n = 0, deepest = -1;
        for (size_t k = 0; k < 10; ++k)
            if (dp[k] > 0.05f) { ++n; if (deepest < 0 || dp[k] > dp[(size_t) deepest]) deepest = (int) k; }

        juce::String status = s.bypass.load() ? juce::String ("Bypass - Signal unveraendert")
                            : n == 0 ? juce::String ("Kein Feedback")
                                     : juce::String (n) + (n == 1 ? " Filter: " : " Filter, max ")
                                       + Pf::formatFreq (f[(size_t) deepest]) + " -" + juce::String (dp[(size_t) deepest], 0) + " dB";
        const auto summary = stripSummary (s);
        auto& row = *rows[(size_t) i];
        if (status != row.status || summary != row.summary) { row.status = status; row.summary = summary; row.repaint(); }

        if (i == selected)
        {
            freqView.setData (f, dp, kModes[juce::jlimit (0, kNumModes - 1, s.mode.load())].q, sr);
            if (logChanged) { logView.setText (u.log.joinIntoString ("\n"), false); logView.moveCaretToEnd(); }
        }
    }

    // Einstellungen verzoegert speichern
    if (dirty && ++saveCounter > 30) { saveSettings(); dirty = false; saveCounter = 0; }
}

// ------------------------------------------------------------ Einstellungen laden/speichern
juce::File MainComponent::settingsFile() const
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
               .getChildFile ("PavianFeedback").getChildFile ("settings.xml");
}

void MainComponent::loadSettings()
{
    auto root = juce::parseXML (settingsFile());
    const juce::XmlElement* dev = root != nullptr ? root->getChildByName ("DEVICESETUP") : nullptr;
    deviceManager.initialise (32, 32, dev, true);

    bool any = false;
    if (root != nullptr)
    {
        for (auto* e : root->getChildWithTagNameIterator ("STRIP"))
        {
            const int i = e->getIntAttribute ("idx", -1);
            if (i < 0 || i >= AppAudio::maxStrips) continue;
            auto& s = audio.strips[(size_t) i];
            s.inCh   = e->getIntAttribute ("in", 0);
            s.outCh  = e->getIntAttribute ("out", 0);
            s.mode   = juce::jlimit (0, kNumModes - 1, e->getIntAttribute ("mode", 1));
            s.amount = (float) e->getDoubleAttribute ("amount", 1.0);
            s.bypass = e->getBoolAttribute ("bypass", false);
            s.engine.requestReset();
            s.active = true;
            any = true;
        }
    }
    if (! any)
    {
        auto& s = audio.strips[0];
        s.inCh = 0; s.outCh = 0; s.mode = 1; s.amount = 1.0f; s.bypass = false;
        s.active = true;
    }

    selected = 0;
    for (int i = 0; i < AppAudio::maxStrips; ++i)
        if (audio.strips[(size_t) i].active.load()) { selected = i; break; }
}

void MainComponent::saveSettings()
{
    juce::XmlElement root ("PAVIAN");
    if (auto dev = deviceManager.createStateXml()) root.addChildElement (dev.release());

    for (int i = 0; i < AppAudio::maxStrips; ++i)
    {
        auto& s = audio.strips[(size_t) i];
        if (! s.active.load()) continue;
        auto* e = root.createNewChildElement ("STRIP");
        e->setAttribute ("idx", i);
        e->setAttribute ("in", s.inCh.load());
        e->setAttribute ("out", s.outCh.load());
        e->setAttribute ("mode", s.mode.load());
        e->setAttribute ("amount", (double) s.amount.load());
        e->setAttribute ("bypass", s.bypass.load());
    }

    const auto f = settingsFile();
    f.getParentDirectory().createDirectory();
    root.writeTo (f);
}
