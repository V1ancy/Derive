#include "PluginEditor.h"

namespace
{
juce::String fr (const char* s) { return juce::String::fromUTF8 (s); }

const char* bandName[4] = { "GRAVE", "BAS-MÉD", "HAUT-MÉD", "AIGU" };
}

DeriveView::DeriveView (DeriveProcessor& p) : proc (p)
{
    setLookAndFeel (&lnf);
    setSize (baseW, baseH());

    setupKnob (amount, "amount", "DÉRIVE", "Dose générale du mouvement. À 0 %, le signal passe sans être touché. Monte vers 200 % pour repérer l'effet, puis redescends jusqu'à le sentir à peine.");
    setupKnob (rate, "rate", "VITESSE", "Vitesse du mouvement. Lent = respiration discrète ; au-dessus de 1 Hz, la dérive s'entend comme une modulation.");
    setupKnob (mono, "monolock", "MONO LOCK", "Compense un canal par l'autre. À 100 %, la somme mono d'une source centrée ne bouge plus.");
    setupKnob (sag, "sag", "SAG", "Lie la dérive à l'énergie du morceau (au-dessus de 300 Hz) : elle s'efface dans les silences et s'ouvre dans les passages forts. À 0 %, elle est constante.");
    setupKnob (protect, "protect", "PROTÈGE", "La dérive s'efface progressivement sous cette fréquence, pour garder le sub et les 808 stables et centrés.");
    static const char* ids[] { "band1", "band2", "band3", "band4" };
    for (int i = 0; i < 4; ++i)
        setupKnob (band[i], ids[i], bandName[i], "Écart maximal de cette bande, quand Dérive est à 100 %. Sag peut aller jusqu'à le doubler.");
    setupKnob (sat, "sat", "SATURATION", "Saturation ajoutée après la dérive, en oversampling 4x. À 0 %, elle est totalement absente.");
    setupKnob (satAbove, "satabove", "SATURE DÈS", "Seul le contenu au-dessus de cette fréquence est saturé, pour garder le grave net.");
    setupKnob (out, "output", "OUTPUT", "Niveau de sortie.");

    static const char* tn[] { "Tape", "Tube", "Transfo" };
    static const char* tt[] { "Tape : harmoniques impaires, symétrique et discrète.",
                              "Tube : ajoute surtout de l'harmonique 2, plus chaude.",
                              "Transfo : ne travaille que sous 250 Hz environ. Baisse « Sature dès » (Avancé) pour l'entendre davantage." };
    for (int i = 0; i < 3; ++i)
    {
        typeBtn[i].setButtonText (tn[i]); typeBtn[i].setTooltip (fr (tt[i]));
        typeBtn[i].onClick = [this, i] { setParam ("sattype", (float) i); };
        addAndMakeVisible (typeBtn[i]);
    }
    for (int i = 0; i < 2; ++i)
    {
        abBtn[i].setButtonText (i == 0 ? "A" : "B"); abBtn[i].setTooltip (fr ("Compare deux réglages. Non enregistré avec le projet."));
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
        b->onClick = [this, step] { setParam ("seed", (float) juce::jlimit (1, 999, (int) param ("seed") + step)); };
        addAndMakeVisible (b);
    }
    bypassBtn.setClickingTogglesState (true);
    bypassBtn.setColour (juce::TextButton::buttonOnColourId, ui::bypassOn);
    addAndMakeVisible (bypassBtn);
    deltaBtn.setButtonText (fr ("Delta"));
    deltaBtn.setTooltip (fr ("Fait entendre uniquement ce que le plugin ajoute ou retire."));
    addAndMakeVisible (deltaBtn); addAndMakeVisible (tipsBtn);
    bypassAtt = std::make_unique<APVTS::ButtonAttachment> (proc.apvts, "bypass", bypassBtn);
    deltaAtt = std::make_unique<APVTS::ButtonAttachment> (proc.apvts, "delta", deltaBtn);
    tipsAtt = std::make_unique<APVTS::ButtonAttachment> (proc.apvts, "tips", tipsBtn);

    advBtn.setButtonText (fr ("Avancé"));
    advBtn.setTooltip (fr ("Amplitude par bande, protection du grave, variation et écoute de la différence."));
    advBtn.onClick = [this] { setAdvanced (! proc.uiAdvanced); };
    addAndMakeVisible (advBtn);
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
    copyBtn.setButtonText (fr (proc.currentAB == 0 ? "A → B" : "B → A"));
    const bool tips = param ("tips") > 0.5f;
    if (tips && tooltipWindow == nullptr) { tooltipWindow = std::make_unique<juce::TooltipWindow> (this, 500); tooltipWindow->setLookAndFeel (&lnf); }
    else if (! tips) tooltipWindow.reset();
    repaint();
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
    mainPanel = { 16, 54, 528, 150 };
    advPanel  = { 16, 212, 528, 108 };

    abBtn[0].setBounds (206, 13, 26, 24); abBtn[1].setBounds (236, 13, 26, 24); copyBtn.setBounds (266, 13, 52, 24);
    advBtn.setBounds (336, 13, 66, 24); bypassBtn.setBounds (408, 13, 66, 24); tipsBtn.setBounds (488, 13, 56, 24);

    auto place = [] (Knob& k, int cx, int cy, int d) { k.slider.setBounds (cx - d / 2, cy - d / 2, d, d); };
    place (amount, 84, 120, 104);
    place (rate, 184, 118, 50); place (mono, 252, 118, 50); place (sag, 320, 118, 50);
    place (sat, 398, 118, 50); place (out, 508, 118, 50);
    for (int i = 0; i < 3; ++i) typeBtn[i].setBounds (428, 93 + i * 25, 54, 22);

    place (protect, 56, 264, 46);
    for (int i = 0; i < 4; ++i) place (band[i], 122 + i * 66, 264, 46);
    place (satAbove, 398, 264, 46);
    seedDown.setBounds (446, 248, 24, 22); seedUp.setBounds (508, 248, 24, 22);
    deltaBtn.setBounds (458, 286, 70, 22);
}

