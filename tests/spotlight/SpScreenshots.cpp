// sp_screenshots - renders the Spotlight editor offscreen after real audio
// through the plugin (a sung phrase): knob 0 (Lumi asleep), 30, 60, 100 %,
// bypass, the "..." panel open, and 200 % scale.
//   sp_screenshots [out-dir]   (default: screenshots/spotlight)

#include "SpotlightEditor.h"
#include <groove_core/groove_core.h>
#include <iostream>

namespace
{
void setParam (juce::RangedAudioParameter& p, float plain) { p.setValueNotifyingHost (p.convertTo0to1 (plain)); }

bool writePng (const juce::Image& img, const juce::File& file)
{
    file.deleteFile();
    juce::FileOutputStream os (file);
    return os.openedOk() && juce::PNGImageFormat().writeImageToStream (img, os);
}

struct Case
{
    juce::String slug;
    float amount = 0.5f;
    bool bypass = false;
    float scale = 1.0f;
    bool panel = false;
};

juce::Image shoot (const Case& c)
{
    const double sr = 48000.0;
    sp::SpotlightProcessor proc;
    proc.setNonRealtime (true);
    setParam (proc.getAmountParameter(), c.amount);
    proc.prepareToPlay (sr, 512);
    auto in = gk::testsignals::vocalPhrase (sr, 120.0, 2);
    juce::AudioBuffer<float> io (2, in.getNumSamples());
    for (int ch = 0; ch < 2; ++ch)
        io.copyFrom (ch, 0, in, juce::jmin (ch, in.getNumChannels() - 1), 0, in.getNumSamples());
    juce::MidiBuffer midi;
    for (int pos = 0; pos < io.getNumSamples(); pos += 512)
    {
        juce::AudioBuffer<float> view (io.getArrayOfWritePointers(), 2, pos, juce::jmin (512, io.getNumSamples() - pos));
        proc.processBlock (view, midi);
    }
    // then the phrase again, up to a sung note with the dynamics at work (the
    // stage lights show the last block): deterministic
    auto& tel = proc.getTelemetry();
    for (int pos = 0; c.amount > 0.0f && pos < io.getNumSamples(); pos += 512)
    {
        juce::AudioBuffer<float> again (2, 512);
        for (int ch = 0; ch < 2; ++ch)
            again.copyFrom (ch, 0, in, juce::jmin (ch, in.getNumChannels() - 1), pos, juce::jmin (512, in.getNumSamples() - pos));
        juce::AudioBuffer<float> view (again.getArrayOfWritePointers(), 2, 0, juce::jmin (512, io.getNumSamples() - pos));
        proc.processBlock (view, midi);
        if (pos > io.getNumSamples() / 4 && tel.compDb.load() > 1.0f && tel.levelerDb.load() > 0.5f)
            break;
    }
    if (c.bypass)
        proc.getBypassParameterObject().setValueNotifyingHost (1.0f);
    proc.editorScale.store (c.scale);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    if (c.panel)
        if (auto* e = dynamic_cast<sp::SpotlightEditor*> (ed.get()))
            e->showSettings (true);
    return ed->createComponentSnapshot (ed->getLocalBounds(), true, juce::jmax (1.0f, c.scale / 2.0f));
}
} // namespace

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File dir = argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1])
                                    : juce::File::getCurrentWorkingDirectory().getChildFile ("screenshots/spotlight");
    dir.createDirectory();
    const Case cases[] { { "knob_000", 0.0f }, { "knob_030", 0.3f }, { "knob_060", 0.6f }, { "knob_100", 1.0f },
                         { "bypass", 0.6f, true }, { "settings", 0.6f, false, 1.0f, true }, { "scale_200", 0.6f, false, 2.0f } };
    std::vector<juce::Image> shots;
    for (const auto& c : cases)
    {
        auto img = shoot (c);
        writePng (img, dir.getChildFile (c.slug + ".png"));
        if (c.scale <= 1.0f)
            shots.push_back (img);
        std::cout << c.slug << " " << img.getWidth() << "x" << img.getHeight() << "\n";
    }
    // contact sheet: the 1x captures side by side
    int w = 0, h = 0;
    for (auto& s : shots)
    {
        w += s.getWidth() + 8;
        h = juce::jmax (h, s.getHeight());
    }
    juce::Image sheet (juce::Image::ARGB, w, h, true);
    {
        juce::Graphics g (sheet);
        g.fillAll (juce::Colours::black);
        int x = 0;
        for (auto& s : shots)
        {
            g.drawImageAt (s, x, 0);
            x += s.getWidth() + 8;
        }
    }
    writePng (sheet, dir.getChildFile ("contact_sheet.png"));
    return 0;
}
