#include "StudioPanel.h"
#include "../BackwashBounce.h"

namespace bw::studio
{
namespace
{
    const juce::Colour teal (0xff0f7c8c), aqua (0xff4fd1c5), coral (0xffff7a59), cream (0xfff3e9d2);
    const juce::Colour well (0xff26262b), panelFill (0xff3e3e45);

    juce::String fr (const char* utf8) { return juce::String::fromUTF8 (utf8); }
} // namespace

//==============================================================================
/** A rounded button in the suite's font: a toggle (bool parameter), a tab
    (one choice of a parameter), or a plain button. */
class PillButton final : public juce::Component, public juce::SettableTooltipClient
{
public:
    PillButton (juce::String t, juce::Colour c) : text (std::move (t)), colour (c) {}

    std::function<void()> onClick;
    std::function<bool()> isOn;
    juce::String text;
    juce::Colour colour;
    float textHeight = 13.0f;

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1.0f);
        const bool on = isOn && isOn();
        const auto fill = on ? colour : (over ? juce::Colour (0xff55555e) : juce::Colour (0xff4a4a52));
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (r.translated (0.0f, 2.0f), r.getHeight() * 0.5f);
        g.setColour (fill.brighter (down ? 0.2f : 0.0f));
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        g.setColour (juce::Colour (0xff141414));
        g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.5f);
        g.setColour (on ? juce::Colour (0xff141414) : cream.withAlpha (isEnabled() ? 0.95f : 0.35f));
        g.setFont (gk::GrooveFonts::font (textHeight).withExtraKerningFactor (0.06f));
        g.drawText (text, getLocalBounds(), juce::Justification::centred);
    }
    void mouseEnter (const juce::MouseEvent&) override { over = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { over = false; repaint(); }
    void mouseDown (const juce::MouseEvent&) override { down = true; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        down = false;
        repaint();
        if (getLocalBounds().contains (e.getPosition()) && onClick)
            onClick();
    }

private:
    bool over = false, down = false;
};

//==============================================================================
/** The take: bars, words, the selection. Click a word to select it (Shift:
    up to it), drag to select a passage, double-click: the whole take. Drop
    an audio file here to use it as the take. */
class WaveView final : public juce::Component, public juce::FileDragAndDropTarget, public juce::SettableTooltipClient
{
public:
    WaveView (BackwashProcessor& p, StudioPanel& o) : proc (p), owner (o) {}

    void rebuild()
    {
        const auto& t = proc.studio.getTake();
        peaks.clear();
        if (t.isEmpty() || getWidth() <= 0)
            return;
        const int w = getWidth(), n = t.audio.getNumSamples();
        peaks.resize ((size_t) w);
        for (int x = 0; x < w; ++x)
        {
            const int a = (int) ((juce::int64) n * x / w), b = juce::jmax (a + 1, (int) ((juce::int64) n * (x + 1) / w));
            float m = 0.0f;
            for (int ch = 0; ch < 2; ++ch)
                m = juce::jmax (m, t.audio.getMagnitude (ch, a, juce::jmin (b, n) - a));
            peaks[(size_t) x] = m;
        }
        float top = 0.0f;
        for (float v : peaks)
            top = juce::jmax (top, v);
        if (top > 0.0f)
            for (auto& v : peaks)
                v /= top;
    }

