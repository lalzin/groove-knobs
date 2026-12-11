// bw_screenshots - renders the Backwash editor offscreen:
//   every preset at 0 / 25 / 50 / 75 / 100 % with its default chips, bypassed,
//   at 100 % and 200 % scale, plus the breath at three moments for the four
//   LONG / SHIMMER combinations.
//   bw_screenshots [out-dir]   (default: screenshots/backwash)
// Writes contact_sheet.png and breath_sheet.png for review.

#include "BackwashEditor.h"
#include "Studio/StudioPanel.h"
#include "WebAssets.h"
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

juce::Image shoot (bw::BackwashProcessor& proc, float scale, float inhale = 0.5f, std::function<void (bw::BackwashEditor&)> setup = {})
{
    proc.editorScale.store (juce::jmin (2.0f, scale)); // the editor caps its zoom at 200 %
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    auto* editor = dynamic_cast<bw::BackwashEditor*> (ed.get());
    editor->setInhaleOverride (proc.getAmountParameter().getValue() > 0.0f ? inhale : 0.0f);
    editor->snapForSnapshot();
    if (setup)
        setup (*editor);
    gkweb::recordBounds (*editor); // (--web: where each button sits, for the site)
    return editor->createComponentSnapshot (editor->getLocalBounds(), true, juce::jmax (1.0f, scale / 2.0f));
}

