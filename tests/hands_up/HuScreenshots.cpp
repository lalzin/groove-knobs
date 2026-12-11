// hu_screenshots [out-dir]: the HANDS UP editor offscreen (default:
// screenshots/hands_up): at rest, mid-build, each FX page, 200 %.
//   hu_screenshots --web [web-assets]   (the website's visuals: gkweb)
#include "HandsUpEditor.h"
#include "WebAssets.h"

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
juce::File repoRoot()
{
    for (auto d = juce::File::getCurrentWorkingDirectory(); d.exists() && ! d.isRoot(); d = d.getParentDirectory())
        if (d.getChildFile ("plugins").isDirectory() && d.getChildFile ("modules/groove_core").isDirectory())
            return d;
    return juce::File::getCurrentWorkingDirectory();
}

juce::Image shoot (hu::HandsUpProcessor& proc, float scale, int page)
{
    proc.editorScale.store (scale);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    auto* editor = dynamic_cast<hu::HandsUpEditor*> (ed.get());
    editor->showPanelPage (page);
    editor->snapForSnapshot();
    gkweb::recordBounds (*editor);
    return editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
}

/** A preset by name, then `bars` of its build played (the key held). */
void playPreset (hu::HandsUpProcessor& proc, const juce::String& name, double bars)
{
    for (int i = 0; i < proc.getPresets().size(); ++i)
        if (proc.getPresets()[i].name == name)
            proc.applyPreset (i);
    juce::MidiMessageSequence seq;
    seq.addEvent (juce::MidiMessage::noteOn (1, hu::HandsUpDsp::firstBuildNote, (juce::uint8) 100), 0.0);
    gk::MidiRenderer::Options opt;
    opt.bpm = 124.0;
    gk::MidiRenderer::render (proc, seq, (int) (bars * 4 * 60.0 / 124.0 * 48000.0), 48000.0, opt);
}

/** The website: mid-build on its lines (hero), the FX panel's tabs, at rest. */
int runWeb (const juce::File& out)
{
    hu::HandsUpProcessor proc;
    playPreset (proc, "Stadium", 2.6);
    std::vector<gkweb::Shot> shots { { "hero", shoot (proc, 3.0f, -1) } };
    // the FX panel's five tabs, in the hero's state
    shots.push_back ({ "fx", shoot (proc, 3.0f, 0) });
    shots.push_back ({ "roll", shoot (proc, 3.0f, 1) });
    shots.push_back ({ "pads", shoot (proc, 3.0f, 2) });
    shots.push_back ({ "mix", shoot (proc, 3.0f, 3) });
    shots.push_back ({ "render", shoot (proc, 3.0f, 4) });
    {
        hu::HandsUpProcessor rest;
        shots.push_back ({ "rest", shoot (rest, 3.0f, -1) });
    }
    gkweb::PluginInfo info;
    info.slug = "hands-up";
    info.name = "Hands Up";
    info.taglineFr = juce::String::fromUTF8 ("La mont\xc3\xa9" "e qui fait lever les mains");
    info.taglineEn = "The build-up that gets the hands up";
    info.palette = hu::HandsUpEditor::makePalette();
    info.assetsDir = repoRoot().getChildFile ("plugins/hands_up/Assets");
    info.framePrefix = "hype_";
    info.heroFrame = std::atoi (std::getenv ("GK_HERO") != nullptr ? std::getenv ("GK_HERO") : "10");
    for (int i = 0; i < 32; ++i)
        info.poses.push_back (i);
    gkweb::writePlugin (info, shots, out);
    return 0;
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
    if (argc > 1 && juce::String (argv[1]) == "--web")
        return runWeb (juce::File::getCurrentWorkingDirectory().getChildFile (argc > 2 ? argv[2] : "web-assets"));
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
