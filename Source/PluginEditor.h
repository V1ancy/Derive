#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "Look.h"

// The whole interface at a fixed base size; the editor scales it.
class DeriveView : public juce::Component, private juce::Timer
{
public:
    explicit DeriveView (DeriveProcessor&);
    ~DeriveView() override;
    static constexpr int baseW = 760, simpleH = 340, advancedH = 490;
    int baseH() const { return proc.uiAdvanced ? advancedH : simpleH; }
    std::function<void()> onModeChange;   // the editor resizes itself

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using APVTS = juce::AudioProcessorValueTreeState;
    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox };
        std::unique_ptr<APVTS::SliderAttachment> att;
        juce::String id, title;
    };

    void timerCallback() override;
    void setupKnob (Knob&, const char* id, const char* title, const char* tip);
    void setParam (const juce::String& id, float value);
    float param (const juce::String& id) const;
    juce::String paramText (const juce::String& id) const;
    void drawDrift (juce::Graphics&);
    void setAdvanced (bool);

    DeriveProcessor& proc;
    WashLookAndFeel lnf;

    Knob amount, rate, mono, sag, protect, band[4], sat, satAbove, out;
    juce::TextButton abBtn[2], copyBtn, seedDown, seedUp, bypassBtn { "bypass" }, advBtn, typeBtn[3];
    juce::ToggleButton tipsBtn { "tips" }, deltaBtn;
    std::unique_ptr<APVTS::ButtonAttachment> tipsAtt, deltaAtt, bypassAtt;
    std::unique_ptr<juce::TooltipWindow> tooltipWindow;

    juce::Rectangle<int> driftArea { 212, 262, 298, 52 }, advPanel { 16, 344, 728, 130 }, typeTrack;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DeriveView)
};

// Resizable editor: scales the view, and changes height when the advanced strip opens.
class DeriveEditor : public juce::AudioProcessorEditor
{
public:
    explicit DeriveEditor (DeriveProcessor& p) : AudioProcessorEditor (&p), proc (p), view (p)
    {
        addAndMakeVisible (view);
        setResizable (true, true);
        view.onModeChange = [this] { fit(); };
        fit();
    }

    void resized() override
    {
        const float s = (float) getWidth() / (float) DeriveView::baseW;
        view.setTransform (juce::AffineTransform::scale (s));
        if (ready) proc.uiScale = s;
    }

    void fit()
    {
        // read the scale first: setResizeLimits() triggers a resize that must not overwrite it
        const float scale = juce::jlimit (0.6f, 1.6f, proc.uiScale);
        const float w = (float) DeriveView::baseW, h = (float) view.baseH();
        ready = false;
        view.setSize (DeriveView::baseW, view.baseH());
        if (auto* c = getConstrainer()) c->setFixedAspectRatio (0);
        setResizeLimits ((int) (w * 0.6f), (int) (h * 0.6f), (int) (w * 1.6f), (int) (h * 1.6f));
        if (auto* c = getConstrainer()) c->setFixedAspectRatio (w / h);
        setSize (juce::roundToInt (w * scale), juce::roundToInt (h * scale));
        ready = true;
    }

    bool ready = false;
    DeriveProcessor& proc;
    DeriveView view;
};
