// Renders the editor to PNG files (every page, a few themes) for a visual check. Not part of the plugin.
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File outDir (argc > 1 ? argv[1] : "/tmp/shoals_shots");
    outDir.createDirectory();
    const juce::File sample (argc > 2 ? argv[2] : "/tmp/shoals_demo.wav");

    ShoalsProcessor proc;
    proc.setPlayConfigDetails (0, shoals::kMaxOut, 48000.0, 512);
    proc.prepareToPlay (48000.0, 512);
    proc.loadSample (sample);
    juce::SharedResourcePointer<shoalsui::Settings> settings;
    settings->showHelpOnStart = false;

    auto run = [&proc] (double seconds, int ch)
    {
        juce::AudioBuffer<float> b (ch, 512);
        juce::MidiBuffer m;
        for (int i = 0; i < (int) (seconds * 48000 / 512); ++i) { b.clear(); proc.processBlock (b, m); }
    };

    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    auto* content = dynamic_cast<shoalsui::Content*> (ed->getChildComponent (0));
    auto shot = [&] (const juce::String& name)
    {
        juce::MessageManager::getInstance()->runDispatchLoopUntil (400);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::PNGImageFormat png;
        auto f = outDir.getChildFile (name + ".png");
        f.deleteFile();
        if (auto os = f.createOutputStream()) png.writeImageToStream (img, *os);
    };

    run (6.0, 2);
    proc.storeCorner (0); proc.setParam ("mRate", 6.0f); proc.storeCorner (3);
    proc.setParam ("s2_frz", 1.0f); proc.setParam ("s4_mute", 1.0f); proc.setParam ("l1_on", 1.0f); proc.setParam ("l1_phase", 60.0f); proc.setParam ("l1_mask", 0x1F);
    const char* pages[] = { "1_streams", "2_locations", "3_motion", "4_lfos", "5_space" };
    for (int i = 0; i < 5; ++i) { content->showTab (i); run (0.5, 2); shot (pages[i]); }
    proc.setParam ("s3_mute", 1.0f); proc.setParam ("s6_solo", 1.0f); proc.setParam ("s7_solo", 1.0f);
    content->showTab (1); run (0.5, 2); shot ("2b_mutesolo");
    proc.setParam ("s3_mute", 0.0f); proc.setParam ("s6_solo", 0.0f); proc.setParam ("s7_solo", 0.0f);
    content->showStream (2); run (0.3, 2); shot ("1b_stream3");
    proc.setParam ("output", 17.0f); proc.setParam ("placeBy", 1.0f); proc.setParam ("height", 2.0f);
    content->showTab (4); run (3.0, 12); shot ("5b_space_714");
    proc.setParam ("output", 0.0f);
    for (int th = 1; th < 4; ++th) { settings->theme = th; settings->changed(); content->showTab (0); content->showStream (-1); run (0.3, 2); shot ("theme" + juce::String (th)); }
    settings->theme = 0; settings->changed();
    content->openHelp(); shot ("help");
    content->closePanels(); content->openDisplay(); shot ("display");
    return 0;
}
