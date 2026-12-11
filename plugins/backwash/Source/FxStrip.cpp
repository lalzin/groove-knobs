#include "FxStrip.h"
#include "PillButton.h"
#include "Lang.h"

namespace bw
{
namespace
{
    juce::NormalisableRange<float> unit() { return { 0.0f, 1.0f }; }
    const juce::Colour cream (0xfff3e9d2), coral (0xffff7a59);
} // namespace

FxParams::FxParams (const juce::String& p)
    : pitch ({ p + "Pitch", 1 }, "Pitch", juce::NormalisableRange<float> (-12.0f, 12.0f, 1.0f), 0.0f),
      filter ({ p + "Filter", 1 }, "Filter", juce::NormalisableRange<float> (-1.0f, 1.0f), 0.0f),
      phone ({ p + "Phone", 1 }, "Phone", unit(), 0.0f),
      drive ({ p + "Drive", 1 }, "Drive", unit(), 0.0f),
      lofi ({ p + "Lofi", 1 }, "Lo-fi", unit(), 0.0f),
      echo ({ p + "Echo", 1 }, "Echo", unit(), 0.0f),
      reverb ({ p + "Reverb", 1 }, "Reverb", unit(), 0.0f),
      ramp ({ p + "Ramp", 1 }, "Ramp", unit(), 0.0f),
      echoGrid ({ p + "EchoGrid", 1 }, "Echo grid", juce::StringArray { "1/16", "1/8", "1/8D", "1/4", "1/4D", "1/2" }, 2),
      reverbType ({ p + "RevType", 1 }, "Reverb type", juce::StringArray { "HALL", "ROOM", "PLATE", "SHIMMER", "DARK" }, 0),
      echoType ({ p + "EchoType", 1 }, "Echo type", juce::StringArray { "PING", "MONO", "TAPE" }, 0),
      driveType ({ p + "DriveType", 1 }, "Drive type", juce::StringArray { "WARM", "FUZZ", "TAPE" }, 0),
      onDrop ({ p + "OnDrop", 1 }, "FX after the hit", false)
{
    for (auto* x : parameters())
        x->addListener (&bump);
}

std::vector<juce::RangedAudioParameter*> FxParams::parameters()
{
    return { &pitch, &filter, &phone, &drive, &lofi, &echo, &reverb, &ramp, &echoGrid, &reverbType, &echoType, &driveType, &onDrop };
}

FxControls FxParams::controls()
{
    return { &pitch, &filter, &phone, &drive, &lofi, &echo, &reverb, &ramp, &echoGrid, &reverbType, &echoType, &driveType, &onDrop,
             [this] { reset(); } };
}

namespace
{
    template <typename C>
    studio::FxSettings settingsOf (const C& c) noexcept
    {
    studio::FxSettings f;
    f.pitch = c.pitch->get();
    f.filter = c.filter->get();
    f.phone = c.phone->get();
    f.drive = c.drive->get();
    f.lofi = c.lofi->get();
    f.echo = c.echo->get();
    f.echoGridIndex = c.echoGrid->getIndex();
    f.reverb = c.reverb->get();
    f.ramp = c.ramp->get();
    f.onDrop = c.onDrop->get();
    // (the menu's order: HALL first, the most used)
    const int revTypes[] { studio::FxSettings::hall, studio::FxSettings::room, studio::FxSettings::plate, studio::FxSettings::shimmer,
                           studio::FxSettings::dark };
    f.reverbType = revTypes[juce::jlimit (0, 4, c.reverbType->getIndex())];
    f.echoType = c.echoType->getIndex();
    f.driveType = c.driveType->getIndex();
    return f;
}