    float playPosition = -1.0f; // 0..1 of the take (PLAY of the take itself), -1: none

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        g.setColour (well);
        g.fillRoundedRectangle (r, 8.0f);
        const auto& t = proc.studio.getTake();
        if (t.isEmpty())
        {
            g.setColour (cream.withAlpha (dropping ? 0.9f : 0.55f));
            g.setFont (gk::GrooveFonts::font (14.0f));
            g.drawFittedText (fr (dropping ? "L\xc3\xa2""che le fichier ici" : "GRAB : les derni\xc3\xa8res mesures jou\xc3\xa9""es\nou glisse un fichier audio ici"),
                              getLocalBounds().reduced (16), juce::Justification::centred, 3);
            drawFrame (g, r);
            return;
        }
        const int n = t.audio.getNumSamples();
        auto xOf = [&] (int s) { return (float) s / (float) n * r.getWidth(); };
        // the selection
        const auto sel = proc.studio.getSelection();
        g.setColour (coral.withAlpha (0.22f));
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (xOf (sel.start), 0.0f, xOf (sel.end), r.getHeight()));
        // beats and bars
        const double beat = t.samplesPerBeat();
        const int beats = (int) std::floor (n / beat + 1.0e-6);
        for (int b = 1; b < beats; ++b)
        {
            const bool bar = std::fmod ((double) b, t.beatsPerBar) < 1.0e-6;
            g.setColour (cream.withAlpha (bar ? 0.35f : 0.1f));
            g.drawVerticalLine (juce::roundToInt (xOf ((int) std::llround (b * beat))), bar ? 0.0f : r.getHeight() * 0.85f, r.getHeight());
        }
        // the words: a band under the waveform
        for (const auto& w : proc.studio.getWords())
        {
            const bool chosen = w.start >= sel.start && w.end <= sel.end;
            g.setColour ((chosen ? coral : aqua).withAlpha (chosen ? 0.9f : 0.45f));
            g.fillRoundedRectangle (juce::Rectangle<float>::leftTopRightBottom (xOf (w.start), r.getHeight() - 9.0f, juce::jmax (xOf (w.start) + 3.0f, xOf (w.end)), r.getHeight() - 4.0f), 2.0f);
        }
        // the waveform
        const float mid = (r.getHeight() - 10.0f) * 0.5f, amp = mid - 6.0f;
        for (int x = 0; x < (int) peaks.size(); ++x)
        {
            const int s = (int) ((juce::int64) n * x / juce::jmax (1, (int) peaks.size()));
            const bool in = s >= sel.start && s < sel.end;
            g.setColour (in ? cream : aqua.withAlpha (0.8f));
            const float h = juce::jmax (0.5f, peaks[(size_t) x] * amp);
            g.fillRect ((float) x, mid - h, 1.0f, 2.0f * h);
        }
        if (playPosition >= 0.0f)
        {
            g.setColour (juce::Colours::white);
            g.drawVerticalLine (juce::roundToInt (playPosition * r.getWidth()), 0.0f, r.getHeight());
        }
        // bar numbers
        g.setFont (gk::GrooveFonts::font (9.5f));
        g.setColour (cream.withAlpha (0.5f));
        for (int b = 0; b < t.bars; ++b)
            g.drawText (juce::String (b + 1), juce::Rectangle<float> (xOf ((int) std::llround (b * t.samplesPerBar())) + 3.0f, 2.0f, 20.0f, 11.0f), juce::Justification::left);
        drawFrame (g, r);
    }

    void resized() override { rebuild(); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (proc.studio.getTake().isEmpty())
            return;
        downSample = sampleAt (e.x);
        moved = false;
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (proc.studio.getTake().isEmpty() || e.getDistanceFromDragStart() < 4)
            return;
        moved = true;
        const int s = sampleAt (e.x);
        proc.studio.setSelection ({ juce::jmin (downSample, s), juce::jmax (downSample, s) });
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (proc.studio.getTake().isEmpty() || moved)
            return;
        const int s = sampleAt (e.x);
        // the word clicked (or the nearest one)
        const auto& words = proc.studio.getWords();
        if (words.empty())
            return;
        const Span* best = nullptr;
        int bestDist = std::numeric_limits<int>::max();
        for (const auto& w : words)
        {
            const int d = s < w.start ? w.start - s : (s >= w.end ? s - w.end : 0);
            if (d < bestDist)
            {
                bestDist = d;
                best = &w;
            }
        }
        if (e.mods.isShiftDown())
        {
            const auto cur = proc.studio.getSelection();
            proc.studio.setSelection ({ juce::jmin (cur.start, best->start), juce::jmax (cur.end, best->end) });
        }
        else
            proc.studio.setSelection (*best);
    }
    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        if (! proc.studio.getTake().isEmpty())
            proc.studio.setSelection ({ 0, proc.studio.getTake().audio.getNumSamples() });
    }

    bool isInterestedInFileDrag (const juce::StringArray& files) override
    {
        return files.size() == 1 && juce::File (files[0]).hasFileExtension ("wav;aif;aiff;flac;ogg;mp3");
    }
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dropping = false; repaint(); }
    void filesDropped (const juce::StringArray& files, int, int) override
    {
        dropping = false;
        const double bpm = (double) proc.getFeatures().bpm.load();
        const auto err = proc.studio.loadFile (juce::File (files[0]), proc.getSampleRate() > 0.0 ? proc.getSampleRate() : 48000.0,
                                               bpm > 1.0 ? bpm : 120.0, proc.getBackwashDsp().getBeatsPerBar());
        owner.setStatus (err.isEmpty() ? fr ("Fichier charg\xc3\xa9 : ") + juce::File (files[0]).getFileName() : err, err.isNotEmpty());
        repaint();
    }

