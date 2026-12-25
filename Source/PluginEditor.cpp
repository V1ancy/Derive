#include "PluginEditor.h"

namespace
{
using ui::fr;

const char* bandName[4] = { "grave", "bas-méd.", "haut-méd.", "aigu" };
}

DeriveView::DeriveView (DeriveProcessor& p) : proc (p)
{
    setLookAndFeel (&lnf);
    setOpaque (true);
    copyBtn.setButtonText (fr ("a → b"));

    setupKnob (amount, "amount", "quantité", "Dose du mouvement choisi par le mode. À 0 %, le signal passe sans être touché.");
    setupKnob (sat, "sat", "saturation", "Saturation douce de bande, en oversampling 4x, sans toucher au grave. À 0 %, elle est totalement absente.");
    setupKnob (out, "output", "sortie", "Niveau de sortie.");
    out.slider.getProperties().set ("bi", true);

    static const char* mn[] { "discret", "vivant", "ample" };
    static const char* mt[] { "Discret : la stéréo respire très lentement, avec 0,7 dB d'écart au plus entre gauche et droite. Pour un master : on le remarque surtout quand on le coupe.",
                              "Vivant : mouvement un peu plus rapide, jusqu'à 1,3 dB d'écart. Pour un mix ou un master figé.",
                              "Ample : le plus large et le plus rapide, jusqu'à 1,9 dB d'écart. Pour des pads, des bus ou un effet voulu." };
    for (int i = 0; i < 3; ++i)
    {
        modeBtn[i].setButtonText (mn[i]); modeBtn[i].setTooltip (fr (mt[i]));
        modeBtn[i].onClick = [this, i] { setParam ("mode", (float) i); };
        addAndMakeVisible (modeBtn[i]);
    }
    for (int i = 0; i < 2; ++i)
    {
        abBtn[i].setButtonText (i == 0 ? "a" : "b"); abBtn[i].setTooltip (fr ("Compare deux réglages. Non enregistré avec le projet."));
        abBtn[i].onClick = [this, i] { proc.selectAB (i); timerCallback(); };
        addAndMakeVisible (abBtn[i]);
    }
    copyBtn.setTooltip (fr ("Copie le réglage actuel vers l'autre mémoire."));
    copyBtn.onClick = [this] { proc.copyToOtherSlot(); };
    addAndMakeVisible (copyBtn);

    bypassBtn.setClickingTogglesState (true);
    bypassBtn.setColour (juce::TextButton::buttonOnColourId, ui::deep);
    addAndMakeVisible (bypassBtn);
    deltaBtn.setButtonText ("delta");
    deltaBtn.setTooltip (fr ("Fait entendre uniquement ce que le plugin ajoute ou retire."));
    addAndMakeVisible (deltaBtn); addAndMakeVisible (tipsBtn);
    bypassAtt = std::make_unique<APVTS::ButtonAttachment> (proc.apvts, "bypass", bypassBtn);
    deltaAtt = std::make_unique<APVTS::ButtonAttachment> (proc.apvts, "delta", deltaBtn);
    tipsAtt = std::make_unique<APVTS::ButtonAttachment> (proc.apvts, "tips", tipsBtn);

    setOpaque (true);
    setSize (baseW, baseH);
    timerCallback();
    startTimerHz (30);
}

DeriveView::~DeriveView() { stopTimer(); tooltipWindow.reset(); setLookAndFeel (nullptr); }

void DeriveView::setupKnob (Knob& k, const char* id, const char* title, const char* tip)
{
    k.id = id; k.title = fr (title);
    k.att = std::make_unique<APVTS::SliderAttachment> (proc.apvts, id, k.slider);
    if (auto* pr = proc.apvts.getParameter (id))
        k.slider.setDoubleClickReturnValue (true, pr->convertFrom0to1 (pr->getDefaultValue()));
    k.slider.setTooltip (fr (tip));
    k.slider.setTitle (k.title);
    k.slider.onValueChange = [this] { repaint(); };
    k.slider.setRotaryParameters (juce::MathConstants<float>::pi * -0.75f, juce::MathConstants<float>::pi * 0.75f, true);
    k.slider.setMouseDragSensitivity (220);
    addAndMakeVisible (k.slider);
}