    struct Refs
    {
        const juce::AudioParameterFloat *pitch, *filter, *phone, *drive, *lofi, *echo, *reverb, *ramp;
        const juce::AudioParameterChoice *echoGrid, *reverbType, *echoType, *driveType;
        const juce::AudioParameterBool* onDrop;
    };
} // namespace

studio::FxSettings fxSettingsFrom (const FxControls& c) noexcept { return settingsOf (c); }

studio::FxSettings FxParams::settings() const noexcept
{
    // (no std::function here: the audio thread calls this)
    return settingsOf (Refs { &pitch, &filter, &phone, &drive, &lofi, &echo, &reverb, &ramp, &echoGrid, &reverbType, &echoType, &driveType, &onDrop });
}

void FxParams::reset()
{
    for (auto* x : { &pitch, &filter, &phone, &drive, &lofi, &echo, &reverb, &ramp })
        x->setValueNotifyingHost (x->convertTo0to1 (0.0f));
    onDrop.setValueNotifyingHost (0.0f);
}

void FxParams::save (juce::ValueTree& state, const juce::Identifier& tag)
{
    juce::ValueTree t (tag);
    bool any = false;
    for (auto* x : parameters())
    {
        any = any || std::abs (x->getValue() - x->getDefaultValue()) > 1.0e-6f;
        t.setProperty (x->getParameterID(), x->convertFrom0to1 (x->getValue()), nullptr);
    }
    if (any)
        state.appendChild (t, nullptr);
}

void FxParams::load (const juce::ValueTree& state, const juce::Identifier& tag)
{
    const auto t = state.getChildWithName (tag);
    for (auto* x : parameters())
    {
        const float plain = t.isValid() && t.hasProperty (x->getParameterID()) ? (float) t.getProperty (x->getParameterID())
                                                                                 : x->convertFrom0to1 (x->getDefaultValue());
        x->setValueNotifyingHost (x->convertTo0to1 (plain));
    }
}

void FxParams::applyPreset (const juce::var& fx)
{
    for (auto* x : parameters())
    {
        // (the key: the ID from its first capital, the prefix being lower case)
        const auto id = x->getParameterID();
        int k = 0;
        while (k < id.length() && ! juce::CharacterFunctions::isUpperCase (id[k]))
            ++k;
        const auto key = id.substring (k);
        float plain = x->convertFrom0to1 (x->getDefaultValue());
        if (fx.hasProperty (key))
        {
            const auto v = fx.getProperty (key, {});
            if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (x); c != nullptr && v.isString())
                plain = (float) juce::jmax (0, c->choices.indexOf (v.toString()));
            else
                plain = (float) v;
        }
        x->beginChangeGesture();
        x->setValueNotifyingHost (x->convertTo0to1 (plain));
        x->endChangeGesture();
    }
}

//==============================================================================
FxStrip::FxStrip (FxControls c, const gk::Palette& pal, bool isLive) : controls (std::move (c)), palette (pal), live (isLive)
{
    struct Sel
    {
        juce::AudioParameterChoice* p;
        const char* caption;
        const char *fr, *en;
    };
    const Sel sels[] {
        { controls.reverbType, "REVERB", "Type de REVERB : HALL (grande salle), ROOM (petite pi\xc3\xa8""ce), PLATE (brillante et dense), SHIMMER (avec une octave au-dessus), DARK (sombre et lointaine).",
          "REVERB type: HALL (big hall), ROOM (small room), PLATE (bright and dense), SHIMMER (an octave above), DARK (dark and distant)." },
        { controls.echoType, "ECHO", "Type d'ECHO : PING (gauche/droite), MONO (au centre), TAPE (chaque \xc3\xa9""cho plus sombre et un peu sale).",
          "ECHO type: PING (left/right), MONO (centred), TAPE (each repeat darker and a little dirty)." },
        { controls.echoGrid, "ECHO GRID", "ECHO GRID : l'\xc3\xa9""cart entre les \xc3\xa9""chos, au tempo.", "ECHO GRID: the time between echoes, on the tempo." },
        { controls.driveType, "DRIVE", "Type de DRIVE : WARM (doux, lampes), FUZZ (\xc3\xa9""cr\xc3\xaat\xc3\xa9, agressif), TAPE (saturation de bande, aigus adoucis).",
          "DRIVE type: WARM (soft, valve), FUZZ (clipped, aggressive), TAPE (tape saturation, softer highs)." },
    };
    for (const auto& s : sels)
    {
        auto sel = std::make_unique<gk::ChoiceSelector> (*s.p, s.caption, cream, palette);
        addAndMakeVisible (*sel);
        help.emplace_back (sel.get(), tr (s.fr, s.en));
        selectors.push_back (std::move (sel));
    }
    {
        auto b = std::make_unique<PillButton> (live ? "ON HIT" : "ON DROP", cream);
        b->textHeight = 11.0f;
        auto* p = controls.onDrop;
        b->isOn = [p] { return p->get(); };
        b->onClick = [p] { p->setValueNotifyingHost (p->get() ? 0.0f : 1.0f); };
        addAndMakeVisible (*b);
        help.emplace_back (b.get(), live ? tr ("ON HIT : les effets continuent apr\xc3\xa8s le coup (tra\xc3\xaenes d'\xc3\xa9""cho et de reverb). Coup\xc3\xa9 : ils s'arr\xc3\xaatent net sur le coup.",
                                               "ON HIT: the effects ring on after the hit (echo and reverb tails). Off: they stop dead on the hit.")
                                         : tr ("ON DROP : les effets continuent apr\xc3\xa8s le temps fort. Coup\xc3\xa9 : ils s'arr\xc3\xaatent net au drop et le mot retombe propre.",
                                               "ON DROP: the effects go on after the downbeat. Off: they stop dead on the drop and the word lands clean."));
        onDropButton = std::move (b);
    }
    {
        auto b = std::make_unique<PillButton> ("RESET", cream);
        b->textHeight = 10.5f;
        b->onClick = [this] { if (controls.reset) controls.reset(); };
        addAndMakeVisible (*b);
        help.emplace_back (b.get(), tr ("RESET : remet tous les effets \xc3\xa0 z\xc3\xa9ro (les types restent).", "RESET: every effect back to zero (the types stay)."));
        resetButton = std::move (b);
    }
    struct Knob
    {
        juce::RangedAudioParameter* p;
        const char* caption;
        const char *fr, *en;
    };
    const Knob list[] {
        { controls.pitch, "PITCH",
          live ? "PITCH : la hauteur du souffle (\xc2\xb1""12 demi-tons), sans changer son timing." : "PITCH : change la hauteur de la s\xc3\xa9lection (\xc2\xb1""12 demi-tons) sans changer sa dur\xc3\xa9""e, avant le mode.",
          live ? "PITCH: the swell's pitch (\xc2\xb1""12 semitones), its timing kept." : "PITCH: the selection's pitch (\xc2\xb1""12 semitones), its length kept, before the mode." },
        { controls.filter, "FILTER", "FILTER : \xc3\xa0 gauche un passe-bas (plus sombre), \xc3\xa0 droite un passe-haut (plus fin). Au centre : rien.",
          "FILTER: left, a low-pass (darker); right, a high-pass (thinner). Centre: off." },
        { controls.phone, "PHONE", "PHONE : effet t\xc3\xa9l\xc3\xa9phone (mono, m\xc3\xa9""diums seulement, un peu de grain), dos\xc3\xa9 en m\xc3\xa9lange.",
          "PHONE: telephone sound (mono, mids only, a little grit), blended in." },
        { controls.drive, "DRIVE", "DRIVE : saturation, du type choisi au-dessus.", "DRIVE: saturation, of the type chosen above." },
        { controls.lofi, "LO-FI", "LO-FI : moins de bits et d'\xc3\xa9""chantillons, son crade de vieux sampler.", "LO-FI: fewer bits and a lower rate, an old sampler's grit." },
        { controls.echo, "ECHO", "ECHO : quantit\xc3\xa9 d'\xc3\xa9""cho au tempo (plus fort = plus de r\xc3\xa9p\xc3\xa9titions).", "ECHO: echo on the tempo (more = more repeats)." },
        { controls.reverb, "REVERB", "REVERB : quantit\xc3\xa9 de reverb, du type choisi au-dessus.", "REVERB: reverb, of the type chosen above." },
        { controls.ramp, "RAMP",
          live ? "RAMP : le souffle part du silence et monte jusqu'au coup (plus fort = une mont\xc3\xa9""e plus tardive)." : "RAMP : le volume monte depuis le silence jusqu'au temps fort.",
          live ? "RAMP: the swell starts from silence and rises to the hit (more = a later rise)." : "RAMP: the level rises from silence to the downbeat." },
    };
    int k = 0;
    for (const auto& s : list)
    {
        auto knob = std::make_unique<gk::SmallKnob> (*s.p, palette, s.caption, palette.arcColour ((float) k / 7.0f));
        addAndMakeVisible (*knob);
        help.emplace_back (knob.get(), tr (s.fr, s.en));
        knobs.push_back (std::move (knob));
        ++k;
    }
}