private:
    int sampleAt (int x) const
    {
        return juce::jlimit (0, proc.studio.getTake().audio.getNumSamples(),
                             (int) ((juce::int64) proc.studio.getTake().audio.getNumSamples() * x / juce::jmax (1, getWidth())));
    }
    void drawFrame (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (dropping ? aqua : juce::Colour (0xff141414));
        g.drawRoundedRectangle (r.reduced (0.75f), 8.0f, dropping ? 2.5f : 1.5f);
    }

    BackwashProcessor& proc;
    StudioPanel& owner;
    std::vector<float> peaks;
    int downSample = 0;
    bool moved = false, dropping = false;
};

//==============================================================================
/** The WAV the settings make: its bars, the downbeat (DROP), the waveform. */
class ResultView final : public juce::Component
{
public:
    explicit ResultView (StudioPanel& o) : owner (o) { setInterceptsMouseClicks (false, false); }

    void update()
    {
        peaks.clear();
        const auto* r = owner.getShownRender();
        if (r == nullptr || r->audio.getNumSamples() == 0 || getWidth() <= 0)
        {
            repaint();
            return;
        }
        const int w = getWidth(), n = r->audio.getNumSamples();
        peaks.resize ((size_t) w);
        float top = 1.0e-6f;
        for (int x = 0; x < w; ++x)
        {
            const int a = (int) ((juce::int64) n * x / w), b = juce::jmax (a + 1, (int) ((juce::int64) n * (x + 1) / w));
            float m = 0.0f;
            for (int ch = 0; ch < r->audio.getNumChannels(); ++ch)
                m = juce::jmax (m, r->audio.getMagnitude (ch, a, juce::jmin (b, n) - a));
            peaks[(size_t) x] = m;
            top = juce::jmax (top, m);
        }
        for (auto& v : peaks)
            v /= top;
        repaint();
    }
    void resized() override { update(); }
    float progress = -1.0f;

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        g.setColour (well);
        g.fillRoundedRectangle (r, 6.0f);
        const auto* render = owner.getShownRender();
        if (render == nullptr || peaks.empty())
        {
            g.setColour (cream.withAlpha (0.3f));
            g.setFont (gk::GrooveFonts::font (11.0f));
            g.drawText (fr ("le WAV appara\xc3\xae""tra ici"), getLocalBounds(), juce::Justification::centred);
            return;
        }
        const float n = (float) render->audio.getNumSamples();
        const bool hasDrop = render->downbeat > 0; // (THROW has none)
        const float drop = hasDrop ? (float) render->downbeat / n * r.getWidth() : -1.0f;
        if (hasDrop)
        {
            g.setColour (coral.withAlpha (0.12f));
            g.fillRect (juce::Rectangle<float>::leftTopRightBottom (drop, 0.0f, r.getRight(), r.getHeight()));
        }
        const float mid = r.getHeight() * 0.5f, amp = mid - 3.0f;
        for (int x = 0; x < (int) peaks.size(); ++x)
        {
            g.setColour ((float) x < drop ? aqua : cream);
            const float h = juce::jmax (0.5f, peaks[(size_t) x] * amp);
            g.fillRect ((float) x, mid - h, 1.0f, 2.0f * h);
        }
        for (int b = 1; b < render->bars; ++b)
        {
            g.setColour (cream.withAlpha (0.3f));
            g.drawVerticalLine (juce::roundToInt ((float) b / (float) render->bars * r.getWidth()), 0.0f, r.getHeight());
        }
        g.setFont (gk::GrooveFonts::font (10.0f));
        g.setColour (coral);
        if (hasDrop)
            g.fillRect (drop - 1.0f, 0.0f, 2.0f, r.getHeight());
        if (hasDrop)
            g.drawText ("DROP", juce::Rectangle<float> (drop - 44.0f, 1.0f, 40.0f, 11.0f), juce::Justification::right);
        g.setColour (cream.withAlpha (0.55f));
        g.drawText (juce::String (render->bars) + (render->bars > 1 ? " BARS" : " BAR"), r.reduced (5.0f, 1.0f).toNearestInt(), juce::Justification::bottomRight);
        if (progress >= 0.0f)
        {
            g.setColour (juce::Colours::white);
            g.drawVerticalLine (juce::roundToInt (progress * r.getWidth()), 0.0f, r.getHeight());
        }
        g.setColour (juce::Colour (0xff141414));
        g.drawRoundedRectangle (r.reduced (0.75f), 6.0f, 1.5f);
    }

