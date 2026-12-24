// Renders the editor to PNG after running a test signal through the full processor (no window needed)
#include "../Source/PluginProcessor.h"
#define private public
#include "../Source/PluginEditor.h"
#undef private
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    std::unique_ptr<juce::AudioProcessor> p (createPluginFilter());
    p->setPlayConfigDetails (2, 2, 48000, 512);
    p->prepareToPlay (48000, 512);
    juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer midi; juce::Random rnd (3);
    std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
    auto& v = static_cast<DeriveEditor*> (ed.get())->view;
    if (argc > 2) { v.setParam ("sag", 50); v.setParam ("sat", 20); v.setParam ("sattype", 1); v.setParam ("bypass", 0); v.setAdvanced (true); }
    for (int k = 0; k < 500; ++k)
    {
        for (int i = 0; i < 512; ++i) { const float s = 0.4f * (rnd.nextFloat() - 0.5f); buf.setSample (0, i, s); buf.setSample (1, i, s); }
        p->processBlock (buf, midi);
    }
    v.timerCallback();
    juce::Image img (juce::Image::ARGB, v.getWidth() * 2, v.getHeight() * 2, true);
    { juce::Graphics g (img); g.addTransform (juce::AffineTransform::scale (2.0f)); v.paintEntireComponent (g, true); }
    juce::File f (argc > 1 ? argv[1] : "/tmp/derive_ui.png"); f.deleteFile();
    juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    std::printf ("window %d x %d\n", ed->getWidth(), ed->getHeight());
    v.setAdvanced (! p->getName().isEmpty() && argc <= 2); std::printf ("toggled %d x %d\n", ed->getWidth(), ed->getHeight());
    ed.reset(); p.reset();
    return 0;
}