FxStrip::~FxStrip() = default;

std::vector<std::pair<juce::Component*, juce::String>> FxStrip::helpTexts() const { return help; }

void FxStrip::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (juce::Colour (0xff2c2c32));
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (juce::Colour (0xff141414).withAlpha (0.8f));
    g.drawRoundedRectangle (r, 10.0f, 1.2f);
    // "FX" on the frame, a coral dot when an effect is on
    g.setFont (gk::GrooveFonts::font (11.0f).withExtraKerningFactor (0.12f));
    g.setColour (cream.withAlpha (0.75f));
    g.drawText ("FX", juce::Rectangle<int> (10, 2, 30, 12), juce::Justification::left);
    if (! isNeutral())
    {
        g.setColour (coral);
        g.fillEllipse (28.0f, 4.0f, 7.0f, 7.0f);
    }
}

void FxStrip::resized()
{
    const int pad = 8, w = getWidth() - 2 * pad, top = 12;
    const int selW = 64, gap = 4;
    for (size_t i = 0; i < selectors.size(); ++i)
        selectors[i]->setBounds (pad + (int) i * (selW + gap), top, selW, 38);
    const int afterSel = pad + 4 * (selW + gap) + 2;
    resetButton->setBounds (pad + w - 46, top + 12, 46, 26);
    onDropButton->setBounds (afterSel, top + 12, resetButton->getX() - 6 - afterSel, 26);
    const int count = (int) knobs.size(), step = w / count, kw = juce::jmin (72, step);
    for (int k = 0; k < count; ++k)
        knobs[(size_t) k]->setBounds (pad + k * step + (step - kw) / 2, top + 46, kw, 76);
}
} // namespace bw
