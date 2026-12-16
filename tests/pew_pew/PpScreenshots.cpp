// pp_screenshots - renders the Pew Pew editor offscreen:
//   every preset at 0 / 50 / 100 % with ROOM and ECHO at 0 and 100 %, at 100 %
//   and 200 % scale, bypassed, plus a hit at three moments for each knob zone.
//   pp_screenshots [out-dir]   (default: screenshots/pew_pew)
// Writes contact_sheet.png and hits_sheet.png for review.

#include "PewPewEditor.h"
#include <iostream>
#include "WebAssets.h"

namespace
{
void setParam (juce::RangedAudioParameter& p, float plain) { p.setValueNotifyingHost (p.convertTo0to1 (plain)); }

bool writePng (const juce::Image& img, const juce::File& file)
{
    file.deleteFile();
    juce::FileOutputStream os (file);
    return os.openedOk() && juce::PNGImageFormat().writeImageToStream (img, os);
}

juce::Image shoot (pp::PewPewProcessor& proc, float scale, float hitSecondsAgo = -1.0f, bool panelOpen = false)
{
    proc.editorScale.store (juce::jmin (2.0f, scale));
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    auto* editor = dynamic_cast<pp::PewPewEditor*> (ed.get());
    editor->setHitOverride (hitSecondsAgo);
    editor->setPanelOpen (panelOpen);
    editor->snapForSnapshot();
    gkweb::recordBounds (*editor);
    return editor->createComponentSnapshot (editor->getLocalBounds(), true, juce::jmax (1.0f, scale / 2.0f));
}

juce::Image sheetOf (const std::vector<std::vector<std::pair<juce::String, juce::Image>>>& rows)
{
    constexpr int w = 420, h = 520, pad = 12, label = 28;
    size_t cols = 0;
    for (const auto& r : rows)
        cols = std::max (cols, r.size());
    juce::Image sheet (juce::Image::RGB, (int) cols * (w + pad) + pad, (int) rows.size() * (h + pad + label) + pad, true);
    juce::Graphics g (sheet);
    g.fillAll (juce::Colour (0xff101012));
    for (size_t r = 0; r < rows.size(); ++r)
        for (size_t c = 0; c < rows[r].size(); ++c)
        {
            const int x = pad + (int) c * (w + pad), y = pad + (int) r * (h + pad + label);
            g.setColour (juce::Colours::white);
            g.setFont (gk::GrooveFonts::font (18.0f));
            g.drawText (rows[r][c].first, x, y, w, label, juce::Justification::centredLeft);
            g.drawImageAt (rows[r][c].second, x, y + label);
        }
    return sheet;
}

juce::File repoRoot()
{
    for (auto d = juce::File::getCurrentWorkingDirectory(); d.exists() && ! d.isRoot(); d = d.getParentDirectory())
        if (d.getChildFile ("plugins").isDirectory() && d.getChildFile ("modules/groove_core").isDirectory())
            return d;
    return juce::File::getCurrentWorkingDirectory();
}

// --web: visuals for lalzin.com (web-assets/pew-pew)
int runWeb (const juce::File& out)
{
    pp::PewPewProcessor proc;
    setParam (proc.getPresetParameter(), 0.0f); // Laser Pew
    setParam (proc.getRoomParameter(), 0.5f);
    setParam (proc.getEchoParameter(), 0.4f);
    auto at = [&] (float amount, float scale, float ago)
    {
        setParam (proc.getAmountParameter(), amount);
        return shoot (proc, scale, ago);
    };
    std::vector<gkweb::Shot> shots { { "hero", at (0.75f, 3.0f, 0.04f) }, { "25", at (0.25f, 2.0f, 0.3f) }, { "100", at (1.0f, 2.0f, 0.04f) } };
    // the "..." panel, in the hero's state (only the panel changes on the site)
    setParam (proc.getAmountParameter(), 0.75f);
    shots.push_back ({ "settings", shoot (proc, 2.0f, 0.04f, true) });
    gkweb::PluginInfo info;
    info.slug = "pew-pew";
    info.name = "Pew Pew";
    info.taglineFr = juce::String::fromUTF8 ("Le pew disco, en instrument \xc3\xa0 un knob");
    info.taglineEn = "The disco pew, as a one-knob instrument";
    info.palette = pp::PewPewEditor::makePalette();
    info.assetsDir = repoRoot().getChildFile ("plugins/pew_pew/Assets");
    info.framePrefix = "tomi_";
    info.heroFrame = std::atoi (std::getenv ("GK_HERO") != nullptr ? std::getenv ("GK_HERO") : "26");
    for (int i = 0; i < 35; ++i)
        info.poses.push_back (i);
    gkweb::writePlugin (info, shots, out);
    return 0;
}
} // namespace

