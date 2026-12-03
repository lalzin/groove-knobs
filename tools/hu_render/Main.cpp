// hu_render <output folder>: HANDS UP's step demos, one 24-bit WAV each
// (48 kHz, the build note held for its bars, then one bar of tail).

#include "HandsUpBounce.h"

namespace
{
struct Demo
{
    const char* file;
    int bars;
    double bpm;
    int rise, roll, rampStyle, rampTop, division, feel;
    float swing, freeHz, hype;
};

void set (juce::RangedAudioParameter& p, float plain) { p.setValueNotifyingHost (p.convertTo0to1 (plain)); }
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

    // rise: 0 Off .. 4 = 8 bars; roll: 0 RAMP 1 FIXED 2 FREE; rampStyle: 0 STEP 1 SMOOTH;
    // rampTop: 0 1/32 1 1/64; division: 0 1/4 .. 5 1/128; feel: 0 straight 1 triplet 2 dotted
    const Demo demos[] = {
        { "01_ramp_step_8bars_124bpm.wav", 8, 124.0, 4, 0, 0, 0, 2, 0, 0.0f, 16.0f, 0.0f },
        { "02_ramp_smooth_8bars_124bpm.wav", 8, 124.0, 4, 0, 1, 0, 2, 0, 0.0f, 16.0f, 0.0f },
        { "03_ramp_step_to_1-64_4bars_128bpm.wav", 4, 128.0, 3, 0, 0, 1, 2, 0, 0.0f, 16.0f, 0.0f },
        { "04_ramp_smooth_to_1-64_16bars_124bpm.wav", 16, 124.0, 5, 0, 1, 1, 2, 0, 0.0f, 16.0f, 0.0f },
        { "05_ramp_step_1bar_124bpm.wav", 1, 124.0, 1, 0, 0, 0, 2, 0, 0.0f, 16.0f, 0.0f },
        { "06_fixed_1-16_2bars_124bpm.wav", 2, 124.0, 2, 1, 0, 0, 2, 0, 0.0f, 16.0f, 0.0f },
        { "07_fixed_1-16_swing66_2bars_124bpm.wav", 2, 124.0, 2, 1, 0, 0, 2, 0, 0.66f, 16.0f, 0.0f },
        { "08_fixed_1-8_triplet_2bars_124bpm.wav", 2, 124.0, 2, 1, 0, 0, 1, 1, 0.0f, 16.0f, 0.0f },
        { "09_fixed_1-8_dotted_2bars_124bpm.wav", 2, 124.0, 2, 1, 0, 0, 1, 2, 0.0f, 16.0f, 0.0f },
        { "10_fixed_1-32_2bars_124bpm.wav", 2, 124.0, 2, 1, 0, 0, 3, 0, 0.0f, 16.0f, 0.0f },
        { "11_free_32hz_2bars_124bpm.wav", 2, 124.0, 2, 2, 0, 0, 2, 0, 0.0f, 32.0f, 0.0f },
        { "12_free_8hz_2bars_124bpm.wav", 2, 124.0, 2, 2, 0, 0, 2, 0, 0.0f, 8.0f, 0.0f },
    };

    const double sr = 48000.0;
    for (const auto& d : demos)
    {
        hu::HandsUpProcessor proc;
        using D = hu::HandsUpDsp;
        set (proc.getChoice (D::riseChoice), (float) d.rise);
        set (proc.getChoice (D::rollChoice), (float) d.roll);
        set (proc.getChoice (D::rampStyleChoice), (float) d.rampStyle);
        set (proc.getChoice (D::rampTopChoice), (float) d.rampTop);
        set (proc.getChoice (D::fixedDivChoice), (float) d.division);
        set (proc.getChoice (D::feelChoice), (float) d.feel);
        set (proc.getKnob (D::swingKnob), d.swing);
        set (proc.getKnob (D::freeRateKnob), d.freeHz);
        set (proc.getHypeParameter(), d.hype);
        const auto audio = hu::bounce::renderBuild (proc, d.bars, d.bpm, sr, 1.0);
        const auto f = out.getChildFile (d.file);
        const bool ok = hu::bounce::writeWav (audio, sr, f);
        std::printf ("%s %s (%d hits, peak %.2f)\n", ok ? "ok " : "ERR", f.getFullPathName().toRawUTF8(),
                     proc.getHandsUpDsp().telemetry.hits.load(), (double) audio.getMagnitude (0, audio.getNumSamples()));
    }
    return 0;
}