private:
    StudioPanel& owner;
    std::vector<float> peaks;
};

//==============================================================================
StudioPanel::StudioPanel (BackwashProcessor& p, const gk::Palette& pal)
    : proc (p), palette (pal), folder (bounce::defaultFolder())
{
    auto& s = proc.studio;
    wave = std::make_unique<WaveView> (p, *this);
    addAndMakeVisible (*wave);
    wave->setTooltip (fr ("Clic : un mot. Maj+clic : jusqu'\xc3\xa0 ce mot. Glisser : un passage. Double-clic : tout. D\xc3\xa9pose un fichier audio pour l'utiliser."));

    grabBars = std::make_unique<gk::ChoiceSelector> (s.grabBars, "CAPTURE", aqua, palette);
    addAndMakeVisible (*grabBars);
    grabButton = std::make_unique<PillButton> ("GRAB", coral);
    grabButton->isOn = [] { return true; };
    grabButton->onClick = [this] { grab(); };
    grabButton->setTooltip (fr ("Prend les derni\xc3\xa8res mesures jou\xc3\xa9""es (jusqu'\xc3\xa0 la derni\xc3\xa8re barre de mesure)"));
    addAndMakeVisible (*grabButton);

    // the pages: one per mode, and FX
    const char* tabNames[] { "RISER", "STUTTER", "THROW", "CHAIN", "FX" };
    const juce::Colour tabColours[] { aqua, coral, juce::Colour (0xffb79cff), juce::Colour (0xffffd166), cream };
    const char* tabTips[] {
        "RISER : une reverb invers\xc3\xa9""e de la s\xc3\xa9lection qui monte jusqu'au temps fort",
        "STUTTER : la s\xc3\xa9lection r\xc3\xa9p\xc3\xa9t\xc3\xa9""e sur la grille jusqu'au temps fort",
        "THROW : la s\xc3\xa9lection \xc3\xa0 sa place dans la mesure, puis ses \xc3\xa9""chos ou une reverb fig\xc3\xa9""e (fin de phrase)",
        "CHAIN : le riser, puis le stutter, puis le mot, en un seul WAV (r\xc3\xa9glages des onglets RISER et STUTTER)",
        "FX : appliqu\xc3\xa9s au WAV, quel que soit le mode"
    };
    const int tabX[] { 0, 89, 190, 279, 368 }, tabW[] { 84, 96, 84, 84, 56 };
    for (int t = 0; t < numPages; ++t)
    {
        auto& b = tabs[(size_t) t];
        b = std::make_unique<PillButton> (tabNames[t], tabColours[t]);
        b->textHeight = t == fxPage ? 15.0f : 14.0f;
        b->isOn = [this, t] { return page == t; };
        b->onClick = [this, &s, t]
        {
            page = t;
            if (t != fxPage)
                s.mode.setValueNotifyingHost (s.mode.convertTo0to1 ((float) t));
            showMode();
            repaint();
        };
        b->setTooltip (fr (tabTips[t]));
        b->setBounds (tabX[t], 188, tabW[t], 30);
        addAndMakeVisible (*b);
    }
    page = s.mode.getIndex();

    auto own = [this] (int pg, std::unique_ptr<juce::Component> c, juce::Rectangle<int> bounds) -> juce::Component&
    {
        c->setBounds (bounds);
        addChildComponent (*c);
        pages[(size_t) pg].push_back (c.get());
        owned.push_back (std::move (c));
        return *owned.back();
    };
    auto selector = [&] (int pg, juce::AudioParameterChoice& param, const char* caption, juce::Colour c, int x)
    {
        own (pg, std::make_unique<gk::ChoiceSelector> (param, caption, c, palette), { x, 230, 78, 38 });
    };
    auto toggle = [&] (int pg, const char* name, juce::AudioParameterBool& param, juce::Colour c, const char* tip, int x, int w)
    {
        auto b = std::make_unique<PillButton> (name, c);
        b->isOn = [&param] { return param.get(); };
        b->onClick = [&param] { param.setValueNotifyingHost (param.get() ? 0.0f : 1.0f); };
        b->setTooltip (fr (tip));
        own (pg, std::move (b), { x, 242, w, 26 });
    };
    // the knobs of a page: evenly over the width
    auto knobs = [&] (int pg, std::initializer_list<std::pair<juce::RangedAudioParameter*, const char*>> list)
    {
        const int count = (int) list.size(), step = width / count, w = juce::jmin (72, step);
        int k = 0;
        for (const auto& [param, caption] : list)
        {
            const float along = count > 1 ? (float) k / (float) (count - 1) : 0.5f;
            own (pg, std::make_unique<gk::SmallKnob> (*param, palette, caption, palette.arcColour (along)),
                 { k * step + (step - w) / 2, 282, w, 76 });
            ++k;
        }
    };

    // RISER
    selector (riserPage, s.riserLength, "LENGTH", aqua, 0);
    toggle (riserPage, "LAND", s.riserLand, aqua, "LAND : la s\xc3\xa9lection joue sur le temps fort, apr\xc3\xa8s la mont\xc3\xa9""e", 90, 70);
    knobs (riserPage, { { &s.riserCurve, "CURVE" }, { &s.riserTone, "TONE" }, { &s.riserRewind, "REWIND" }, { &s.riserChop, "CHOP" }, { &s.riserWidth, "WIDTH" } });
    // STUTTER
    selector (stutterPage, s.stutterRepeats, "REPEATS", coral, 0);
    selector (stutterPage, s.stutterDivision, "GRID", coral, 86);
    toggle (stutterPage, "REVERSE", s.stutterReverse, coral, "REVERSE : une r\xc3\xa9p\xc3\xa9tition sur deux \xc3\xa0 l'envers", 172, 82);
    toggle (stutterPage, "LAND", s.stutterLand, coral, "LAND : la s\xc3\xa9lection enti\xc3\xa8re joue sur le temps fort", 258, 64);
    knobs (stutterPage, { { &s.stutterAccel, "ACCEL" }, { &s.stutterPitch, "PITCH" }, { &s.stutterGate, "GATE" }, { &s.stutterFilter, "FILTER" }, { &s.stutterFade, "FADE IN" } });
    // THROW
    const juce::Colour violet (0xffb79cff), gold (0xffffd166);
    selector (throwPage, s.throwType, "TYPE", violet, 0);
    selector (throwPage, s.throwLength, "TAIL", violet, 86);
    selector (throwPage, s.throwGrid, "GRID", violet, 172);
    toggle (throwPage, "DRY", s.throwDry, violet, "DRY : la s\xc3\xa9lection est dans le WAV (sinon : seulement ses \xc3\xa9""chos)", 258, 64);
    knobs (throwPage, { { &s.throwFeedback, "FEEDBACK" }, { &s.throwTone, "TONE" }, { &s.throwDrift, "DRIFT" }, { &s.throwWidth, "WIDTH" }, { &s.throwMix, "MIX" } });
    // CHAIN (the same settings as RISER and STUTTER, the main ones here)
    selector (chainPage, s.riserLength, "RISER", gold, 0);
    selector (chainPage, s.stutterRepeats, "REPEATS", gold, 86);
    selector (chainPage, s.stutterDivision, "GRID", gold, 172);
    toggle (chainPage, "LAND", s.stutterLand, gold, "LAND : la s\xc3\xa9lection joue sur le temps fort, apr\xc3\xa8s les r\xc3\xa9p\xc3\xa9titions", 258, 64);
    knobs (chainPage, { { &s.riserCurve, "CURVE" }, { &s.riserRewind, "REWIND" }, { &s.riserChop, "CHOP" }, { &s.stutterAccel, "ACCEL" }, { &s.stutterPitch, "PITCH" }, { &s.stutterGate, "GATE" } });
    // FX
    selector (fxPage, s.fxEchoGrid, "ECHO GRID", cream, 0);
    toggle (fxPage, "FX ON DROP", s.fxOnDrop, cream, "FX ON DROP : les effets continuent apr\xc3\xa8s le temps fort (sinon ils s'arr\xc3\xaatent net au drop)", 90, 108);
    {
        auto b = std::make_unique<PillButton> ("RESET FX", cream);
        b->onClick = [&s] { s.resetFx(); };
        b->setTooltip (fr ("Remet tous les effets \xc3\xa0 z\xc3\xa9ro"));
        own (fxPage, std::move (b), { width - 94, 242, 94, 26 });
    }
    knobs (fxPage, { { &s.fxPitch, "PITCH" }, { &s.fxFilter, "FILTER" }, { &s.fxPhone, "PHONE" }, { &s.fxDrive, "DRIVE" }, { &s.fxLofi, "LO-FI" },
                     { &s.fxEcho, "ECHO" }, { &s.fxReverb, "REVERB" }, { &s.fxRamp, "RAMP" } });

    // PRESETS of the mode shown
    presetsButton = std::make_unique<PillButton> (fr ("PRESETS \xe2\x96\xbe"), cream);
    presetsButton->onClick = [this] { showPresets(); };
    presetsButton->setTooltip (fr ("Des r\xc3\xa9glages tout faits pour ce mode (ils remettent aussi les FX)"));
    presetsButton->setBounds (width - 94, 242, 94, 26);
    addChildComponent (*presetsButton);

    result = std::make_unique<ResultView> (*this);
    addAndMakeVisible (*result);

    playButton = std::make_unique<PillButton> ("PLAY", aqua);
    playButton->textHeight = 16.0f;
    playButton->isOn = [this] { return proc.getBackwashDsp().preview.isPlaying(); };
    playButton->onClick = [this] { play(); };
    playButton->setTooltip (fr ("\xc3\x89""coute le rendu (par-dessus la piste). Encore : stop"));
    addAndMakeVisible (*playButton);

    showMode();
    startTimerHz (30);
}