float DeriveView::param (const juce::String& id) const { return proc.apvts.getRawParameterValue (id)->load(); }

juce::String DeriveView::paramText (const juce::String& id) const
{
    auto* p = proc.apvts.getParameter (id);
    return p != nullptr ? p->getCurrentValueAsText() : juce::String();
}

void DeriveView::setParam (const juce::String& id, float value)
{
    if (auto* p = proc.apvts.getParameter (id))
    {
        p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (value)); p->endChangeGesture();
    }
}

void DeriveView::timerCallback()
{
    const int type = (int) param ("mode");
    for (int i = 0; i < 3; ++i) modeBtn[i].setToggleState (i == type, juce::dontSendNotification);
    for (int i = 0; i < 2; ++i) abBtn[i].setToggleState (i == proc.currentAB, juce::dontSendNotification);
    copyBtn.setButtonText (fr (proc.currentAB == 0 ? "a → b" : "b → a"));
    const bool tips = param ("tips") > 0.5f;
    if (tips && tooltipWindow == nullptr) { tooltipWindow = std::make_unique<juce::TooltipWindow> (this, 500); tooltipWindow->setLookAndFeel (&lnf); }
    else if (! tips) tooltipWindow.reset();
    repaint (driftArea);
}

void DeriveView::resized()
{
    ui::placeTopBar (baseW, { &abBtn[0], &abBtn[1], &copyBtn }, nullptr, { &bypassBtn, &tipsBtn });
    ui::placeKnob (amount.slider, 116, 226, 46);
    ui::placeKnob (sat.slider, 584, 116, 24);
    ui::placeKnob (out.slider, 584, 250, 24);
    const ui::Buttons modes { &modeBtn[0], &modeBtn[1], &modeBtn[2] };
    modeTrack = ui::placeSegment (modes, driftArea.getX(), 90);
    deltaTrack = ui::placeSegment ({ &deltaBtn }, driftArea.getX(), 276);
}

void DeriveView::paint (juce::Graphics& g)
{
    ui::drawBackground (g, getLocalBounds().toFloat());
    ui::wordmark (g, fr ("dérive"));
    ui::knobCaption (g, amount.slider, amount.title, paramText (amount.id), 92);
    for (auto* k : { &sat, &out }) ui::knobCaption (g, k->slider, k->title, paramText (k->id), 80);
    ui::segment (g, modeTrack, "mouvement");
    ui::text (g, "gauche (sombre) et droite (blanc), en direct", { (float) driftArea.getX() + 4, (float) driftArea.getBottom() + 5, 290, 16 }, 12.0f, 1);
    ui::segment (g, deltaTrack, fr ("écoute"), false);
    drawDrift (g);
}

// activity: one cell per band, a dark dot for the left channel and a white one for the right, moving around the centre
void DeriveView::drawDrift (juce::Graphics& g)
{
    const bool off = param ("bypass") > 0.5f;
    for (int b = 0; b < 4; ++b)
    {
        const juce::Rectangle<float> cell ((float) driftArea.getX() + 76.0f * (float) b, (float) driftArea.getY(), 70.0f, 52.0f);
        g.setColour (ui::panel);
        g.fillRoundedRectangle (cell, 10.0f);
        ui::text (g, fr (bandName[b]), cell.withHeight (19).translated (0, 1), 12.0f, 1, juce::Justification::centred);
        for (int c = 0; c < 2; ++c)
        {
            const float v = off ? 0.0f : proc.engine.showDb[b * 2 + c].load (std::memory_order_relaxed);
            const float x = juce::jlimit (-26.0f, 26.0f, v / 0.7f * 26.0f);
            g.setColour (c == 0 ? ui::deep : juce::Colours::white);
            g.fillEllipse (juce::Rectangle<float> (12, 12).withCentre ({ cell.getCentreX() + x, cell.getY() + 26.0f + 14.0f * (float) c }));
        }
    }
}
