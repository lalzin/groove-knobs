// hu_render <output folder>: HANDS UP's demos, one 24-bit WAV (48 kHz) per
// preset, rendered like the RENDER button does (124 BPM, the build, the drop
// on its bar line, one bar of tail), plus a few roll-mode studies.

#include "HandsUpBounce.h"

namespace
{
void set (juce::RangedAudioParameter& p, float plain) { p.setValueNotifyingHost (p.convertTo0to1 (plain)); }
using D = hu::HandsUpDsp;
} // namespace

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI juce;
#if JUCE_WINDOWS
    _putenv_s ("GK_NO_UPDATE_CHECK", "1");
#else
    setenv ("GK_NO_UPDATE_CHECK", "1", 1);
#endif
    const juce::File out = argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1])
                                    : juce::File::getCurrentWorkingDirectory().getChildFile ("hu_demos");
    out.createDirectory();
    const double sr = 48000.0, bpm = 124.0;

    auto write = [&] (hu::HandsUpProcessor& proc, const juce::String& name, hu::HandsUpProcessor::RenderSettings rs)
    {
        rs.bpm = bpm;
        rs.sampleRate = sr;
        const auto audio = proc.renderOffline (rs);
        const auto f = out.getChildFile (name);
        const bool ok = hu::bounce::writeWav (audio, sr, f);
        std::printf ("%s %s (peak %.2f)\n", ok ? "ok " : "ERR", f.getFileName().toRawUTF8(), (double) audio.getMagnitude (0, audio.getNumSamples()));
    };

    // the 12 presets: each over its own AUTO RISE length (4 bars without one)
    hu::HandsUpProcessor proc;
    for (int i = 0; i < proc.getPresets().size(); ++i)
    {
        set (proc.getPresetParameter(), (float) i);
        hu::HandsUpProcessor::RenderSettings rs;
        const int rise = D::riseBarsFor (proc.getChoice (D::riseChoice).getIndex());
        rs.downlifter = proc.getChoice (D::renderModeChoice).getIndex() == 1;
        rs.bars = rs.downlifter ? D::downBarsFor (proc.getChoice (D::downLengthChoice).getIndex()) : (rise > 0 ? rise : 4);
        rs.tailBars = 1.0;
        write (proc, juce::String (i + 1).paddedLeft ('0', 2) + "_" + hu::HandsUpProcessor::renderFileName (proc.currentPresetName(), bpm, rs.bars), rs);
    }

    // studies: the roll modes on the default preset
    struct Study
    {
        const char* file;
        int roll, rampStyle, division, feel;
        float swing, freeHz;
    };
    const Study studies[] = {
        { "study_ramp_smooth.wav", 0, 1, 2, 0, 0.0f, 16.0f },
        { "study_fixed_1-16_swing66.wav", 1, 0, 2, 0, 0.66f, 16.0f },
        { "study_fixed_1-8_triplet.wav", 1, 0, 1, 1, 0.0f, 16.0f },
        { "study_free_32hz.wav", 2, 0, 2, 0, 0.0f, 32.0f },
    };
    for (const auto& s : studies)
    {
        hu::HandsUpProcessor p;
        set (p.getChoice (D::riseChoice), 3.0f); // 4 bars
        set (p.getChoice (D::rollChoice), (float) s.roll);
        set (p.getChoice (D::rampStyleChoice), (float) s.rampStyle);
        set (p.getChoice (D::fixedDivChoice), (float) s.division);
        set (p.getChoice (D::feelChoice), (float) s.feel);
        set (p.getKnob (D::swingKnob), s.swing);
        set (p.getKnob (D::freeRateKnob), s.freeHz);
        hu::HandsUpProcessor::RenderSettings rs;
        rs.bars = 4;
        write (p, s.file, rs);
    }
    // the downlifter, 2 bars
    {
        hu::HandsUpProcessor p;
        hu::HandsUpProcessor::RenderSettings rs;
        rs.bars = 2;
        rs.downlifter = true;
        write (p, "study_downlifter_2bars.wav", rs);
    }
    return 0;
}
