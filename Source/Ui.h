#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <cmath>
#include <vector>
#include "Dsp.h"

namespace Pf
{
    inline const juce::Colour bg     { 0xff1b1e23 };
    inline const juce::Colour panel  { 0xff252930 };
    inline const juce::Colour panel2 { 0xff2d323a };
    inline const juce::Colour accent { 0xfff5a623 };
    inline const juce::Colour text   { 0xffe9eaec };
    inline const juce::Colour dim    { 0xff8d949e };
    inline const juce::Colour sel    { 0xff1f5fbf };
    inline const juce::Colour beige  { 0xfff1dcae };

    inline juce::String formatFreq (float f)
    {
        return f >= 1000.0f ? juce::String (f / 1000.0f, 2) + " kHz" : juce::String ((int) std::round (f)) + " Hz";
    }
}

// ---------------------------------------------------------------- Look & Feel
struct PavianLNF : public juce::LookAndFeel_V4
{
    PavianLNF() : juce::LookAndFeel_V4 (juce::LookAndFeel_V4::getDarkColourScheme())
    {
        setColour (juce::ComboBox::backgroundColourId, Pf::panel2);
        setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff3d434d));
        setColour (juce::PopupMenu::backgroundColourId, Pf::panel2);
        setColour (juce::TextButton::buttonColourId, Pf::panel2);
        setColour (juce::TextEditor::backgroundColourId, Pf::panel);
        setColour (juce::TextEditor::outlineColourId, juce::Colour (0x00000000));
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override
    {
        auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (14.0f);
        const float r = std::min (b.getWidth(), b.getHeight()) / 2.0f;
        const auto c = b.getCentre();
        const float ang = startAngle + pos * (endAngle - startAngle);
        const juce::PathStrokeType st (12.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

        juce::Path track;
        track.addCentredArc (c.x, c.y, r, r, 0.0f, startAngle, endAngle, true);
        g.setColour (juce::Colour (0xff4a4f58));
        g.strokePath (track, st);

        juce::Path value;
        value.addCentredArc (c.x, c.y, r, r, 0.0f, startAngle, ang, true);
        g.setColour (Pf::beige);
        g.strokePath (value, st);

        const float tx = c.x + r * std::sin (ang), ty = c.y - r * std::cos (ang);
        g.setColour (juce::Colours::white);
        g.fillEllipse (tx - 9.0f, ty - 9.0f, 18.0f, 18.0f);
    }
};

// ---------------------------------------------------------------- Pegelanzeige
class LevelMeter : public juce::Component
{
public:
    explicit LevelMeter (juce::String cap) : caption (std::move (cap)) {}

    void setCaption (const juce::String& c) { if (c != caption) { caption = c; repaint(); } }

    void setLevelDb (float db)
    {
        db = juce::jlimit (-60.0f, 0.0f, db);
        if (std::abs (db - levelDb) > 0.05f) { levelDb = db; repaint(); }
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (Pf::dim);
        g.setFont (12.0f);
        g.drawText (caption, r.removeFromTop (18.0f), juce::Justification::centred);
        g.drawText ("dB", r.removeFromBottom (18.0f), juce::Justification::centred);

        const juce::Rectangle<float> bar (r.getCentreX() - 14.0f, r.getY() + 4.0f, 28.0f, r.getHeight() - 8.0f);
        g.setColour (juce::Colour (0xff2c3038));
        g.fillRoundedRectangle (bar, 3.0f);

        // Fuellung
        const float frac = (levelDb + 60.0f) / 60.0f;
        auto fill = bar.withTop (bar.getBottom() - bar.getHeight() * frac);
        {
            juce::Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (fill.toNearestInt());
            juce::ColourGradient grad (juce::Colour (0xffe03a2f), 0.0f, bar.getY(),
                                       juce::Colour (0xff3fbf3f), 0.0f, bar.getY() + bar.getHeight() * 0.35f, false);
            grad.addColour (0.5, juce::Colour (0xffe0c02f));
            g.setGradientFill (grad);
            g.fillRoundedRectangle (bar, 3.0f);
        }

        // Skala
        g.setColour (Pf::dim);
        g.setFont (11.0f);
        for (int db : { 0, -6, -18, -30, -60 })
        {
            const float y = bar.getY() + bar.getHeight() * (-(float) db / 60.0f);
            g.drawLine (bar.getX() - 4.0f, y, bar.getX(), y, 1.0f);
            g.drawText (juce::String (db), juce::Rectangle<float> (bar.getX() - 36.0f, y - 7.0f, 30.0f, 14.0f),
                        juce::Justification::centredRight);
        }
    }

private:
    juce::String caption;
    float levelDb = -60.0f;
};

// ---------------------------------------------------------------- Bypass/Aktiv-Schalter
class SwitchToggle : public juce::Component
{
public:
    std::function<void (bool)> onChange;