StudioPanel::~StudioPanel()
{
    pool.removeAllJobs (true, 10000);
}

void StudioPanel::resized()
{
    grabBars->setBounds (262, 0, 78, 38);
    grabButton->setBounds (350, 12, 74, 26);
    wave->setBounds (0, 46, width, 132);
    result->setBounds (0, 364, width, 42);
    playButton->setBounds (0, 412, 92, 36);
}

void StudioPanel::showMode()
{
    if (page != fxPage)
        page = proc.studio.mode.getIndex();
    for (int p = 0; p < numPages; ++p)
        for (auto* c : pages[(size_t) p])
            c->setVisible (p == page);
    presetsButton->setVisible (page != fxPage);
}

void StudioPanel::showPresets()
{
    juce::PopupMenu m;
    const int mode = proc.studio.mode.getIndex();
    const auto& all = StudioState::presets();
    for (size_t i = 0; i < all.size(); ++i)
        if (all[i].mode == mode)
            m.addItem (all[i].name, [this, i] { proc.studio.applyPreset (StudioState::presets()[i]); });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (presetsButton.get()));
}

void StudioPanel::paint (juce::Graphics& g)
{
    g.setColour (cream);
    g.setFont (gk::GrooveFonts::font (22.0f).withExtraKerningFactor (0.08f));
    g.setFont (gk::GrooveFonts::font (18.0f).withExtraKerningFactor (0.08f));
    g.drawText ("STUDIO", juce::Rectangle<int> (0, 12, 84, 24), juce::Justification::left);
    const auto& t = proc.studio.getTake();
    g.setFont (gk::GrooveFonts::font (11.0f));
    g.setColour (cream.withAlpha (0.6f));
    if (! t.isEmpty())
    {
        const auto bpm = std::abs (t.bpm - std::round (t.bpm)) < 0.005 ? juce::String (juce::roundToInt (t.bpm)) : juce::String (t.bpm, 1);
        g.drawFittedText (t.source + juce::String (" - ") + juce::String (t.bars) + (t.bars > 1 ? " BARS" : " BAR") + juce::String (" - ") + bpm + " BPM",
                          juce::Rectangle<int> (86, 17, 170, 16), juce::Justification::left, 1);
    }

    // the WAV handle
    const auto r = dragArea().toFloat();
    const bool ready = ! t.isEmpty();
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (r.translated (0.0f, 2.0f), 10.0f);
    g.setColour (ready ? (overDrag || dragging ? coral.brighter (0.15f) : coral) : juce::Colour (0xff4a4a52));
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (juce::Colour (0xff141414));
    g.drawRoundedRectangle (r.reduced (0.75f), 10.0f, 1.5f);
    // grip dots
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 2; ++j)
            g.fillEllipse (r.getX() + 12.0f + (float) j * 6.0f, r.getCentreY() - 8.0f + (float) i * 7.0f, 3.0f, 3.0f);
    g.setColour (ready ? juce::Colour (0xff141414) : cream.withAlpha (0.35f));
    g.setFont (gk::GrooveFonts::font (16.0f).withExtraKerningFactor (0.05f));
    g.drawText (fr ("DRAG WAV \xe2\x86\x92 DAW"), r.withTrimmedLeft (26.0f).toNearestInt(), juce::Justification::centred);

    // status (or the last file)
    g.setFont (gk::GrooveFonts::font (11.0f));
    const auto shownText = statusTicks > 0 ? status : lastFileName;
    g.setColour (statusTicks > 0 && statusWarning ? coral : cream.withAlpha (0.65f));
    g.drawFittedText (shownText, juce::Rectangle<int> (312, 408, width - 312, 44), juce::Justification::centredLeft, 3);

}