int main (int argc, char** argv)
{
#if JUCE_WINDOWS
    _putenv_s ("GK_NO_UPDATE_CHECK", "1"); // no network: screenshots and tests never depend on the website
#else
    setenv ("GK_NO_UPDATE_CHECK", "1", 1); // no network: screenshots and tests never depend on the website
#endif
    juce::ScopedJuceInitialiser_GUI juceInit;
    if (argc > 1 && juce::String (argv[1]) == "--web")
        return runWeb (juce::File::getCurrentWorkingDirectory().getChildFile (argc > 2 ? argv[2] : "web-assets"));
    const auto outDir = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "screenshots/pew_pew");
    outDir.createDirectory();

    pp::PewPewProcessor proc;
    const auto& presets = proc.getPresets();
    std::vector<std::vector<std::pair<juce::String, juce::Image>>> rows;
    for (int p = 0; p < presets.size(); ++p)
    {
        std::vector<std::pair<juce::String, juce::Image>> row;
        const auto slug = presets[p].name.toLowerCase().replaceCharacter (' ', '_');
        setParam (proc.getPresetParameter(), (float) p);
        for (int variant = 0; variant < 7; ++variant)
        {
            const bool bypass = variant == 6;
            const float amount = variant < 3 ? 0.5f * (float) variant : variant < 6 ? 0.5f * (float) (variant - 3) : 0.6f;
            const float fx = variant >= 3 && variant < 6 ? 1.0f : 0.0f;
            setParam (proc.getAmountParameter(), amount);
            setParam (proc.getRoomParameter(), fx);
            setParam (proc.getEchoParameter(), fx);
            setParam (proc.getBypassParameterObject(), bypass ? 1.0f : 0.0f);
            const auto tag = bypass ? juce::String ("bypass")
                                    : juce::String (juce::roundToInt (amount * 100.0f)) + (fx > 0.0f ? "_fx100" : "");
            for (float scale : { 1.0f, 2.0f })
            {
                const auto img = shoot (proc, scale, bypass ? -1.0f : 0.04f);
                writePng (img, outDir.getChildFile (slug + "_" + tag + (scale > 1.5f ? "@2x" : "") + ".png"));
                if (scale < 1.5f)
                    row.push_back ({ presets[p].name + " - " + (bypass ? juce::String ("bypass")
                                                                       : juce::String (juce::roundToInt (amount * 100.0f)) + " %" + (fx > 0.0f ? ", ROOM / ECHO 100 %" : "")),
                                     img });
            }
        }
        rows.push_back (std::move (row));
    }
    writePng (sheetOf (rows), outDir.getChildFile ("contact_sheet.png"));

    // A hit at three moments, for each knob zone (Laser Pew, ROOM / ECHO 60 %)
    std::vector<std::vector<std::pair<juce::String, juce::Image>>> hitRows;
    setParam (proc.getPresetParameter(), 0.0f);
    setParam (proc.getBypassParameterObject(), 0.0f);
    setParam (proc.getRoomParameter(), 0.6f);
    setParam (proc.getEchoParameter(), 0.6f);
    for (float amount : { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f })
    {
        std::vector<std::pair<juce::String, juce::Image>> row;
        setParam (proc.getAmountParameter(), amount);
        for (float ago : { 0.03f, 0.3f, 1.5f })
        {
            const auto img = shoot (proc, 1.0f, ago);
            row.push_back ({ juce::String (juce::roundToInt (amount * 100.0f)) + " %, " + juce::String (juce::roundToInt (ago * 1000.0f)) + " ms after the hit", img });
            writePng (img, outDir.getChildFile ("hit_" + juce::String (juce::roundToInt (amount * 100.0f)) + "_" + juce::String (juce::roundToInt (ago * 1000.0f)) + "ms.png"));
        }
        hitRows.push_back (std::move (row));
    }
    writePng (sheetOf (hitRows), outDir.getChildFile ("hits_sheet.png"));
    // The "..." panel open
    for (float scale : { 1.0f, 2.0f })
        writePng (shoot (proc, scale, 0.3f, true), outDir.getChildFile (juce::String ("panel") + (scale > 1.5f ? "@2x" : "") + ".png"));
    // The drawn ROLL (8 hits): a fade out with a rise, LEVEL then PITCH
    {
        pp::PewPewProcessor rollProc;
        setParam (rollProc.getRollParameter(), 1.0f);
        setParam (rollProc.getKnobParameter (pp::PewPewDsp::hitsKnob), 8.0f);
        auto pattern = pp::RollPattern::make (pp::RollPattern::Shape::fadeOut, 8);
        pattern.pitch = pp::RollPattern::make (pp::RollPattern::Shape::rise, 8).pitch;
        pattern.level[3] = 0.0f;
        rollProc.setRollPattern (pattern);
        for (bool pitch : { false, true })
        {
            rollProc.editorScale.store (2.0f);
            std::unique_ptr<juce::AudioProcessorEditor> ed (rollProc.createEditor());
            auto* editor = dynamic_cast<pp::PewPewEditor*> (ed.get());
            editor->setHitOverride (0.3f);
            editor->setPanelOpen (true);
            editor->setRollPitchView (pitch);
            editor->snapForSnapshot();
            writePng (editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f),
                      outDir.getChildFile (juce::String ("panel_roll_") + (pitch ? "pitch" : "level") + "@2x.png"));
        }
    }
    std::cout << "screenshots written to " << outDir.getFullPathName() << std::endl;
    {
        // the "?" guide open
        pp::PewPewProcessor guideProc;
        guideProc.editorScale.store (2.0f);
        std::unique_ptr<juce::AudioProcessorEditor> guideEd (guideProc.createEditor());
        auto* guideEditor = dynamic_cast<gk::OneKnobEditor*> (guideEd.get());
        guideEditor->showGuide (true);
        guideEditor->snapForSnapshot();
        const auto guideFile = outDir.getChildFile ("guide@2x.png");
        guideFile.deleteFile();
        juce::FileOutputStream guideOut (guideFile);
        juce::PNGImageFormat().writeImageToStream (guideEditor->createComponentSnapshot (guideEditor->getLocalBounds(), true, 1.0f), guideOut);
    }
    return 0;
}