    void setOn (bool b) { on = b; repaint(); }
    bool isOn() const   { return on; }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (on ? Pf::beige : juce::Colour (0xff4a4f58));
        g.fillRoundedRectangle (r, r.getHeight() / 2.0f);
        const float d = r.getHeight() - 8.0f;
        const float x = on ? r.getRight() - d - 4.0f : r.getX() + 4.0f;
        g.setColour (juce::Colours::white);
        g.fillEllipse (x, r.getY() + 4.0f, d, d);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (contains (e.getPosition())) { on = ! on; repaint(); if (onChange) onChange (on); }
    }

private:
    bool on = true;
};

// ---------------------------------------------------------------- Filteranzeige
// Zeigt, welche Frequenzen gerade abgesenkt werden (Summe aller aktiven Notches).
class FreqView : public juce::Component
{
public:
    void setData (const std::array<float, 10>& f, const std::array<float, 10>& d, float q, double fs)
    {
        freqs.clear(); depths.clear(); bqs.clear(); sampleRate = fs;
        for (size_t i = 0; i < f.size(); ++i)
        {
            if (d[i] <= 0.05f || f[i] <= 0.0f) continue;
            freqs.push_back (f[i]); depths.push_back (d[i]);
            Biquad b; b.setPeaking (fs, f[i], q, -d[i]);
            bqs.push_back (b);
        }
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (Pf::panel);
        g.fillRoundedRectangle (r, 6.0f);

        auto plot = r.reduced (40.0f, 24.0f);
        constexpr float fLo = 100.0f, fHi = 12000.0f, dbRange = 24.0f;
        auto xOf = [&] (float f) { return plot.getX() + plot.getWidth() * std::log (f / fLo) / std::log (fHi / fLo); };
        auto yOf = [&] (float db) { return plot.getY() + plot.getHeight() * (-db / dbRange); };

        g.setFont (11.0f);
        for (float f : { 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
        {
            g.setColour (juce::Colour (0xff343942));
            g.drawVerticalLine ((int) xOf (f), plot.getY(), plot.getBottom());
            g.setColour (Pf::dim);
            g.drawText (f >= 1000.0f ? juce::String ((int) (f / 1000.0f)) + "k" : juce::String ((int) f),
                        juce::Rectangle<float> (xOf (f) - 20.0f, plot.getBottom() + 4.0f, 40.0f, 14.0f),
                        juce::Justification::centred);
        }
        for (int db : { 0, -6, -12, -18, -24 })
        {
            g.setColour (juce::Colour (0xff343942));
            g.drawHorizontalLine ((int) yOf ((float) db), plot.getX(), plot.getRight());
            g.setColour (Pf::dim);
            g.drawText (juce::String (db), juce::Rectangle<float> (4.0f, yOf ((float) db) - 7.0f, 30.0f, 14.0f),
                        juce::Justification::centredRight);
        }

        if (freqs.empty())
        {
            g.setColour (Pf::dim);
            g.setFont (14.0f);
            g.drawText ("Kein Feedback erkannt - keine Filter aktiv", plot, juce::Justification::centred);
            return;
        }

        // Summenkurve
        juce::Path curve;
        const int steps = (int) plot.getWidth();
        for (int px = 0; px <= steps; px += 2)
        {
            const float f = fLo * std::pow (fHi / fLo, (float) px / (float) steps);
            double db = 0.0;
            for (auto& b : bqs) db += b.magnitudeDb (sampleRate, f);
            const float y = yOf (juce::jmax (-dbRange, (float) db));
            if (px == 0) curve.startNewSubPath (plot.getX(), y); else curve.lineTo (plot.getX() + (float) px, y);
        }
        juce::Path area (curve);
        area.lineTo (plot.getRight(), yOf (0.0f));
        area.lineTo (plot.getX(), yOf (0.0f));
        area.closeSubPath();
        g.setColour (Pf::accent.withAlpha (0.18f));
        g.fillPath (area);
        g.setColour (Pf::accent);
        g.strokePath (curve, juce::PathStrokeType (2.0f));

        // Beschriftung der aktiven Filter
        g.setFont (12.0f);
        for (size_t i = 0; i < freqs.size(); ++i)
        {
            const float x = xOf (freqs[i]);
            g.setColour (Pf::accent.withAlpha (0.6f));
            g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
            g.setColour (Pf::text);
            const float ty = plot.getY() + 2.0f + (float) (i % 4) * 15.0f;
            g.drawText (Pf::formatFreq (freqs[i]) + "  -" + juce::String (depths[i], 1) + " dB",
                        juce::Rectangle<float> (x + 4.0f, ty, 120.0f, 14.0f), juce::Justification::centredLeft);
        }
    }

private:
    std::vector<float> freqs, depths;
    std::vector<Biquad> bqs;
    double sampleRate = 48000.0;
};