void StudioPanel::paintOverChildren (juce::Graphics& g)
{
    // a dot on FX when an effect is on
    if (! proc.studio.fxSettings().isNeutral())
    {
        const auto r = juce::Rectangle<float> (9.0f, 9.0f).withCentre ({ (float) tabs[fxPage]->getRight() - 8.0f, (float) tabs[fxPage]->getY() + 6.0f });
        g.setColour (coral);
        g.fillEllipse (r);
        g.setColour (juce::Colour (0xff141414));
        g.drawEllipse (r, 1.2f);
    }
}

void StudioPanel::setStatus (const juce::String& text, bool warning)
{
    status = text;
    statusWarning = warning;
    statusTicks = 30 * 5;
    repaint();
}

void StudioPanel::refresh()
{
    timerCallback();
}

void StudioPanel::timerCallback()
{
    proc.getBackwashDsp().preview.collectGarbage();
    if (proc.studio.getVersion() != shownVersion)
    {
        shownVersion = proc.studio.getVersion();
        showMode();
        wave->rebuild();
        wave->repaint();
        repaint();
        startRender();
    }
    const auto& pv = proc.getBackwashDsp().preview;
    const float pr = pv.isPlaying() ? pv.progress() : -1.0f;
    if (std::abs (pr - result->progress) > 0.002f)
    {
        result->progress = pr;
        result->repaint();
    }
    if (statusTicks > 0 && --statusTicks == 0)
        repaint();
    playButton->repaint();
}