juce::Image sheetOf (const std::vector<std::vector<std::pair<juce::String, juce::Image>>>& rows)
{
    constexpr int w = 860, h = 520, pad = 12, label = 28;
    const int cols = (int) rows.front().size();
    juce::Image sheet (juce::Image::RGB, cols * (w + pad) + pad, (int) rows.size() * (h + pad + label) + pad, true);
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
// A sung-like line of seven words over two bars at 124 BPM (the studio's take)
bw::studio::Take singLine()
{
    bw::studio::Take t;
    t.sampleRate = 48000.0;
    t.bpm = 124.0;
    t.bars = 2;
    t.source = "GRAB";
    t.audio.setSize (2, (int) std::llround (2 * t.samplesPerBar()));
    t.audio.clear();
    const double starts[] { 0.05, 0.45, 0.9, 1.5, 2.3, 2.75, 3.2 }, lens[] { 0.3, 0.35, 0.5, 0.6, 0.35, 0.3, 0.55 };
    const double hz[] { 220.0, 247.0, 262.0, 294.0, 262.0, 247.0, 220.0 };
    for (int w = 0; w < 7; ++w)
    {
        const int a = (int) (starts[w] * 48000.0), n = (int) (lens[w] * 48000.0);
        for (int i = 0; i < n && a + i < t.audio.getNumSamples(); ++i)
        {
            const double tt = i / 48000.0, env = std::sin (juce::MathConstants<double>::pi * i / n);
            double v = 0.0;
            for (int k = 1; k < 8; ++k)
                v += std::sin (2.0 * juce::MathConstants<double>::pi * hz[w] * k * tt) / k;
            for (int ch = 0; ch < 2; ++ch)
                t.audio.setSample (ch, a + i, (float) (0.3 * env * v));
        }
    }
    return t;
}

const bw::studio::StudioState::Preset& studioPreset (const char* name)
{
    for (const auto& p : bw::studio::StudioState::presets())
        if (juce::String (p.name) == name)
            return p;
    jassertfalse;
    return bw::studio::StudioState::presets().front();
}

juce::File repoRoot()
{
    for (auto d = juce::File::getCurrentWorkingDirectory(); d.exists() && ! d.isRoot(); d = d.getParentDirectory())
        if (d.getChildFile ("plugins").isDirectory() && d.getChildFile ("modules/groove_core").isDirectory())
            return d;
    return juce::File::getCurrentWorkingDirectory();
}

// --web: visuals for lalzin.com (run after ff_ and bt_screenshots --web for
// the suite visuals)
int runWeb (const juce::File& out)
{
    bw::BackwashProcessor proc;
    proc.setCurrentProgram (0);
    // a captured memory: no "empty" warning dots on the marketing shots
    proc.getBackwashDsp().getTelemetry().liveMemoryReady.store (true);
    proc.getBackwashDsp().getTelemetry().liveMemoryComplete.store (true);
    auto at = [&] (float amount, float scale, float inhale)
    {
        setParam (proc.getAmountParameter(), amount);
        return shoot (proc, scale, inhale);
    };
    setParam (proc.getShimmerParameter(), 1.0f);
    auto hero = at (1.0f, 3.0f, 0.95f);
    setParam (proc.getShimmerParameter(), 0.0f);
    std::vector<gkweb::Shot> shots { { "hero", hero } };
    // (bounds of the EFFECT page in the hero's state: hero is taken at 3x, the
    // bounds are in % of the editor, the same at any scale)
    shots.push_back ({ "50", at (0.5f, 2.0f, 0.6f) });
    shots.push_back ({ "75", at (0.75f, 2.0f, 0.8f) });

    // Backwash 2: the five EFFECT presets with live FX (the FX strip under the preset bar)
    for (const char* name : { "Tape Dub", "Heaven Rise", "Phone Call", "Dark Dive", "Fuzz Slam" })
    {
        bw::BackwashProcessor pp;
        pp.getBackwashDsp().getTelemetry().liveMemoryReady.store (true);
        pp.getBackwashDsp().getTelemetry().liveMemoryComplete.store (true);
        const auto& presets = pp.getPresets();
        int index = 0;
        for (int i = 0; i < presets.size(); ++i)
            if (presets[i].name == name)
                index = i;
        setParam (pp.getPresetParameter(), (float) index);
        pp.setCurrentProgram (index); // its chips and its live FX
        setParam (pp.getAmountParameter(), 0.85f);
        shots.push_back ({ juce::String (name).toLowerCase().replaceCharacter (' ', '-'), shoot (pp, 2.0f, 0.85f) });
    }

    // Backwash 2: the STUDIO page (860 x 616, taken at 2x), one take, one word chosen
    {
        bw::BackwashProcessor sp;
        sp.setPlayConfigDetails (2, 2, 48000.0, 512);
        sp.prepareToPlay (48000.0, 512);
        sp.getBackwashDsp().getTelemetry().liveMemoryReady.store (true);
        sp.getBackwashDsp().getTelemetry().liveMemoryComplete.store (true);
        sp.editorPage.store (1);
        auto ready = [] (bw::BackwashEditor& e) { e.getStudio().refresh(); e.getStudio().waitForRender(); e.getStudio().refresh(); };
        sp.studio.setTake (singLine());
        sp.studio.setSelection (sp.studio.getWords()[2]);
        auto mode = [&] (const char* preset, const char* name)
        {
            sp.studio.applyPreset (studioPreset (preset));
            shots.push_back ({ name, shoot (sp, 2.0f, 0.5f, ready) });
        };
        mode ("Long Wash", "studio-riser");
        setParam (sp.studio.output, 1.0f); // EXPORT FX ONLY: the same file without the original word
        shots.push_back ({ "studio-fxonly", shoot (sp, 2.0f, 0.5f, ready) });
        setParam (sp.studio.output, 0.0f);
        mode ("Accel Roll", "studio-stutter");
        mode ("Dub Echo", "studio-throw");
        // SWELL: the EFFECT page's sound (Heaven Rise, its live FX) rendered on the word
        {
            const auto& presets = sp.getPresets();
            for (int i = 0; i < presets.size(); ++i)
                if (presets[i].name == "Heaven Rise")
                {
                    setParam (sp.getPresetParameter(), (float) i);
                    sp.setCurrentProgram (i);
                }
            setParam (sp.getAmountParameter(), 0.85f);
            sp.studio.applyPreset (studioPreset ("Vocal Rise")); // (the studio's FX back to zero)
            setParam (sp.studio.mode, 3.0f);
            shots.push_back ({ "studio-swell", shoot (sp, 2.0f, 0.5f, ready) });
        }
        // REC: recording what comes in, bar 2 of at most 8 (STOP when you want)
        {
            sp.studio.applyPreset (studioPreset ("Long Wash"));
            gk::OfflinePlayHead ph;
            ph.bpm = 124.0;
            ph.sampleRate = 48000.0;
            ph.playing = true;
            sp.setPlayHead (&ph);
            const auto line = singLine();
            juce::MidiBuffer midi;
            sp.startRecord();
            const int bar = (int) std::llround (line.samplesPerBar());
            for (int pos = 0; pos < (int) (2.6 * bar); pos += 512)
            {
                ph.samplePosition = (int) (0.75 * bar) + pos;
                juce::AudioBuffer<float> b (2, 512);
                for (int ch = 0; ch < 2; ++ch)
                    b.copyFrom (ch, 0, line.audio, ch, (pos + (int) (0.75 * bar)) % (line.audio.getNumSamples() - 512), 512);
                sp.processBlock (b, midi);
                sp.pollRecord();
            }
            shots.push_back ({ "studio-rec", shoot (sp, 2.0f, 0.5f, ready) });
            sp.cancelRecord();
            sp.setPlayHead (nullptr);
        }
    }

    gkweb::PluginInfo info;
    info.slug = "backwash";
    info.name = "Backwash";
    info.taglineFr = juce::String::fromUTF8 ("La reverb invers\xc3\xa9""e cal\xc3\xa9""e sur le tempo, en un knob");
    info.taglineEn = "Tempo-synced reverse reverb, in one knob";
    info.palette = bw::BackwashEditor::makePalette();
    info.assetsDir = repoRoot().getChildFile ("plugins/backwash/Assets");
    info.framePrefix = "swell_";
    info.heroFrame = std::atoi (std::getenv ("GK_HERO") != nullptr ? std::getenv ("GK_HERO") : "11");
    for (int i = 0; i < 12; ++i)
        info.poses.push_back (i);
    gkweb::writePlugin (info, shots, out);

    auto suitePalette = info.palette;
    gkweb::writeSuite (out, { { "french-filter", "" }, { "boogie-trio", "" }, { "backwash", "" } }, suitePalette);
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
    const auto outDir = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "screenshots/backwash");
    outDir.createDirectory();

    bw::BackwashProcessor proc;
    const auto& presets = proc.getPresets();
    const float amounts[] { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f };
    std::vector<std::vector<std::pair<juce::String, juce::Image>>> rows;

    for (int p = 0; p < presets.size(); ++p)
    {
        std::vector<std::pair<juce::String, juce::Image>> row;
        const auto slug = presets[p].name.toLowerCase().replaceCharacter (' ', '_');
        for (int variant = 0; variant < 6; ++variant)
        {
            const bool bypass = variant == 5;
            const float amount = bypass ? 0.75f : amounts[variant];
            setParam (proc.getPresetParameter(), (float) p);
            proc.setCurrentProgram (p); // applies the preset's chip defaults
            setParam (proc.getAmountParameter(), amount);
            setParam (proc.getBypassParameterObject(), bypass ? 1.0f : 0.0f);
            const auto tag = bypass ? juce::String ("bypass") : juce::String (juce::roundToInt (amount * 100.0f));
            for (float scale : { 1.0f, 2.0f })
            {
                const auto img = shoot (proc, scale);
                writePng (img, outDir.getChildFile (slug + "_" + tag + (scale > 1.5f ? "@2x" : "") + ".png"));
                if (scale < 1.5f)
                    row.push_back ({ presets[p].name + " - " + (bypass ? juce::String ("bypass") : tag + " %"), img });
            }
        }
        rows.push_back (std::move (row));
    }
    writePng (sheetOf (rows), outDir.getChildFile ("contact_sheet.png"));

    // The breath at three moments (start, middle, just before the hit), for
    // each LONG / SHIMMER combination (Snare Swell at 75 %)
    std::vector<std::vector<std::pair<juce::String, juce::Image>>> chipRows;
    setParam (proc.getBypassParameterObject(), 0.0f);
    proc.setCurrentProgram (0);
    setParam (proc.getAmountParameter(), 0.75f);
    for (int combo = 0; combo < 4; ++combo)
    {
        std::vector<std::pair<juce::String, juce::Image>> row;
        setParam (proc.getLongParameter(), (float) (combo & 1));
        setParam (proc.getShimmerParameter(), (float) (combo >> 1));
        const juce::String chips = juce::String ("long ") + ((combo & 1) ? "on" : "off") + ", shimmer " + ((combo >> 1) ? "on" : "off");
        for (float inhale : { 0.1f, 0.5f, 0.95f })
        {
            const auto img = shoot (proc, 1.0f, inhale);
            const auto moment = juce::String (inhale < 0.3f ? "start" : inhale < 0.7f ? "middle" : "before hit");
            writePng (img, outDir.getChildFile ("breath_" + moment.replaceCharacter (' ', '_') + "_l" + juce::String (combo & 1) + "_s"
                                                + juce::String (combo >> 1) + ".png"));
            row.push_back ({ moment + " - " + chips, img });
        }
        chipRows.push_back (std::move (row));
    }
    // The highest wave (100 %, LONG + SHIMMER, deep breath), then the LIVE
    // and LOCK modes
    {
        std::vector<std::pair<juce::String, juce::Image>> row;
        setParam (proc.getAmountParameter(), 1.0f);
        setParam (proc.getLongParameter(), 1.0f);
        setParam (proc.getShimmerParameter(), 1.0f);
        for (float inhale : { 0.1f, 0.95f })
        {
            const auto img = shoot (proc, 2.0f, inhale);
            writePng (img, outDir.getChildFile (juce::String ("max_wave_") + (inhale > 0.5f ? "before_hit" : "start") + "@2x.png"));
            row.push_back ({ juce::String ("100 %, long + shimmer, breath ") + juce::String (inhale), shoot (proc, 1.0f, inhale) });
        }
        setParam (proc.getLiveParameter(), 1.0f);
        row.push_back ({ "LIVE on", shoot (proc, 1.0f, 0.5f) });
        writePng (shoot (proc, 2.0f, 0.5f), outDir.getChildFile ("live_on@2x.png"));
        setParam (proc.getLockParameter(), 1.0f);
        row.push_back ({ "LIVE + LOCK", shoot (proc, 1.0f, 0.5f) });
        writePng (shoot (proc, 2.0f, 0.5f), outDir.getChildFile ("live_lock@2x.png"));
        // the longest selector labels
        setParam (proc.getSwellLengthParameter(), 1.0f);
        setParam (proc.getHitsParameter(), 5.0f);
        row.push_back ({ "1/4 BEAT, 1 / 2 BARS", shoot (proc, 1.0f, 0.5f) });
        writePng (shoot (proc, 2.0f, 0.5f), outDir.getChildFile ("selectors_long@2x.png"));
        setParam (proc.getSwellLengthParameter(), 0.0f);
        setParam (proc.getHitsParameter(), 0.0f);
        setParam (proc.getLiveParameter(), 0.0f);
        setParam (proc.getLockParameter(), 0.0f);
        // the EFFECT page's FX strip, some effects on
        setParam (proc.liveFx.echo, 0.4f);
        setParam (proc.liveFx.reverb, 0.5f);
        setParam (proc.liveFx.filter, -0.2f);
        writePng (shoot (proc, 2.0f, 0.5f), outDir.getChildFile ("effect_fx@2x.png"));
        proc.liveFx.reset();
        chipRows.push_back (std::move (row));
    }
    writePng (sheetOf (chipRows), outDir.getChildFile ("breath_sheet.png"));

    // STUDIO (Backwash 2): empty, a take (sung-like words), RISER, STUTTER
    {
        bw::BackwashProcessor sp;
        sp.setPlayConfigDetails (2, 2, 48000.0, 512);
        sp.prepareToPlay (48000.0, 512);
        sp.editorPage.store (1); // the STUDIO page
        auto studioReady = [] (bw::BackwashEditor& e) { e.getStudio().refresh(); e.getStudio().waitForRender(); };
        writePng (shoot (sp, 2.0f, 0.5f, studioReady), outDir.getChildFile ("studio_empty@2x.png"));
        auto t = singLine();
        sp.studio.setTake (t);
        sp.studio.setSelection (sp.studio.getWords()[2]);
        writePng (shoot (sp, 2.0f, 0.5f, studioReady), outDir.getChildFile ("studio_riser@2x.png"));
        setParam (sp.studio.mode, 1.0f);
        setParam (sp.studio.stutterAccel, 0.6f);
        setParam (sp.studio.stutterPitch, 2.0f);
        writePng (shoot (sp, 2.0f, 0.5f, studioReady), outDir.getChildFile ("studio_stutter@2x.png"));
        writePng (shoot (sp, 1.0f, 0.5f, studioReady), outDir.getChildFile ("studio_stutter.png"));
        setParam (sp.studio.fxEcho, 0.5f);
        setParam (sp.studio.fxReverb, 0.4f);
        setParam (sp.studio.fxRamp, 0.7f);
        setParam (sp.studio.fxFilter, -0.3f);
        setParam (sp.studio.fxPhone, 0.6f);
        sp.studio.applyPreset (bw::studio::StudioState::presets()[14]);
        writePng (shoot (sp, 2.0f, 0.5f, studioReady), outDir.getChildFile ("studio_throw@2x.png"));
        setParam (sp.studio.mode, 3.0f); // SWELL
        setParam (sp.getAmountParameter(), 0.8f);
        writePng (shoot (sp, 2.0f, 0.5f, studioReady), outDir.getChildFile ("studio_swell@2x.png"));
        setParam (sp.studio.fxEcho, 0.5f);
        setParam (sp.studio.fxRamp, 0.7f);
        setParam (sp.studio.fxPhone, 0.6f);
        writePng (shoot (sp, 2.0f, 0.5f, studioReady), outDir.getChildFile ("studio_fx@2x.png"));
        auto guide = [] (bw::BackwashEditor& e) { e.getStudio().showGuide (true); };
        writePng (shoot (sp, 2.0f, 0.5f, guide), outDir.getChildFile ("studio_guide@2x.png"));
    }
    std::cout << "screenshots written to " << outDir.getFullPathName() << std::endl;
    {
        // the "?" guide open
        bw::BackwashProcessor guideProc;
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
