// hu_screenshots [out-dir]: the HANDS UP editor offscreen (default:
// screenshots/hands_up): at rest, mid-build, each FX page, 200 %.
#include "HandsUpEditor.h"

namespace
{
void setParam (juce::RangedAudioParameter& p, float plain) { p.setValueNotifyingHost (p.convertTo0to1 (plain)); }

void save (hu::HandsUpProcessor& proc, const juce::File& out, const juce::String& name, float scale, int page)
{
    proc.editorScale.store (scale);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    auto* editor = dynamic_cast<hu::HandsUpEditor*> (ed.get());
    editor->showPanelPage (page);
    editor->snapForSnapshot();
    const auto img = editor->createComponentSnapshot (editor->getLocalBounds(), true, juce::jmax (1.0f, scale / 2.0f));
    const auto f = out.getChildFile (name + ".png");
    f.deleteFile();
    juce::FileOutputStream os (f);
    juce::PNGImageFormat().writeImageToStream (img, os);
    std::printf ("%s\n", f.getFullPathName().toRawUTF8());
}
} // namespace

int main (int argc, char** argv)
{
#if JUCE_WINDOWS
    _putenv_s ("GK_NO_UPDATE_CHECK", "1");
#else
    setenv ("GK_NO_UPDATE_CHECK", "1", 1);
#endif
    juce::ScopedJuceInitialiser_GUI init;
    const auto out = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "screenshots/hands_up");
    out.createDirectory();
    {
        hu::HandsUpProcessor proc;
        save (proc, out, "rest", 1.0f, -1);
        save (proc, out, "rest_200", 2.0f, -1);
        for (int page = 0; page < 5; ++page)
            save (proc, out, "fx_" + juce::String (page), 2.0f, page);
    }
    {
        // the step generator: a TRAP pattern on B, SEQ on
        hu::HandsUpProcessor proc;
        juce::Random rng (5);
        proc.getHandsUpDsp().generatePattern (1, hu::HandsUpDsp::genTrap, rng);
        proc.generatorStyle.store (hu::HandsUpDsp::genTrap);
        setParam (proc.getChoice (hu::HandsUpDsp::seqPatternChoice), 1.0f);
        setParam (proc.getSwitch (hu::HandsUpDsp::seqSwitch), 1.0f);
        save (proc, out, "sequencer", 1.0f, -1);
    }
    {
        // mid-build: 5 bars of an 8-bar AUTO RISE, two pads
        hu::HandsUpProcessor proc;
        setParam (proc.getSwitch (hu::HandsUpDsp::firstPadSwitch + 1), 1.0f);
        juce::MidiMessageSequence seq;
        seq.addEvent (juce::MidiMessage::noteOn (1, hu::HandsUpDsp::firstBuildNote, (juce::uint8) 100), 0.0);
        gk::MidiRenderer::Options opt;
        opt.bpm = 124.0;
        gk::MidiRenderer::render (proc, seq, (int) (5.6 * 4 * 60.0 / 124.0 * 48000.0), 48000.0, opt);
        save (proc, out, "building", 1.0f, -1);
    }
    return 0;
}
