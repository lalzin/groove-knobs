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
/** The guide ("?"): every function of Backwash, over the studio. */
class GuideOverlay final : public juce::Component
{
public:
    GuideOverlay()
    {
        addAndMakeVisible (viewport);
        viewport.setViewedComponent (&content, false);
        viewport.setScrollBarsShown (true, false);
        viewport.setScrollBarThickness (8);
        closeButton.onClick = [this] { setVisible (false); };
        closeButton.isOn = [] { return true; };
        addAndMakeVisible (closeButton);
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (juce::Colour (0xff232327));
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 10.0f);
        g.setColour (juce::Colour (0xff141414));
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.75f), 10.0f, 1.5f);
        g.setColour (cream);
        g.setFont (gk::GrooveFonts::font (20.0f).withExtraKerningFactor (0.06f));
        g.drawText ("GUIDE", juce::Rectangle<int> (16, 8, 200, 30), juce::Justification::left);
    }

    void resized() override
    {
        closeButton.setBounds (getWidth() - 62, 10, 50, 26);
        viewport.setBounds (getLocalBounds().withTrimmedTop (44).reduced (12, 8));
        content.layout (viewport.getWidth() - 12);
    }

private:
    struct Content final : public juce::Component
    {
        std::vector<std::pair<juce::TextLayout, juce::TextLayout>> blocks;

        void layout (int w)
        {
    static const std::pair<const char*, const char*> guideSections[] {
        { "BACKWASH EN DEUX MOTS",
          "Page EFFECT, l'effet en direct : chaque coup (caisse claire, voix...) est pr\xc3\xa9""c\xc3\xa9""d\xc3\xa9 d'une reverb invers\xc3\xa9""e qui l'aspire, r\xc3\xa9gl\xc3\xa9""e par le gros knob (de CALM \xc3\xa0 TSUNAMI).\nPage STUDIO : tu captures une phrase, tu choisis un mot, et Backwash en fabrique un WAV (riser, stutter, \xc3\xa9""cho, swell...) cal\xc3\xa9 sur les mesures, \xc3\xa0 glisser dans ton DAW." },
        { "LA PAGE EFFECT",
          "Le knob : la quantit\xc3\xa9 de swell. Les presets (en bas) changent le caract\xc3\xa8re.\nLIVE : z\xc3\xa9ro latence, le swell vient de la mesure pr\xc3\xa9""c\xc3\xa9""dente (id\xc3\xa9""al sur une boucle). Coup\xc3\xa9 : 2 s de latence compens\xc3\xa9""e par le DAW, le swell est exact sur tout.\nLOCK : fige la m\xc3\xa9moire de LIVE (le swell ne change plus m\xc3\xaame si la piste change).\nSWELL : la longueur du swell. HITS : sur quels coups il arrive (tous, chaque temps, le 1, le 2 et le 4...).\nLONG : souffle plus long. SHIMMER : une octave au-dessus dans la reverb." },
        { "LE STUDIO EN 5 \xc3\x89TAPES",
          "1. Lance la lecture dans ton DAW.\n2. CAPTURE : choisis 1, 2, 4 ou 8 mesures, puis GRAB. Backwash garde les derni\xc3\xa8res mesures enti\xc3\xa8res jou\xc3\xa9""es. Tu peux aussi d\xc3\xa9poser un fichier audio sur la forme d'onde.\n3. Choisis : clic sur un mot (les mots sont trouv\xc3\xa9s tout seuls), Maj+clic pour aller jusqu'\xc3\xa0 un autre, glisser pour un passage, double-clic pour tout.\n4. Choisis un mode (RISER, STUTTER, THROW, SWELL), r\xc3\xa8gle-le, ajoute des FX. La bande sous les knobs montre le WAV : ses mesures et le trait DROP.\n5. PLAY pour \xc3\xa9""couter, puis attrape DRAG WAV et l\xc3\xa2""che-le dans une piste audio. Clic droit sur DRAG WAV : ouvrir le dossier (Musique/Backwash)." },
        { "O\xc3\x99 POSER LE WAV",
          "Le fichier commence toujours sur une barre de mesure. Pose-le sur une barre de mesure dans le DAW.\nRISER, STUTTER : le trait DROP est le temps fort. Si l'aper\xc3\xa7u montre 1 mesure avant DROP, pose le WAV 1 mesure avant ton drop.\nTHROW : pose le WAV sur la mesure o\xc3\xb9 \xc3\xa9tait le mot : il retombe \xc3\xa0 sa place, et ses \xc3\xa9""chos continuent apr\xc3\xa8s." },
        { "RISER",
          "La s\xc3\xa9lection, invers\xc3\xa9""e dans une reverb, monte jusqu'au drop.\nLENGTH : de 1 temps \xc3\xa0 8 mesures. CURVE : mont\xc3\xa9""e douce ou tout au dernier moment. TONE : le filtre s'ouvre. REWIND : la hauteur monte comme une bande rembobin\xc3\xa9""e. CHOP : hach\xc3\xa9 sur la grille, de plus en plus vite. WIDTH : largeur st\xc3\xa9r\xc3\xa9o. LAND : le mot rejoue sur le drop." },
        { "STUTTER",
          "La s\xc3\xa9lection r\xc3\xa9p\xc3\xa9t\xc3\xa9""e sur la grille jusqu'au drop.\nREPEATS : 1 \xc3\xa0 16. GRID : 1/4 \xc3\xa0 1/32, triolets. ACCEL : \xc3\xa7""a acc\xc3\xa9l\xc3\xa8re. PITCH : demi-tons par r\xc3\xa9p\xc3\xa9tition. GATE : hach\xc3\xa9 sec ou encha\xc3\xaen\xc3\xa9. FILTER : de plus en plus fin. FADE IN : le volume monte. REVERSE : une sur deux \xc3\xa0 l'envers. LAND : le mot entier sur le drop." },
        { "THROW",
          "Pour les fins de phrase : le mot reste \xc3\xa0 sa place, puis part en \xc3\xa9""chos (ECHO) ou dans une reverb fig\xc3\xa9""e (FREEZE).\nTAIL : 1 \xc3\xa0 8 mesures de tra\xc3\xaene. GRID : l'\xc3\xa9""cart des \xc3\xa9""chos. FEEDBACK : la dur\xc3\xa9""e. TONE : de plus en plus sombre. DRIFT : la bande qui ralentit. WIDTH : ping-pong. MIX : niveau de la tra\xc3\xaene." },
        { "SWELL",
          "L'effet de la page EFFECT appliqu\xc3\xa9 \xc3\xa0 ta s\xc3\xa9lection : la reverb invers\xc3\xa9""e qui monte jusqu'au mot, rendue en WAV. PRESET, SWELL, LONG, SHIMMER et AMOUNT sont les m\xc3\xaames r\xc3\xa9glages que sur la page EFFECT (les changer ici les change l\xc3\xa0-bas).\nLe WAV commence une ou plusieurs mesures avant la mesure du mot : pose-le pour que le trait DROP tombe sur la barre de la mesure o\xc3\xb9 \xc3\xa9tait le mot." },
        { "EXPORT : ALL OU FX ONLY",
          "ALL : le WAV contient l'effet et ton son d'origine (le mot qui retombe sur le drop, le mot du THROW).\nFX ONLY : seulement l'effet, sans le son d'origine. Le fichier a exactement la m\xc3\xaame longueur et la m\xc3\xaame place : pose-le sous ta piste d'origine, \xc3\xa0 la m\xc3\xaame barre de mesure." },
        { "FX",
          "Appliqu\xc3\xa9s au WAV, quel que soit le mode. PITCH change la hauteur de la s\xc3\xa9lection sans changer sa dur\xc3\xa9""e. FILTER : sombre \xc3\xa0 gauche, fin \xc3\xa0 droite. PHONE : effet t\xc3\xa9l\xc3\xa9phone. DRIVE : saturation (WARM, FUZZ, TAPE). LO-FI : vieux sampler. ECHO : au tempo (PING, MONO, TAPE). REVERB : ROOM, HALL, PLATE, SHIMMER, DARK. RAMP : le volume monte jusqu'au drop.\nON DROP coup\xc3\xa9 : les effets s'arr\xc3\xaatent au drop, le mot retombe propre. RESET : tous les effets \xc3\xa0 z\xc3\xa9ro." },
        { "PRESETS ET SESSION",
          "PRESETS (dans chaque mode) : des r\xc3\xa9glages tout faits ; ils remettent aussi les FX \xc3\xa0 z\xc3\xa9ro.\nLa capture, la s\xc3\xa9lection et tous les r\xc3\xa9glages du studio sont gard\xc3\xa9s dans ta session." },
    };

            blocks.clear();
            float y = 0.0f;
            for (const auto& [title, body] : guideSections)
            {
                juce::AttributedString t, b;
                t.append (fr (title), gk::GrooveFonts::font (14.0f).withExtraKerningFactor (0.05f), coral);
                b.append (fr (body), juce::FontOptions (13.0f), cream.withAlpha (0.9f));
                b.setLineSpacing (2.0f);
                juce::TextLayout lt, lb;
                lt.createLayout (t, (float) w);
                lb.createLayout (b, (float) w);
                y += lt.getHeight() + 4.0f + lb.getHeight() + 16.0f;
                blocks.emplace_back (std::move (lt), std::move (lb));
            }
            setSize (w, (int) std::ceil (y));
        }

        void paint (juce::Graphics& g) override
        {
            float y = 0.0f;
            for (const auto& [lt, lb] : blocks)
            {
                lt.draw (g, { 0.0f, y, (float) getWidth(), lt.getHeight() });
                y += lt.getHeight() + 4.0f;
                lb.draw (g, { 0.0f, y, (float) getWidth(), lb.getHeight() });
                y += lb.getHeight() + 16.0f;
            }
        }
    };

    juce::Viewport viewport;
    Content content;
    PillButton closeButton { "OK", cream };
};