void StudioPanel::startRender()
{
    const int v = proc.studio.getVersion();
    if (v == pendingVersion)
        return;
    pendingVersion = v;
    if (proc.studio.getTake().isEmpty())
    {
        shown.reset();
        shownRenderVersion = v;
        result->update();
        return;
    }
    // (an older job still waiting is dropped: only the latest settings matter)
    pool.removeAllJobs (false, 0);
    auto job = std::make_shared<StudioState::Job> (proc.studio.makeJob());
    pool.addJob ([job, v, safe = juce::Component::SafePointer<StudioPanel> (this)]
                 {
                     auto r = std::make_shared<const Render> (job->run());
                     juce::MessageManager::callAsync ([safe, r, v]
                                                      {
                                                          if (safe == nullptr || v < safe->shownRenderVersion)
                                                              return;
                                                          safe->shown = r;
                                                          safe->shownRenderVersion = v;
                                                          safe->result->update();
                                                      });
                 });
}

void StudioPanel::waitForRender()
{
    pendingVersion = proc.studio.getVersion();
    currentRender(); // (here, on this thread)
}

std::shared_ptr<const Render> StudioPanel::currentRender()
{
    if (shown != nullptr && shownRenderVersion == proc.studio.getVersion())
        return shown;
    auto r = std::make_shared<const Render> (proc.studio.render());
    shown = r;
    shownRenderVersion = proc.studio.getVersion();
    result->update();
    return r;
}

