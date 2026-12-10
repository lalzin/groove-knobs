#include "SingItBackProcessor.h"
#include "SingItBackGuide.h"
#include "SingItBackEditor.h"
#include <SingItBackPresets.h>

namespace sib
{
namespace
{
    gk::OneKnobConfig makeConfig()
    {
        gk::OneKnobConfig cfg;
        cfg.productName = SIB_PRODUCT_NAME;
        cfg.version = SIB_VERSION_STRING;
        cfg.updateSlug = "sing-it-back"; // key in lalzin.com/plugins/versions.json
        cfg.guideFr = singItBackGuideFr(); // the "?" guide (SingItBackGuide.h, generated)
        cfg.guideEn = singItBackGuideEn();
        cfg.suiteName = GK_SUITE_NAME;
        cfg.companyName = GK_COMPANY_NAME;
        // No presets: every setting is a parameter with a good default
        gk::PresetManager pm;
        const auto added = pm.add (juce::String::fromUTF8 (SIBPresets::default_json, SIBPresets::default_jsonSize));
        jassertquiet (added.wasOk());
        cfg.presets = std::move (pm);
        cfg.hasPresetParameter = false;
        cfg.amountParamId = "crowd";
        cfg.amountParamName = "Crowd";
        cfg.defaultAmount = 0.25f;
        cfg.knobLowLabel = "SOLO";
        cfg.knobHighLabel = "CROWD";
        cfg.switches = { { "snap", "Snap to scale", "SNAP", true } };
        cfg.knobs = { { "spread", "Spread", "SPREAD", 0.6f },
                      { "humanize", "Humanize", "HUMAN", 0.5f },
                      { "dropouts", "Dropouts", "DROPS", 0.3f },
                      { "room", "Room", "ROOM", 0.4f },
                      // VOL: the output level, -inf .. +12 dB (0 dB at ~70 % of the travel)
                      { "volume", "Volume", "VOL", 0.0f, -60.0f, 12.0f, 1.96f, "dB" } };
        cfg.outputGainKnob = 4;
        // the voice panel (like a harmony engine): per voice, a level, a pan,
        // a size (formants: + smaller / brighter, - bigger / darker) and a part
        for (int k = 0; k < SingItBackDsp::maxVoices; ++k)
            cfg.knobs.push_back ({ "v" + juce::String (k + 1) + "Level", "Voice " + juce::String (k + 1) + " level", "LEVEL", 0.0f, -30.0f, 6.0f, 1.0f, "dB" });
        for (int k = 0; k < SingItBackDsp::maxVoices; ++k)
            cfg.knobs.push_back ({ "v" + juce::String (k + 1) + "Pan", "Voice " + juce::String (k + 1) + " pan", "PAN", SingItBackDsp::defaultPan (k), -1.0f, 1.0f });
        for (int k = 0; k < SingItBackDsp::maxVoices; ++k)
            cfg.knobs.push_back ({ "v" + juce::String (k + 1) + "Size", "Voice " + juce::String (k + 1) + " size", "SIZE", 0.0f, -0.3f, 0.3f });
        // (English names; the IDs and the order of the options as they were: a
        // session saved with the French names is translated when it loads)
        cfg.choices = { { "key", "Key", "KEY", { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" }, 0 },
                        { "scale", "Scale", "SCALE", { "Major", "Minor", "Dorian", "Mixolydian", "Penta major", "Penta minor" }, 0 },
                        { "harmony", "Harmony", "HARMONY", { "Unison", "Auto", "Octaves", "Thirds", "Fifths", "Fourths" }, 0 },
                        { "voices", "Voices", "VOICES", { "4", "8", "12" }, 1 },
                        { "roomSize", "Room size", "ROOM SIZE", { "Small", "Club", "Stadium" }, 1 },
                        { "style", "Style", "STYLE", { "Club", "Gospel", "Stadium", "Choir", "Kids", "Giants", "Robots" }, 0 },
                        { "response", "Response", "RESPONSE", { "Together", "1/2 bar", "1 bar" }, 0 } };
        for (int k = 0; k < SingItBackDsp::maxVoices; ++k)
            cfg.choices.push_back ({ "v" + juce::String (k + 1) + "Part", "Voice " + juce::String (k + 1) + " part", "PART", SingItBackDsp::partNames(), 0, true });
        // the note names shown (added last: the earlier parameters keep their places)
        cfg.choices.push_back ({ "notation", "Notation", "NOTATION", { juce::String::fromUTF8 ("Do R\xc3\xa9 Mi"), "C D E" }, 0, true, false }); // (display only: not automatable)
        // HARMONY FROM MIDI (added last): the notes held choose the crowd's notes
        cfg.choices.push_back ({ "harmonySource", "Harmony source", "HARMONY FROM", { "Audio", "MIDI" }, 0, true });
        cfg.wantsMidi = true; // (an effect that takes MIDI: the AU type stays "aufx", as Head Spin)
        cfg.editorBuildsControls = false; // the editor's own layout: scale bar, selectors, advanced panel
        cfg.engineAlwaysRuns = true;   // pitch tracking and the UI keep going at 0 %
        cfg.tailSeconds = 3.0;         // stadium reverb
        return cfg;
    }
} // namespace

SingItBackProcessor::SingItBackProcessor() : OneKnobProcessor (makeConfig(), std::make_unique<SingItBackDsp>())
{
    listener.prepare (44100.0);
}

SingItBackProcessor::~SingItBackProcessor()
{
    stopTimer();
}

juce::AudioProcessorEditor* SingItBackProcessor::createEditor()
{
    return new SingItBackEditor (*this);
}

void SingItBackProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    listener.cancel();
    listener.prepare (sampleRate);
    OneKnobProcessor::prepareToPlay (sampleRate, samplesPerBlock);
}

void SingItBackProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    // LISTEN: the input (mono) handed to the analysis, before anything else
    if (listener.isListening())
    {
        const int nch = juce::jmin (2, getTotalNumInputChannels(), buffer.getNumChannels());
        std::array<float, 256> mono {};
        for (int start = 0; start < buffer.getNumSamples() && nch > 0; start += (int) mono.size())
        {
            const int n = juce::jmin ((int) mono.size(), buffer.getNumSamples() - start);
            for (int i = 0; i < n; ++i)
            {
                float x = 0.0f;
                for (int c = 0; c < nch; ++c)
                    x += buffer.getSample (c, start + i);
                mono[(size_t) i] = x / (float) nch;
            }
            listener.push (mono.data(), n);
        }
    }
    OneKnobProcessor::processBlock (buffer, midi);
}

void SingItBackProcessor::startListening()
{
    // ~8 bars at the host's tempo (4/4), 4 .. 30 s
    const float bpm = getFeatures().bpm.load();
    listener.start (juce::jlimit (4.0, 30.0, 8.0 * 4.0 * 60.0 / (bpm > 1.0f ? (double) bpm : 120.0)));
    startTimerHz (15);
}

void SingItBackProcessor::pumpListener()
{
    if (! listener.pump())
    {
        if (! listener.isListening())
            stopTimer();
        return;
    }
    stopTimer();
    const auto r = listener.result();
    if (! r.valid)
        return; // nothing heard: KEY and SCALE stay
    auto set = [] (juce::RangedAudioParameter& prm, float plain)
    {
        prm.beginChangeGesture();
        prm.setValueNotifyingHost (prm.convertTo0to1 (plain));
        prm.endChangeGesture();
    };
    set (getKeyParameter(), (float) r.key);
    set (getScaleParameter(), r.minor ? 1.0f : 0.0f); // Major / Minor
}

juce::String SingItBackProcessor::migrateChoiceName (const juce::String& id, const juce::String& saved)
{
    struct Pair { const char* from; const char* to; };
    static const Pair scale[] { { "Majeure", "Major" }, { "Mineure", "Minor" }, { "Dorienne", "Dorian" }, { "Mixolydienne", "Mixolydian" },
                                { "Penta majeure", "Penta major" }, { "Penta mineure", "Penta minor" } };
    static const Pair harmony[] { { "Unisson", "Unison" }, { "Tierces", "Thirds" }, { "Quintes", "Fifths" }, { "Quartes", "Fourths" } };
    static const Pair roomSize[] { { "Petite", "Small" }, { "Stade", "Stadium" } };
    static const Pair style[] { { "Stade", "Stadium" }, { "Chorale", "Choir" }, { "Enfants", "Kids" }, { "G\xc3\xa9" "ants", "Giants" } };
    static const Pair response[] { { "Ensemble", "Together" }, { "1/2 mesure", "1/2 bar" }, { "1 mesure", "1 bar" } };
    static const Pair parts[] { { "Unisson", "Unison" }, { "Tierce +", "Third +" }, { "Quarte +", "Fourth +" }, { "Quinte +", "Fifth +" },
                                { "Octave +", "Octave +" }, { "Tierce \xe2\x88\x92", "Third \xe2\x88\x92" },
                                { "Quinte \xe2\x88\x92", "Fifth \xe2\x88\x92" }, { "Octave \xe2\x88\x92", "Octave \xe2\x88\x92" }, { "Muette", "Muted" } };
    auto find = [&saved] (const Pair* table, size_t count) -> juce::String
    {
        for (size_t i = 0; i < count; ++i)
            if (saved == juce::String::fromUTF8 (table[i].from))
                return juce::String::fromUTF8 (table[i].to);
        return saved;
    };
    if (id == "scale") return find (scale, std::size (scale));
    if (id == "harmony") return find (harmony, std::size (harmony));
    if (id == "roomSize") return find (roomSize, std::size (roomSize));
    if (id == "style") return find (style, std::size (style));
    if (id == "response") return find (response, std::size (response));
    if (id.startsWith ("v") && id.endsWith ("Part")) return find (parts, std::size (parts));
    return saved;
}

void SingItBackProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr)
        return;
    for (int i = 0; i < xml->getNumAttributes(); ++i)
    {
        const auto id = xml->getAttributeName (i), value = xml->getAttributeValue (i);
        const auto now = migrateChoiceName (id, value);
        if (now != value)
            xml->setAttribute (id, now);
    }
    juce::MemoryBlock migrated;
    copyXmlToBinary (*xml, migrated);
    OneKnobProcessor::setStateInformation (migrated.getData(), (int) migrated.getSize());
}
} // namespace sib