//==============================================================================
StudioPanel::StudioPanel (BackwashProcessor& p, const gk::Palette& pal)
    : proc (p), palette (pal), folder (bounce::defaultFolder())
{
    auto& s = proc.studio;
    wave = std::make_unique<WaveView> (p, *this);
    addAndMakeVisible (*wave);
    setHelp (*wave, "La capture : clic sur un mot, Maj+clic jusqu'\xc3\xa0 un autre, glisser pour un passage, double-clic pour tout. D\xc3\xa9pose ici un fichier audio pour l'utiliser.");

    grabBars = std::make_unique<gk::ChoiceSelector> (s.grabBars, "CAPTURE", aqua, palette);
    addAndMakeVisible (*grabBars);
    grabButton = std::make_unique<PillButton> ("GRAB", coral);
    grabButton->isOn = [] { return true; };
    grabButton->onClick = [this] { grab(); };
    setHelp (*grabButton, "GRAB : garde les derni\xc3\xa8res mesures enti\xc3\xa8res jou\xc3\xa9""es (la lecture du DAW doit tourner).");
    setHelp (*grabBars, "CAPTURE : combien de mesures GRAB garde (1, 2, 4 ou 8).");
    addAndMakeVisible (*grabButton);

    // the pages: one per mode, and FX
    const char* tabNames[] { "RISER", "STUTTER", "THROW", "SWELL", "FX" };
    const char* tabHelp[] { "RISER : la s\xc3\xa9lection, invers\xc3\xa9""e dans une reverb, monte jusqu'au temps fort (le drop). Place le WAV pour que DROP tombe sur ton drop.",
                           "STUTTER : la s\xc3\xa9lection r\xc3\xa9p\xc3\xa9t\xc3\xa9""e sur la grille, de plus en plus vite si tu veux, jusqu'au temps fort.",
                           "THROW : fin de phrase. Le mot reste \xc3\xa0 sa place dans la mesure, puis part en \xc3\xa9""chos au tempo ou en reverb fig\xc3\xa9""e.",
                           "SWELL : le son de la page EFFECT (la reverb invers\xc3\xa9""e qui aspire chaque coup) appliqu\xc3\xa9 \xc3\xa0 ta s\xc3\xa9lection. M\xc3\xaames r\xc3\xa9glages que la page EFFECT.",
                           "FX : effets appliqu\xc3\xa9s au WAV, quel que soit le mode (un point corail quand un effet est actif)." };
    const juce::Colour violet (0xffb79cff), gold (0xffffd166);
    const juce::Colour tabColours[] { aqua, coral, violet, gold, cream };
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
        b->setBounds (tabX[t], 188 + pageTop, tabW[t], 30);
        addAndMakeVisible (*b);
        setHelp (*b, tabHelp[t]);
    }
    page = s.mode.getIndex();

    auto own = [this] (int pg, std::unique_ptr<juce::Component> c, juce::Rectangle<int> bounds, const char* help) -> juce::Component&
    {
        c->setBounds (bounds.translated (0, pageTop)); // (the left column, under the tabs)
        addChildComponent (*c);
        pages[(size_t) pg].push_back (c.get());
        setHelp (*c, help);
        owned.push_back (std::move (c));
        return *owned.back();
    };
    auto selector = [&] (int pg, juce::AudioParameterChoice& param, const char* caption, juce::Colour c, int x, const char* help)
    {
        own (pg, std::make_unique<gk::ChoiceSelector> (param, caption, c, palette), { x, 230, 78, 38 }, help);
    };
    auto toggle = [&] (int pg, const char* name, juce::AudioParameterBool& param, juce::Colour c, int x, int w, const char* help)
    {
        auto b = std::make_unique<PillButton> (name, c);
        b->isOn = [&param] { return param.get(); };
        b->onClick = [&param] { param.setValueNotifyingHost (param.get() ? 0.0f : 1.0f); };
        own (pg, std::move (b), { x, 242, w, 26 }, help);
    };
    struct KnobSpec
    {
        juce::RangedAudioParameter* param;
        const char* caption;
        const char* help;
    };
    // the knobs of a page: evenly over the width
    auto knobs = [&] (int pg, std::initializer_list<KnobSpec> list)
    {
        const int count = (int) list.size(), step = columnWidth / count, w = juce::jmin (72, step);
        int k = 0;
        for (const auto& spec : list)
        {
            const float along = count > 1 ? (float) k / (float) (count - 1) : 0.5f;
            own (pg, std::make_unique<gk::SmallKnob> (*spec.param, palette, spec.caption, palette.arcColour (along)),
                 { k * step + (step - w) / 2, 282, w, 76 }, spec.help);
            ++k;
        }
    };

    // RISER
    selector (riserPage, s.riserLength, "LENGTH", aqua, 0, "LENGTH : dur\xc3\xa9""e de la mont\xc3\xa9""e, de 1 temps \xc3\xa0 8 mesures. Elle finit toujours pile sur le temps fort.");
    toggle (riserPage, "LAND", s.riserLand, aqua, 90, 70, "LAND : la s\xc3\xa9lection rejoue sur le temps fort, apr\xc3\xa8s la mont\xc3\xa9""e. Coup\xc3\xa9 : le WAV s'arr\xc3\xaate au drop.");
    knobs (riserPage, {
        { &s.riserCurve, "CURVE", "CURVE : \xc3\xa0 gauche, une longue mont\xc3\xa9""e douce ; \xc3\xa0 droite, presque rien puis tout arrive au dernier moment." },
        { &s.riserTone, "TONE", "TONE : le filtre s'ouvre pendant la mont\xc3\xa9""e (sombre au d\xc3\xa9""but, brillant au drop). \xc3\x80 z\xc3\xa9ro : pas de filtre." },
        { &s.riserRewind, "REWIND", "REWIND : la hauteur monte jusqu'au drop, comme une bande qu'on rembobine (jusqu'\xc3\xa0 une octave plus bas au d\xc3\xa9""but)." },
        { &s.riserChop, "CHOP", "CHOP : la mont\xc3\xa9""e est hach\xc3\xa9""e sur la grille, en 1/4 puis 1/8, 1/16, 1/32 \xc3\xa0 l'approche du drop." },
        { &s.riserWidth, "WIDTH", "WIDTH : largeur st\xc3\xa9r\xc3\xa9o de la mont\xc3\xa9""e, de mono (\xc3\xa0 gauche) \xc3\xa0 tr\xc3\xa8s large (\xc3\xa0 droite)." } });
    // STUTTER
    selector (stutterPage, s.stutterRepeats, "REPEATS", coral, 0, "REPEATS : nombre de r\xc3\xa9p\xc3\xa9titions avant le temps fort (1 \xc3\xa0 16).");
    selector (stutterPage, s.stutterDivision, "GRID", coral, 86, "GRID : l'\xc3\xa9""cart entre deux r\xc3\xa9p\xc3\xa9titions, de 1/4 \xc3\xa0 1/32, ou en triolets (T).");
    toggle (stutterPage, "REVERSE", s.stutterReverse, coral, 172, 82, "REVERSE : une r\xc3\xa9p\xc3\xa9tition sur deux est jou\xc3\xa9""e \xc3\xa0 l'envers.");
    toggle (stutterPage, "LAND", s.stutterLand, coral, 258, 64, "LAND : la s\xc3\xa9lection enti\xc3\xa8re joue sur le temps fort, apr\xc3\xa8s les r\xc3\xa9p\xc3\xa9titions.");
    knobs (stutterPage, {
        { &s.stutterAccel, "ACCEL", "ACCEL : les r\xc3\xa9p\xc3\xa9titions raccourcissent, \xc3\xa7""a acc\xc3\xa9l\xc3\xa8re, sur la m\xc3\xaame dur\xc3\xa9""e totale." },
        { &s.stutterPitch, "PITCH", "PITCH : demi-tons ajout\xc3\xa9s \xc3\xa0 chaque r\xc3\xa9p\xc3\xa9tition (vers la droite \xc3\xa7""a monte, vers la gauche \xc3\xa7""a descend)." },
        { &s.stutterGate, "GATE", "GATE : la part de chaque pas qui sonne. Court = hach\xc3\xa9 sec, long = encha\xc3\xaen\xc3\xa9." },
        { &s.stutterFilter, "FILTER", "FILTER : un passe-haut qui monte au fil des r\xc3\xa9p\xc3\xa9titions (de plus en plus fin)." },
        { &s.stutterFade, "FADE IN", "FADE IN : les premi\xc3\xa8res r\xc3\xa9p\xc3\xa9titions plus douces, le volume monte vers le drop." } });
    // THROW
    selector (throwPage, s.throwType, "TYPE", violet, 0, "TYPE : ECHO = des r\xc3\xa9p\xc3\xa9titions au tempo ; FREEZE = le mot fig\xc3\xa9 dans une longue reverb.");
    selector (throwPage, s.throwLength, "TAIL", violet, 86, "TAIL : dur\xc3\xa9""e de la tra\xc3\xaene apr\xc3\xa8s la mesure du mot (1 \xc3\xa0 8 mesures). Elle finit en fondu.");
    selector (throwPage, s.throwGrid, "GRID", violet, 172, "GRID (ECHO) : l'\xc3\xa9""cart entre les \xc3\xa9""chos : 1/16 \xc3\xa0 1/2, point\xc3\xa9 (D) ou triolet (T).");
    knobs (throwPage, {
        { &s.throwFeedback, "FEEDBACK", "FEEDBACK : ECHO, le niveau de chaque \xc3\xa9""cho par rapport au pr\xc3\xa9""c\xc3\xa9""dent ; FREEZE, combien de temps \xc3\xa7""a tient." },
        { &s.throwTone, "TONE", "TONE : les \xc3\xa9""chos (ou la reverb) de plus en plus sombres." },
        { &s.throwDrift, "DRIFT", "DRIFT : la hauteur glisse vers le bas, comme une bande qui ralentit." },
        { &s.throwWidth, "WIDTH", "WIDTH : ECHO, l'aller-retour gauche/droite (ping-pong) ; FREEZE, la largeur st\xc3\xa9r\xc3\xa9o." },
        { &s.throwMix, "MIX", "MIX : le niveau de la tra\xc3\xaene (100 % = aussi fort que le mot)." } });
    // SWELL: the live effect's own settings (the same parameters as the EFFECT page)
    {
        auto& lp = proc;
        own (swellPage, std::make_unique<gk::ChoiceSelector> (lp.getPresetParameter(), "PRESET", gold, palette), { 0, 230, 150, 38 },
             "PRESET : le caract\xc3\xa8re du swell, comme sur la page EFFECT (c'est le m\xc3\xaame r\xc3\xa9glage).");
        own (swellPage, std::make_unique<gk::ChoiceSelector> (lp.getSwellLengthParameter(), "SWELL", gold, palette), { 158, 230, 78, 38 },
             "SWELL : la longueur de la mont\xc3\xa9""e avant le mot (PRESET = celle du preset).");
        toggle (swellPage, "LONG", lp.getLongParameter(), gold, 246, 70, "LONG : un souffle plus long.");
        toggle (swellPage, "SHIMMER", lp.getShimmerParameter(), gold, 324, 100, "SHIMMER : une octave au-dessus dans la reverb.");
        own (swellPage, std::make_unique<gk::SmallKnob> (lp.getAmountParameter(), palette, "AMOUNT", gold), { 0, 282, 72, 76 },
             "AMOUNT : la quantit\xc3\xa9 de swell (le gros knob de la page EFFECT), de CALM \xc3\xa0 TSUNAMI.");
    }
    own (fxPage, std::make_unique<gk::ChoiceSelector> (s.fxReverbType, "REVERB", cream, palette), { 0, 230, 72, 38 }, "Type de REVERB : ROOM (petite pi\xc3\xa8""ce), HALL (grande salle), PLATE (brillante et dense), SHIMMER (avec une octave au-dessus), DARK (sombre et lointaine).");
    own (fxPage, std::make_unique<gk::ChoiceSelector> (s.fxEchoType, "ECHO", cream, palette), { 76, 230, 72, 38 }, "Type d'ECHO : PING (gauche/droite), MONO (au centre), TAPE (chaque \xc3\xa9""cho plus sombre et un peu sale).");
    own (fxPage, std::make_unique<gk::ChoiceSelector> (s.fxEchoGrid, "ECHO GRID", cream, palette), { 152, 230, 72, 38 }, "ECHO GRID : l'\xc3\xa9""cart entre les \xc3\xa9""chos, au tempo.");
    own (fxPage, std::make_unique<gk::ChoiceSelector> (s.fxDriveType, "DRIVE", cream, palette), { 228, 230, 72, 38 }, "Type de DRIVE : WARM (doux, lampes), FUZZ (\xc3\xa9""cr\xc3\xaat\xc3\xa9, agressif), TAPE (saturation de bande, aigus adoucis).");
    {
        auto b = std::make_unique<PillButton> ("ON DROP", cream);
        b->textHeight = 11.0f;
        b->isOn = [&s] { return s.fxOnDrop.get(); };
        b->onClick = [&s] { s.fxOnDrop.setValueNotifyingHost (s.fxOnDrop.get() ? 0.0f : 1.0f); };
        own (fxPage, std::move (b), { 306, 242, 70, 26 }, "ON DROP : les effets continuent apr\xc3\xa8s le temps fort. Coup\xc3\xa9 : ils s'arr\xc3\xaatent net au drop et le mot retombe propre.");
    }
    {
        auto b = std::make_unique<PillButton> ("RESET", cream);
        b->textHeight = 10.5f;
        b->onClick = [&s] { s.resetFx(); };
        own (fxPage, std::move (b), { 380, 242, 44, 26 }, "RESET : remet tous les effets \xc3\xa0 z\xc3\xa9ro (les types restent).");
    }
    knobs (fxPage, {
        { &s.fxPitch, "PITCH", "PITCH : change la hauteur de la s\xc3\xa9lection (\xc2\xb1""12 demi-tons) sans changer sa dur\xc3\xa9""e, avant le mode." },
        { &s.fxFilter, "FILTER", "FILTER : \xc3\xa0 gauche un passe-bas (plus sombre), \xc3\xa0 droite un passe-haut (plus fin). Au centre : rien." },
        { &s.fxPhone, "PHONE", "PHONE : effet t\xc3\xa9l\xc3\xa9phone (mono, m\xc3\xa9""diums seulement, un peu de grain), dos\xc3\xa9 en m\xc3\xa9lange." },
        { &s.fxDrive, "DRIVE", "DRIVE : saturation, du type choisi au-dessus." },
        { &s.fxLofi, "LO-FI", "LO-FI : moins de bits et d'\xc3\xa9""chantillons, son crade de vieux sampler." },
        { &s.fxEcho, "ECHO", "ECHO : quantit\xc3\xa9 d'\xc3\xa9""cho au tempo (plus fort = plus de r\xc3\xa9p\xc3\xa9titions)." },
        { &s.fxReverb, "REVERB", "REVERB : quantit\xc3\xa9 de reverb, du type choisi au-dessus." },
        { &s.fxRamp, "RAMP", "RAMP : le volume monte depuis le silence jusqu'au temps fort." } });

    // PRESETS of the mode shown
    presetsButton = std::make_unique<PillButton> (fr ("PRESETS \xe2\x96\xbe"), cream);
    presetsButton->onClick = [this] { showPresets(); };
    presetsButton->setBounds (columnWidth - 94, 242 + pageTop, 94, 26);
    addChildComponent (*presetsButton);
    setHelp (*presetsButton, "PRESETS : des r\xc3\xa9glages tout faits pour ce mode (ils remettent aussi les FX \xc3\xa0 z\xc3\xa9ro).");

    result = std::make_unique<ResultView> (*this);
    addAndMakeVisible (*result);
    setHelp (*result, "Le WAV qui sera export\xc3\xa9 : ses mesures, et le trait DROP = le temps fort (place-le sur ton drop dans le DAW).");

    playButton = std::make_unique<PillButton> ("PLAY", aqua);
    playButton->textHeight = 16.0f;
    playButton->isOn = [this] { return proc.getBackwashDsp().preview.isPlaying(); };
    playButton->onClick = [this] { play(); };
    addAndMakeVisible (*playButton);
    exportChoice = std::make_unique<gk::ChoiceSelector> (s.output, "EXPORT", coral, palette);
    addAndMakeVisible (*exportChoice);
    setHelp (*exportChoice, "EXPORT : ALL = l'effet + ton son d'origine. FX ONLY = seulement l'effet, m\xc3\xaame longueur et m\xc3\xaame place : \xc3\xa0 poser sous ta piste d'origine.");
    setHelp (*playButton, "PLAY : \xc3\xa9""coute le WAV par-dessus la piste (la piste doit \xc3\xaatre lue ou arm\xc3\xa9""e). Encore : stop.");

    helpButton = std::make_unique<PillButton> ("?", cream);
    helpButton->textHeight = 15.0f;
    helpButton->onClick = [this] { showGuide (true); };
    addAndMakeVisible (*helpButton);
    setHelp (*helpButton, "Le guide complet de Backwash : chaque mode, chaque r\xc3\xa9glage, comment placer le WAV.");

    addMouseListener (this, true); // (the help line follows the mouse over every control)
    showMode();
    startTimerHz (30);
}