void DeriveView::drawPanel (juce::Graphics& g, juce::Rectangle<int> r)
{
    auto f = r.toFloat().reduced (0.5f);
    g.setColour (juce::Colours::white.withAlpha (0.55f)); g.drawRoundedRectangle (f.translated (0, 1), 5, 1);
    g.setColour (ui::faceHi.withAlpha (0.45f)); g.fillRoundedRectangle (f, 5);
    g.setColour (ui::line); g.drawRoundedRectangle (f, 5, 1);
}

void DeriveView::paint (juce::Graphics& g)
{
    using J = juce::Justification;
    g.setGradientFill (juce::ColourGradient (ui::face.brighter (0.04f), 0, 0, ui::faceLo, 0, (float) getHeight(), false));
    g.fillAll();
    g.setColour (ui::ink); g.setFont (ui::font (14.0f, 3, 0.26f));
    g.drawText (fr ("DÉRIVE"), 18, 9, 120, 18, J::centredLeft);
    g.setColour (ui::sub); g.setFont (ui::font (10.0f, 2));
    g.drawText ("Dietcoke audio", 18, 28, 120, 14, J::centredLeft);

    auto caption = [&] (Knob& k, float valueSize, bool showTitle = true)
    {
        auto b = k.slider.getBounds();
        if (showTitle)
        {
            g.setColour (ui::sub); g.setFont (ui::font (9.5f, 2, 0.05f));
            g.drawText (k.title, b.getCentreX() - 50, b.getY() - 16, 100, 14, J::centred);
        }
        g.setColour (ui::ink); g.setFont (ui::font (valueSize, 2));
        g.drawText (paramText (k.id), b.getCentreX() - 50, b.getBottom() + 1, 100, (int) valueSize + 5, J::centred);
    };

    drawPanel (g, mainPanel);
    g.setColour (ui::lineSoft); g.drawVerticalLine (358, 72, 186);
    caption (amount, 14, false);
    for (auto* k : { &rate, &mono, &sag, &sat, &out }) caption (*k, 11.5f);
    drawDrift (g, { 164, 178, 176, 12 });

    if (proc.uiAdvanced)
    {
        drawPanel (g, advPanel);
        g.setColour (ui::lineSoft); g.drawVerticalLine (358, 228, 304);
        for (auto* k : { &protect, &band[0], &band[1], &band[2], &band[3], &satAbove }) caption (*k, 11.5f);
        g.setColour (ui::sub); g.setFont (ui::font (9.5f, 2, 0.05f));
        g.drawText ("VARIATION", 439, 225, 100, 14, J::centred);
        g.setColour (ui::ink); g.setFont (ui::font (12.0f, 2));
        g.drawText (juce::String ((int) param ("seed")), 470, 248, 38, 22, J::centred);
    }
}

// a discreet activity strip: one cell per band, left channel above, right channel below
void DeriveView::drawDrift (juce::Graphics& g, juce::Rectangle<float> r)
{
    const float gap = 6, w = (r.getWidth() - 3 * gap) / 4, half = w / 2;
    const bool off = param ("bypass") > 0.5f;
    for (int b = 0; b < 4; ++b)
    {
        juce::Rectangle<float> cell (r.getX() + (float) b * (w + gap), r.getY(), w, r.getHeight());
        g.setColour (ui::disp); g.fillRoundedRectangle (cell, 2.0f);
        for (int c = 0; c < 2; ++c)
        {
            const float v = off ? 0.0f : proc.engine.showDb[b * 2 + c].load (std::memory_order_relaxed);
            const float x = juce::jlimit (-half + 2, half - 2, v / 0.4f * half), cx = cell.getCentreX();
            g.setColour (c == 0 ? ui::cool : ui::amber);
            g.fillRect (juce::jmin (cx, cx + x) - 0.5f, cell.getY() + 2.5f + (float) c * 4.0f, std::abs (x) + 1.0f, 3.0f);
        }
    }
}
