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

    setupKnob (amount, "amount", "dérive", "Dose générale du mouvement. À 0 %, le signal passe sans être touché. Monte vers 200 % pour repérer l'effet, puis redescends jusqu'à le sentir à peine.");
    setupKnob (rate, "rate", "vitesse", "Vitesse du mouvement. Lent = respiration discrète ; au-dessus de 1 Hz, la dérive s'entend comme une modulation.");
    setupKnob (mono, "monolock", "mono lock", "Compense un canal par l'autre. À 100 %, la somme mono d'une source centrée ne bouge plus.");
    setupKnob (sag, "sag", "sag", "Lie la dérive à l'énergie du morceau (au-dessus de 300 Hz) : elle s'efface dans les silences et s'ouvre dans les passages forts. À 0 %, elle est constante.");
    setupKnob (protect, "protect", "protège sous", "La dérive s'efface progressivement sous cette fréquence, pour garder le sub et les 808 stables et centrés.");
    static const char* ids[] { "band1", "band2", "band3", "band4" };
    for (int i = 0; i < 4; ++i)
        setupKnob (band[i], ids[i], bandName[i], "Écart maximal de cette bande, quand Dérive est à 100 %. Sag peut aller jusqu'à le doubler.");
    setupKnob (sat, "sat", "saturation", "Saturation ajoutée après la dérive, en oversampling 4x. À 0 %, elle est totalement absente.");
    setupKnob (satAbove, "satabove", "sature dès", "Seul le contenu au-dessus de cette fréquence est saturé, pour garder le grave net.");
    setupKnob (out, "output", "sortie", "Niveau de sortie.");

    out.slider.getProperties().set ("bi", true);

    static const char* tn[] { "tape", "tube", "transfo" };
    static const char* tt[] { "Tape : harmoniques impaires, symétrique et discrète.",
                              "Tube : ajoute surtout de l'harmonique 2, plus chaude.",
                              "Transfo : ne travaille que sous 250 Hz environ. Baisse « sature dès » (avancé) pour l'entendre davantage." };
    for (int i = 0; i < 3; ++i)
    {
        typeBtn[i].setButtonText (tn[i]); typeBtn[i].setTooltip (fr (tt[i]));
        typeBtn[i].onClick = [this, i] { setParam ("sattype", (float) i); };
        addAndMakeVisible (typeBtn[i]);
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

    seedDown.setButtonText (fr ("−")); seedUp.setButtonText ("+");
    for (auto* b : { &seedDown, &seedUp })
    {
        b->setTooltip (fr ("Choisit un autre tirage du mouvement. À variation égale, chaque export est identique."));
        const int step = b == &seedUp ? 1 : -1;
        b->onClick = [this, step] { setParam ("seed", (float) juce::jlimit (1, 999, (int) param ("seed") + step)); repaint(); };
        addAndMakeVisible (b);
    }
    bypassBtn.setClickingTogglesState (true);
    bypassBtn.setColour (juce::TextButton::buttonOnColourId, ui::deep);
    addAndMakeVisible (bypassBtn);
    deltaBtn.setButtonText ("delta");
    deltaBtn.setTooltip (fr ("Fait entendre uniquement ce que le plugin ajoute ou retire."));
    addAndMakeVisible (deltaBtn); addAndMakeVisible (tipsBtn);
    bypassAtt = std::make_unique<APVTS::ButtonAttachment> (proc.apvts, "bypass", bypassBtn);
    deltaAtt = std::make_unique<APVTS::ButtonAttachment> (proc.apvts, "delta", deltaBtn);
    tipsAtt = std::make_unique<APVTS::ButtonAttachment> (proc.apvts, "tips", tipsBtn);

    advBtn.setButtonText (fr ("avancé"));
    advBtn.setTooltip (fr ("Amplitude par bande, protection du grave, variation et écoute de la différence."));
    advBtn.onClick = [this] { setAdvanced (! proc.uiAdvanced); };
    addAndMakeVisible (advBtn);
    setSize (baseW, baseH());
    setAdvanced (proc.uiAdvanced);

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
    const int type = (int) param ("sattype");
    for (int i = 0; i < 3; ++i) typeBtn[i].setToggleState (i == type, juce::dontSendNotification);
    for (int i = 0; i < 2; ++i) abBtn[i].setToggleState (i == proc.currentAB, juce::dontSendNotification);
    copyBtn.setButtonText (fr (proc.currentAB == 0 ? "a → b" : "b → a"));
    const bool tips = param ("tips") > 0.5f;
    if (tips && tooltipWindow == nullptr) { tooltipWindow = std::make_unique<juce::TooltipWindow> (this, 500); tooltipWindow->setLookAndFeel (&lnf); }
    else if (! tips) tooltipWindow.reset();
    repaint (driftArea);
}