StudioPanel::~StudioPanel()
{
    pool.removeAllJobs (true, 10000);
}

void StudioPanel::resized()
{
    grabBars->setBounds (width - 162, 0, 78, 38);
    grabButton->setBounds (width - 74, 12, 74, 26);
    wave->setBounds (0, 46, width, 150);
    helpButton->setBounds (width - 204, 11, 26, 26);
    if (guide != nullptr)
        guide->setBounds (getLocalBounds());
    // the result column
    result->setBounds (444, 188 + pageTop, width - 444, 118);
    playButton->setBounds (444, 356, 100, 40);
    exportChoice->setBounds (556, 354, 112, 42);
}

void StudioPanel::showMode()
{
    if (page != fxPage)
        page = proc.studio.mode.getIndex();
    for (int p = 0; p < numPages; ++p)
        for (auto* c : pages[(size_t) p])
            c->setVisible (p == page);
    presetsButton->setVisible (page != fxPage && page != swellPage);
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
    const auto& t = proc.studio.getTake();
    g.setFont (gk::GrooveFonts::font (11.0f));
    g.setColour (cream.withAlpha (0.6f));
    if (! t.isEmpty())
    {
        const auto bpm = std::abs (t.bpm - std::round (t.bpm)) < 0.005 ? juce::String (juce::roundToInt (t.bpm)) : juce::String (t.bpm, 1);
        g.drawFittedText (t.source + juce::String (" - ") + juce::String (t.bars) + (t.bars > 1 ? " BARS" : " BAR") + juce::String (" - ") + bpm + " BPM",
                          juce::Rectangle<int> (184, 17, 360, 16), juce::Justification::left, 1);
    }

    // the help line: what is under the mouse, else what to do next
    {
        auto text = hoverHelp;
        if (text.isEmpty())
            text = t.isEmpty() ? fr ("1. Lance la lecture  2. GRAB  3. Clique un mot  4. Choisis un mode  5. PLAY, puis glisse le WAV dans le DAW   (? = le guide)")
                               : fr ("Survole un r\xc3\xa9glage pour savoir ce qu'il fait. ? = le guide complet.");
        g.setColour (hoverHelp.isEmpty() ? cream.withAlpha (0.5f) : cream.withAlpha (0.9f));
        g.setFont (juce::FontOptions (11.5f));
        g.drawFittedText (text, juce::Rectangle<int> (2, 199, width - 4, 26), juce::Justification::centredLeft, 2, 1.0f);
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
    g.drawFittedText (shownText, juce::Rectangle<int> (680, 352, width - 680, 46), juce::Justification::centredLeft, 3);

}

void StudioPanel::paintOverChildren (juce::Graphics& g)
{
    // a dot on FX when an effect is on
    if (! proc.studio.fxSettings().isNeutral() && ! (guide != nullptr && guide->isVisible()))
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

float StudioPanel::liveSettingsSignature()
{
    // (every parameter of the plugin, weighted: one number that changes with any of them)
    float sig = 0.0f, w = 1.0f;
    for (auto* p : proc.getParameters())
    {
        sig += p->getValue() * w;
        w *= 1.37f;
        if (w > 1000.0f)
            w = 1.0f + w * 1.0e-3f;
    }
    return sig;
}

void StudioPanel::timerCallback()
{
    proc.getBackwashDsp().preview.collectGarbage();
    // SWELL follows the EFFECT page: its settings changed, its render is stale
    if (proc.studio.mode.getIndex() == StudioState::swell)
    {
        const float sig = liveSettingsSignature();
        if (! juce::exactlyEqual (sig, liveSignature))
        {
            if (liveSignature >= 0.0f)
                proc.studio.touch();
            liveSignature = sig;
        }
    }
    if (proc.studio.getVersion() != shownVersion)
    {
        shownVersion = proc.studio.getVersion();
        showMode();
        wave->rebuild();
        wave->repaint();
        repaint();
        startRender();
        // the session has changed: the host asks to save it
        if (shownVersion != proc.studio.getVersionAfterLoad())
            proc.updateHostDisplay (juce::AudioProcessor::ChangeDetails().withNonParameterStateChanged (true));
    }
    // PLAY asked, the host not processing the track: say so
    if (playAskedTicks > 0 && ++playAskedTicks > 12)
    {
        playAskedTicks = 0;
        if (proc.getBackwashDsp().preview.isWaiting())
            setStatus (fr ("Le DAW ne fait pas tourner la piste : lance la lecture, ou s\xc3\xa9lectionne / arme la piste"), true);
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
                                                          if (safe->playWhenReady && v == safe->proc.studio.getVersion())
                                                          {
                                                              safe->playWhenReady = false;
                                                              safe->play();
                                                          }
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

void StudioPanel::setHelp (juce::Component& c, const char* utf8)
{
    helpTexts[&c] = fr (utf8);
}

void StudioPanel::updateHover (const juce::MouseEvent& e)
{
    juce::String text;
    for (auto* c = e.eventComponent; c != nullptr && c != this; c = c->getParentComponent())
        if (auto it = helpTexts.find (c); it != helpTexts.end())
        {
            text = it->second;
            break;
        }
    if (e.eventComponent == this && dragArea().contains (e.getPosition()))
        text = fr ("DRAG WAV : attrape et l\xc3\xa2""che dans une piste audio du DAW. Clic droit : ouvrir le dossier des WAV (Musique/Backwash).");
    if (text != hoverHelp)
    {
        hoverHelp = text;
        repaint (0, 196, width, 32);
    }
}

void StudioPanel::showGuide (bool show)
{
    if (guide == nullptr)
    {
        guide = std::make_unique<GuideOverlay>();
        addChildComponent (*guide);
        guide->setBounds (getLocalBounds());
    }
    guide->setVisible (show);
    if (show)
        guide->toFront (false);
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
    // the render under way: played when it is ready (no second render here)
    if (pendingVersion == proc.studio.getVersion() && shownRenderVersion != pendingVersion)
    {
        playWhenReady = true;
        setStatus (fr ("calcul du rendu..."));
        return;
    }
    const auto r = currentRender();
    if (r->audio.getNumSamples() == 0)
        return;
    // at the host's rate (a take saved at another rate would play too fast or slow)
    const double hostRate = proc.getSampleRate();
    if (hostRate > 0.0 && std::abs (hostRate - r->sampleRate) > 0.5)
    {
        const double ratio = r->sampleRate / hostRate;
        const int outLen = (int) std::floor (r->audio.getNumSamples() / ratio);
        juce::AudioBuffer<float> clip (r->audio.getNumChannels(), outLen);
        for (int ch = 0; ch < clip.getNumChannels(); ++ch)
        {
            juce::LagrangeInterpolator li;
            li.process (ratio, r->audio.getReadPointer (ch), clip.getWritePointer (ch), outLen);
        }
        pv.play (std::move (clip));
    }
    else
        pv.play (r->audio);
    playAskedTicks = 1;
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

void StudioPanel::mouseEnter (const juce::MouseEvent& e)
{
    updateHover (e);
}

void StudioPanel::mouseExit (const juce::MouseEvent& e)
{
    if (e.eventComponent == this)
        overDrag = false;
    hoverHelp = {};
    repaint();
}

void StudioPanel::mouseMove (const juce::MouseEvent& e)
{
    updateHover (e);
    if (e.eventComponent != this)
        return;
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
    if (e.eventComponent != this)
        return;
    if (dragArea().contains (e.getPosition()) && e.mods.isPopupMenu())
    {
        juce::PopupMenu m;
        m.addItem (fr ("Ouvrir le dossier des WAV"), [this] { folder.createDirectory(); folder.revealToUser(); });
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this));
    }
}

void StudioPanel::mouseDrag (const juce::MouseEvent& e)
{
    if (e.eventComponent != this)
        return;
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
