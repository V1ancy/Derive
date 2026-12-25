#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
// French number format with a real minus sign
juce::String num (float v, int decimals, bool plus = false)
{
    if (std::abs (v) < 0.5f * std::pow (10.0f, (float) -decimals)) v = 0.0f;
    auto s = juce::String (std::abs (v), decimals).replaceCharacter ('.', ',');
    if (v < 0) return juce::String::fromUTF8 ("\xe2\x88\x92") + s;
    return (plus && v > 0 ? "+" : "") + s;
}

float parseNum (const juce::String& t)
{
    return t.replace (juce::String::fromUTF8 ("\xe2\x88\x92"), "-").replaceCharacter (',', '.')
            .retainCharacters ("+-.0123456789").getFloatValue();
}
}

DeriveProcessor::DeriveProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout DeriveProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto attr = [] (String unit, int dec, bool plus = false)
    {
        return AudioParameterFloatAttributes().withLabel (unit)
                   .withStringFromValueFunction ([=] (float v, int) { return num (v, dec, plus) + " " + unit; })
                   .withValueFromStringFunction ([] (const String& t) { return parseNum (t); });
    };
    auto add = [&layout] (const char* id, const String& name, float lo, float hi, float step, float centre, float def, AudioParameterFloatAttributes at)
    {
        NormalisableRange<float> r (lo, hi, step);
        if (centre > 0) r.setSkewForCentre (centre);
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def, at));
    };

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 2 }, "Mode",
                StringArray { "Discret", "Vivant", "Ample" }, 0));
    add ("amount",   String::fromUTF8 ("Quantit\xc3\xa9"), 0, 100, 1, 0, 100, attr ("%", 0));
    add ("sat",      "Saturation", 0, 100, 0.1f, 0, 0, attr ("%", 0));
    add ("output",   "Sortie",   -12, 12, 0.1f, 0, 0, attr ("dB", 1, true));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "delta", 1 }, "Delta", false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "tips", 1 }, "Tips", true));
    return layout;
}

void DeriveProcessor::updateEngineParams()
{
    auto v = [this] (const char* id) { return (double) apvts.getRawParameterValue (id)->load(); };
    dv::Engine::Params p;
    p = dv::Engine::preset (juce::jlimit (0, 2, (int) v ("mode")));
    p.amount = v ("amount"); p.sat = v ("sat");
    p.outDb = v ("output"); p.delta = v ("delta") > 0.5; p.bypass = v ("bypass") > 0.5;
    engine.setParams (p);
}

void DeriveProcessor::prepareToPlay (double sampleRate, int)
{
    updateEngineParams();
    engine.prepare (sampleRate);
    setLatencySamples (engine.latency());
}

bool DeriveProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet();
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && (in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono());
}

template <typename F>
void DeriveProcessor::run (juce::AudioBuffer<F>& buffer)
{
    juce::ScopedNoDenormals noDenormals;
    if (buffer.getNumChannels() < 2) return;
    if (getMainBusNumInputChannels() == 1) buffer.copyFrom (1, 0, buffer, 0, 0, buffer.getNumSamples());
    updateEngineParams();

    // drift is a function of the song position, so every render is identical
    bool playing = false; double time = 0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto s = pos->getTimeInSamples())      { playing = pos->getIsPlaying(); time = (double) *s / getSampleRate(); }
            else if (auto sec = pos->getTimeInSeconds()) { playing = pos->getIsPlaying(); time = *sec; }
        }
    engine.process (buffer.getWritePointer (0), buffer.getWritePointer (1), buffer.getNumSamples(), playing, time);
}

void DeriveProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("editorScale", uiScale, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void DeriveProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);
            uiScale = juce::jlimit (0.8f, 2.0f, (float) (double) state.getProperty ("editorScale", 1.0));
            apvts.replaceState (state);
        }
}

void DeriveProcessor::selectAB (int slot)
{
    if (slot == currentAB) return;
    abState[currentAB] = apvts.copyState();
    if (abState[slot].isValid())
    {
        const bool tips = apvts.getRawParameterValue ("tips")->load() > 0.5f;
        apvts.replaceState (abState[slot].createCopy());
        if (auto* t = apvts.getParameter ("tips")) t->setValueNotifyingHost (tips ? 1.0f : 0.0f);
    }
    currentAB = slot;
}

void DeriveProcessor::copyToOtherSlot() { abState[1 - currentAB] = apvts.copyState(); }

juce::AudioProcessorEditor* DeriveProcessor::createEditor() { return new DeriveEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DeriveProcessor(); }