void DeriveView::setAdvanced (bool on)
{
    proc.uiAdvanced = on;
    advBtn.setToggleState (on, juce::dontSendNotification);
    for (juce::Component* c : { (juce::Component*) &protect.slider, (juce::Component*) &band[0].slider, (juce::Component*) &band[1].slider,
                                (juce::Component*) &band[2].slider, (juce::Component*) &band[3].slider, (juce::Component*) &satAbove.slider,
                                (juce::Component*) &seedDown, (juce::Component*) &seedUp, (juce::Component*) &deltaBtn })
        c->setVisible (on);
    if (onModeChange) onModeChange();
}

void DeriveView::resized()
{
    ui::placeTopBar (baseW, { &abBtn[0], &abBtn[1], &copyBtn }, nullptr, { &bypassBtn, &tipsBtn, &advBtn });

    ui::placeKnob (amount.slider, 116, 226, 46);
    ui::placeKnob (rate.slider, 250, 152, 26); ui::placeKnob (mono.slider, 354, 152, 26); ui::placeKnob (sag.slider, 458, 152, 26);
    ui::placeKnob (sat.slider, 588, 152, 26);  ui::placeKnob (out.slider, 692, 152, 26);
    typeTrack = ui::placeSegment ({ &typeBtn[0], &typeBtn[1], &typeBtn[2] }, 544, 284);

    // advanced strip
    const int cy = 408, R = 22;
    ui::placeKnob (protect.slider, 78, cy, R);
    for (int i = 0; i < 4; ++i) ui::placeKnob (band[i].slider, 186 + i * 94, cy, R);
    ui::placeKnob (satAbove.slider, 576, cy, R);
    seedDown.setBounds (636, 378, 30, 30); seedUp.setBounds (702, 378, 30, 30);
    deltaBtn.setBounds (654, 432, 60, 30);
}

void DeriveView::paint (juce::Graphics& g)
{
    ui::drawBackground (g, getLocalBounds().toFloat());
    ui::wordmark (g, fr ("dérive"));

    auto caption = [&] (Knob& k, int w) { ui::knobCaption (g, k.slider, k.title, paramText (k.id), w); };
    caption (amount, 92);
    for (auto* k : { &rate, &mono, &sag, &sat, &out }) caption (*k, 80);
    drawDrift (g);
    ui::segment (g, typeTrack, "couleur de saturation");

    if (proc.uiAdvanced)
    {
        ui::drawPanel (g, advPanel);
        for (auto* k : { &protect, &band[0], &band[1], &band[2], &band[3], &satAbove }) caption (*k, 80);
        ui::text (g, "variation", { 624, 351, 120, 20 }, 14.0f, 2, juce::Justification::centred);
        ui::text (g, juce::String ((int) param ("seed")), { 666, 378, 36, 30 }, 15.0f, 2, juce::Justification::centred);
    }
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
            const float x = juce::jlimit (-26.0f, 26.0f, v / 0.4f * 26.0f);
            g.setColour (c == 0 ? ui::deep : juce::Colours::white);
            g.fillEllipse (juce::Rectangle<float> (12, 12).withCentre ({ cell.getCentreX() + x, cell.getY() + 26.0f + 14.0f * (float) c }));
        }
    }
}