float StudioPanel::previewInhale() const
{
    const auto& pv = proc.getBackwashDsp().preview;
    if (! pv.isPlaying() || shown == nullptr || shown->audio.getNumSamples() == 0)
        return -1.0f;
    const double pos = (double) pv.progress() * (double) shown->audio.getNumSamples();
    const double D = shown->downbeat, release = 0.6 * shown->sampleRate;
    if (D > 0.0 && pos < D)
        return (float) std::pow (pos / D, 1.5);
    return (float) juce::jmax (0.0, 1.0 - (pos - D) / release); // (THROW: a breath out from the start)
}

void StudioPanel::grab()
{
    const auto err = proc.grabTake();
    if (err.isNotEmpty())
        setStatus (err, true);
    else
        setStatus (fr ("Captur\xc3\xa9 : clique un mot (ou glisse sur un passage)"));
}

void StudioPanel::play()
{
    auto& pv = proc.getBackwashDsp().preview;
    if (pv.isPlaying())
    {
        pv.stop();
        return;
    }
    if (proc.studio.getTake().isEmpty())
    {
        setStatus (fr ("Rien \xc3\xa0 jouer : GRAB d'abord"), true);
        return;
    }
    const auto r = currentRender();
    if (r->audio.getNumSamples() == 0)
        return;
    pv.play (r->audio);
}

juce::File StudioPanel::exportWav()
{
    const auto rp = currentRender();
    const auto& r = *rp;
    if (r.audio.getNumSamples() == 0)
    {
        setStatus (fr ("Rien \xc3\xa0 exporter : GRAB d'abord"), true);
        return {};
    }
    const auto f = nextFile (folder, r);
    if (! writeWav (r, f))
    {
        setStatus (fr ("\xc3\x89""criture impossible dans ") + folder.getFullPathName(), true);
        return {};
    }
    lastFileName = f.getFileName() + "\n" + fr ("le drop tombe \xc3\xa0 la mesure ") + juce::String (r.downbeat > 0 ? juce::roundToInt (r.downbeat / (r.sampleRate * 60.0 / r.bpm * proc.studio.getTake().beatsPerBar)) + 1 : 1);
    repaint();
    return f;
}

void StudioPanel::mouseMove (const juce::MouseEvent& e)
{
    const bool o = dragArea().contains (e.getPosition());
    if (o != overDrag)
    {
        overDrag = o;
        setMouseCursor (o ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void StudioPanel::mouseDown (const juce::MouseEvent& e)
{
    if (dragArea().contains (e.getPosition()) && e.mods.isPopupMenu())
    {
        juce::PopupMenu m;
        m.addItem (fr ("Ouvrir le dossier des WAV"), [this] { folder.createDirectory(); folder.revealToUser(); });
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this));
    }
}

void StudioPanel::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.mods.isPopupMenu() || ! dragArea().contains (e.getMouseDownPosition()) || e.getDistanceFromDragStart() < 8)
        return;
    dragging = true;
    const auto file = exportWav();
    if (! file.existsAsFile())
    {
        dragging = false;
        repaint();
        return;
    }
    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this,
                                                                 [safe = juce::Component::SafePointer<StudioPanel> (this)]
                                                                 {
                                                                     if (safe != nullptr)
                                                                     {
                                                                         safe->dragging = false;
                                                                         safe->repaint();
                                                                     }
                                                                 });
}
} // namespace bw::studio
