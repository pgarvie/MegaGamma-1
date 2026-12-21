// Offscreen UI capture: mg1_screenshot <out.png> [drawer: 0|1|2|3]
#include "PluginProcessor.h"
#include "PluginEditor.h"
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    MegaGammaProcessor proc;
    proc.loadFactoryPreset (1);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    const int drawer = argc > 2 ? std::atoi (argv[2]) : 0;
    if (auto* e = dynamic_cast<MegaGammaEditor*> (ed.get())) e->setDrawer ((drawer & 1) != 0, (drawer & 2) != 0);
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
    juce::File f (argc > 1 ? argv[1] : "mg1.png");
    f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    return 0;
}
