#include "KickLockEditor.h"
#include "PhazeMascot.h"

namespace kl
{
namespace
{
    // Phaze's colours: lime drum, cream skin, navy sneakers; the kick in orange
    const juce::Colour limeDeep (0xff4e9a1c), lime (0xffa4dc3a), orange (0xffff8a3d), cream (0xfff3e9d2), navy (0xff17233d);
    const juce::Colour green (0xff3ddc84), amber (0xffffb020), red (0xffff4d4d), grey (0xff7a8499);

    juce::String fr (const char* utf8) { return juce::String::fromUTF8 (utf8); }

    /** French decimal comma: "3,2". */
    juce::String num (double v, int decimals)
    {
        return decimals <= 0 ? juce::String (juce::roundToInt (v)) : juce::String (v, decimals).replaceCharacter ('.', ',');
    }

    juce::Colour statusColour (int st)
    {
        switch ((Status) st)
        {
            case Status::ok:
            case Status::ducking: return green;
            case Status::shifted: return amber;
            case Status::unstable:
            case Status::monoLoss: return red;
            case Status::weakSub:
            case Status::noKick:
            default: return grey;
        }
    }

    /** The texts in the Mac's language: French or English (Alan). */
    juce::String tr (const char* frUtf8, const char* enUtf8) { return gk::tr (frUtf8, enUtf8); }

    /** One word in the pill... */
    juce::String statusWord (int st, bool lock)
    {
        switch ((Status) st)
        {
            case Status::ok: return lock ? tr ("VERROUILL\xc3\x89", "LOCKED") : tr ("EN PHASE", "IN PHASE");
            case Status::shifted: return lock ? tr ("VERROUILLAGE", "LOCKING") : tr ("HORS PHASE", "OFF PHASE");
            case Status::unstable: return tr ("INSTABLE", "UNSTABLE");
            case Status::weakSub: return tr ("SUB FAIBLE", "LOW SUB");
            case Status::monoLoss: return tr ("PERTE MONO", "MONO LOSS");
            case Status::ducking: return "DUCKING";
            case Status::noKick:
            default: return tr ("PAS DE KICK", "NO KICK");
        }
    }

    // the tooltips that say more when their control is greyed out (see editorTick)
    juce::String lockTip() { return tr ("LOCK : met le sub en phase avec chaque kick", "LOCK: puts the sub in phase with every kick"); }
    juce::String engineTip()
    {
        return tr ("LIVE : la hauteur de la note est suivie, 32 ms de latence (pour jouer en live). PRECISE : pas de d\xc3\xa9tection de note - la bande grave "
                   "de la basse et le kick sont compar\xc3\xa9s sur toute la collision, vue \xc3\xa0 l'avance et pr\xc3\xa9" "dite : 35 \xc3\xa0 340 ms de latence "
                   "(PRECISION, 50 par d\xc3\xa9" "faut ; l'h\xc3\xb4te la compense : pour le mixage). La latence actuelle est sous le mot",
                   "LIVE: the note's pitch is followed, 32 ms of latency (play live). PRECISE: no note detection - the bass's low band "
                   "and the kick are compared over the whole collision, seen ahead and predicted: 35 to 340 ms of latency "
                   "(PRECISION, 50 by default; the host compensates it: for mixing). The latency now is under the word");
    }
    juce::String precisionTip()
    {
        return tr ("PRECISE seulement : jusqu'o\xc3\xb9 Kick Lock regarde en avance \xc3\xa0 chaque kick (l'h\xc3\xb4te compense la latence). "
                   "35 ms : le plus l\xc3\xa9ger, la rotation atteinte ~25 ms apr\xc3\xa8s le kick (sous le ducking). 50 ms : par d\xc3\xa9" "faut, "
                   "le m\xc3\xaame r\xc3\xa9sultat que 340 sur la plupart des basses. 65 ms : la rotation en place avant le kick. "
                   "340 ms : toute la collision vue, rien de pr\xc3\xa9" "dit.",
                   "PRECISE only: how far ahead Kick Lock looks at each kick (the host compensates the latency). "
                   "35 ms: the lightest, the rotation reached ~25 ms after the kick (under the ducking). 50 ms: the default, "
                   "the same result as 340 on most basses. 65 ms: the rotation in place before the kick. "
                   "340 ms: the whole collision seen, nothing predicted.");
    }
    juce::String followTip()
    {
        return tr ("FOLLOW : le ducking dure exactement le temps du kick. Sa longueur est mesur\xc3\xa9" "e sur chaque kick entendu "
                   "(celui de Kick Lock Send ou du sidechain) et la courbe s'\xc3\xa9tire dessus. RELEASE sert tant qu'aucun kick "
                   "n'est mesur\xc3\xa9, et quand aucun kick n'est entendu (TRIGGER Beat)",
                   "FOLLOW: the ducking lasts exactly as long as the kick. Its length is measured on every kick heard "
                   "(Kick Lock Send's or the sidechain's) and the curve stretched over it. RELEASE is used until a kick "
                   "has been measured, and when no kick is heard (TRIGGER Beat)");
    }
    juce::String duckBelowTip()
    {
        return tr ("DUCK BELOW : seul le grave de la basse, sous cette fr\xc3\xa9quence, baisse sur le kick. Le kick a sa place, "
                   "les m\xc3\xa9" "diums et les aigus de la basse restent. Full : toute la piste baisse (le sidechain habituel)",
                   "DUCK BELOW: only the bass's low end, under this frequency, ducks on the kick. The kick gets its room, "
                   "the bass's mids and highs stay. Full: the whole track ducks (the usual sidechain)");
    }
    juce::String linkTip()
    {
        return tr ("Le Kick Lock Send que celui-ci \xc3\xa9" "coute : le m\xc3\xaame num\xc3\xa9ro LINK sur la piste du kick (0 \xc3\xa0 10).",
                   "The Kick Lock Send this one listens to: the same LINK number on the kick's track (0 to 10).");
    }

    juce::String sourceSuffix (int source) { return source == 2 ? fr (" \xc2\xb7 BEAT") : source == 3 ? fr (" \xc2\xb7 LINK") : juce::String(); }

    /** ... and the sentence in its tooltip. */
    juce::String statusSentence (int st, bool lock)
    {
        switch ((Status) st)
        {
            case Status::ok: return lock ? tr ("Le sub est verrouill\xc3\xa9 sur le kick (moins de 5 degr\xc3\xa9s)", "The sub is locked on the kick (under 5 degrees)")
                                         : tr ("Le sub est d\xc3\xa9j\xc3\xa0 en phase avec le kick", "The sub is already in phase with the kick");
            case Status::shifted: return lock ? tr ("Le sub se r\xc3\xa9" "aligne sur le kick", "Realigning the sub on the kick")
                                              : tr ("Le sub n'est pas en phase avec le kick : active LOCK", "The sub is off the kick's phase: turn LOCK on");
            case Status::unstable: return tr ("Phase instable : le sub bouge trop pour \xc3\xaatre verrouill\xc3\xa9 (glide, FM, bruit)",
                                              "Unstable phase: the sub moves too much to be locked (glide, FM, noise)");
            case Status::weakSub: return tr ("Le sub est trop faible pour mesurer sa phase", "The sub is too quiet to measure its phase");
            case Status::monoLoss: return tr ("Somme mono : annulation d\xc3\xa9tect\xc3\xa9" "e (les c\xc3\xb4t\xc3\xa9s sont en opposition de phase)",
                                              "Mono sum: cancellation detected (the sides are out of phase)");
            case Status::ducking: return tr ("Ducking seul, pas d'analyse de phase", "Ducking only, no phase analysis");
            case Status::noKick:
            default: return tr ("Rien \xc3\xa0 suivre : lance la lecture (TRIGGER Auto ou Beat suivent le tempo) ; pour le kick lui-m\xc3\xaame, mets Kick Lock Send "
                                "sur la piste du kick (ou envoie-le au sidechain)",
                                "Nothing to follow: press play (TRIGGER Auto or Beat follow the tempo); for the kick itself, put Kick Lock Send "
                                "on the kick's track (or route it to the sidechain)");
        }
    }
} // namespace

//==============================================================================
/** The column panels behind the controls. */
class Panels final : public juce::Component
{
public:
    explicit Panels (const gk::Palette& p) : palette (p) { setInterceptsMouseClicks (false, false); }

    void paint (juce::Graphics& g) override
    {
        auto panel = [&] (juce::Rectangle<float> r)
        {
            g.setColour (palette (palette.surface).withAlpha (0.55f));
            g.fillRoundedRectangle (r, 10.0f);
            g.setColour (palette (palette.outline).withAlpha (0.8f));
            g.drawRoundedRectangle (r, 10.0f, 1.5f);
        };
        panel ({ 4.0f, 66.0f, 194.0f, 370.0f });   // Phaze
        panel ({ 584.0f, 66.0f, 172.0f, 370.0f }); // parameters
        panel ({ 204.0f, 272.0f, 374.0f, 164.0f }); // MIX
        g.setColour (palette (cream).withAlpha (0.45f));
        g.setFont (gk::GrooveFonts::font (11.0f).withExtraKerningFactor (0.12f));
        g.drawText ("DUCKING", juce::Rectangle<float> (592.0f, 263.0f, 156.0f, 14.0f), juce::Justification::centred);
    }

private:
    const gk::Palette& palette;
};

//==============================================================================
/** [● status] at the top right: the engine's diagnosis in plain words. */
class KickLockEditor::StatusPill final : public juce::Component, public juce::SettableTooltipClient
{
public:
    StatusPill (KickLockProcessor& p, const gk::Palette& pal) : proc (p), palette (pal)
    {
    }

    void update (int preview)
    {
        const int st = preview >= 0 ? preview : proc.getDsp().getTelemetry().status.load (std::memory_order_relaxed);
        const bool lock = proc.getLockParameter().get();
        const bool bypassed = proc.getBypassParameterObject().get();
        const int key = (bypassed ? 100 : st) + 1000 * proc.getDsp().getTelemetry().triggerSource.load (std::memory_order_relaxed)
                        + 10000 * proc.getDsp().getTelemetry().analysisReason.load (std::memory_order_relaxed);
        if (key != shownKey || lock != shownLock)
        {
            shownKey = key;
            shown = bypassed ? 100 : st;
            shownLock = lock;
            const int source = proc.getDsp().getTelemetry().triggerSource.load (std::memory_order_relaxed);
            text = bypassed ? juce::String ("BYPASS") : statusWord (st, lock) + (st != (int) Status::noKick ? sourceSuffix (source) : juce::String());
            const int reason = proc.getDsp().getTelemetry().analysisReason.load (std::memory_order_relaxed);
            const juce::String why[] { juce::String(), tr (" : PHASE est coup\xc3\xa9" "e", ": PHASE is off"),
                                       tr (" : aucun kick entendu (les temps de l'h\xc3\xb4te : mets Kick Lock Send sur la piste du kick, ou utilise le sidechain)",
                                           ": no kick heard (the host's beats: put Kick Lock Send on the kick's track, or use the sidechain)"),
                                       tr (" : pas de basse sur cette piste (rien sous SUB CUT) - le sidechain marche sur tout",
                                           ": no bass on this track (nothing under SUB CUT) - the sidechain works on anything") };
            setTooltip (bypassed ? tr ("Bypass actif", "Bypassed")
                                 : st == (int) Status::ducking ? statusSentence (st, lock) + why[juce::jlimit (0, 3, reason)]
                                 : statusSentence (st, lock) + (st == (int) Status::noKick ? juce::String()
                                                               : source == 2 ? tr (" (sur les temps de l'h\xc3\xb4te : pas de kick sur le sidechain)",
                                                                                   " (on the host's beats: no kick on the sidechain)")
                                                               : source == 3 ? tr (" (les kicks de ", " (the kicks of ") + proc.getDsp().linkName()
                                                                                   + tr (", via Kick Lock Send)", ", through Kick Lock Send)")
                                                                             : juce::String()));
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f);
        const auto c = shown == 100 ? grey : statusColour (shown);
        g.setColour (palette (juce::Colour (0xff121318)).withAlpha (0.85f));
        g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
        g.setColour (palette (c).withAlpha (0.7f));
        g.drawRoundedRectangle (b, b.getHeight() * 0.5f, 1.5f);
        const auto dot = juce::Rectangle<float> (11.0f, 11.0f).withCentre ({ b.getX() + 14.0f, b.getCentreY() });
        g.setColour (palette (c).withAlpha (0.35f));
        g.fillEllipse (dot.expanded (3.5f));
        g.setColour (palette (c));
        g.fillEllipse (dot);
        g.setColour (palette (cream));
        g.setFont (gk::GrooveFonts::font (13.0f).withExtraKerningFactor (0.06f));
        g.drawFittedText (text, b.withTrimmedLeft (26.0f).withTrimmedRight (8.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
    }

private:
    KickLockProcessor& proc;
    const gk::Palette& palette;
    int shown = -1, shownKey = -1;
    bool shownLock = false;
    juce::String text;
};

//==============================================================================
/** The phase of the sub at the kick: a dial (magnified around 0, where the
    5° window is), the value, and the confidence of the measurement. */
class KickLockEditor::PhaseGauge final : public juce::Component, public juce::SettableTooltipClient
{
public:
    PhaseGauge (KickLockProcessor& p, const gk::Palette& pal) : proc (p), palette (pal)
    {
        setTooltip (tr ("LIVE : la phase du sub par rapport \xc3\xa0 sa cible (en phase avec le kick l\xc3\xa0 o\xc3\xb9 le sub revient sous lui, plus TARGET) ; vert \xc3\xa0 moins de 5 degr\xc3\xa9s. "
                        "PRECISE avec LOCK : la correction faite \xc3\xa0 chaque kick (ce qui reste vaut 0 : la meilleure rotation est choisie sur la collision elle-m\xc3\xaame) (la rotation o\xc3\xb9 le kick et le sub s'additionnent le plus).",
                        "LIVE: the phase of the sub against its aim (in phase with the kick where the sub comes back under it, plus TARGET); green within 5 degrees. "
                        "PRECISE with LOCK: the correction made at each kick (what is left is 0: the best rotation is chosen on the collision itself) (the rotation that makes the kick and the sub add up the most)."));
    }

    void update (int preview, bool snap)
    {
        auto& tel = proc.getDsp().getTelemetry();
        // PRECISE, LOCK on: what is left is 0 by construction (the best
        // rotation is chosen on the collision itself) — the dial shows the
        // correction made instead, and how well the kick and the sub match
        const bool turnedView = proc.getPreciseParameter().get() && proc.getLockParameter().get();
        if (turnedView != turned)
        {
            turned = turnedView;
            shownError = 1.0e9f; // (repaint)
        }
        const float e = turned ? (float) KickLockDsp::wrap180 (tel.kickPhaseDeg.load (std::memory_order_relaxed)) : tel.phaseErrorDeg.load (std::memory_order_relaxed);
        const float c = tel.phaseConfidence.load (std::memory_order_relaxed);
        const int st = preview >= 0 ? preview : tel.status.load (std::memory_order_relaxed);
        const float a = snap ? 1.0f : 0.25f;
        error += (e - error) * a;
        confidence += (c - confidence) * a;
        if (st != status || std::abs (error - shownError) > 0.05f || std::abs (confidence - shownConfidence) > 0.005f)
        {
            status = st;
            shownError = error;
            shownConfidence = confidence;
            repaint();
        }
    }

    /** -1..1 on the dial: square root of |error| / 180 (0..5° takes 1/6 of a side). */
    static float dialPos (float deg) noexcept { return (deg < 0.0f ? -1.0f : 1.0f) * std::sqrt (juce::jmin (1.0f, std::abs (deg) / 180.0f)); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        const bool measuring = status != (int) Status::noKick && status != (int) Status::weakSub && status != (int) Status::ducking;
        g.setColour (palette (cream).withAlpha (0.55f));
        g.setFont (gk::GrooveFonts::font (11.0f).withExtraKerningFactor (0.12f));
        g.drawText (turned ? tr ("CORRECTION AU KICK", "CORRECTION ON KICK") : tr ("PHASE AU KICK", "PHASE ON KICK"), b.withHeight (14.0f), juce::Justification::centred);

        // the dial: an arc of 180° from -180 (left) to +180 (right)
        const juce::Point<float> centre (b.getCentreX(), b.getY() + 62.0f);
        const float r = 44.0f;
        auto angle = [] (float pos) { return pos * juce::MathConstants<float>::halfPi; };
        juce::Path arc;
        arc.addCentredArc (centre.x, centre.y, r, r, 0.0f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
        g.setColour (palette (juce::Colours::white).withAlpha (0.12f));
        g.strokePath (arc, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        juce::Path ok;
        ok.addCentredArc (centre.x, centre.y, r, r, 0.0f, angle (dialPos (-5.0f)), angle (dialPos (5.0f)), true);
        g.setColour (palette (green).withAlpha (0.8f));
        g.strokePath (ok, juce::PathStrokeType (7.0f));
        for (float d : { -90.0f, 90.0f })
        {
            const float an = angle (dialPos (d));
            g.setColour (palette (cream).withAlpha (0.3f));
            g.drawLine (juce::Line<float> (centre.getPointOnCircumference (r + 5.0f, an), centre.getPointOnCircumference (r - 5.0f, an)), 1.2f);
        }
        if (measuring)
        {
            const float an = angle (dialPos (error));
            juce::Path needle;
            needle.startNewSubPath (centre);
            needle.lineTo (centre.getPointOnCircumference (r + 2.0f, an));
            g.setColour (palette (turned ? lime : statusColour (status)));
            g.strokePath (needle, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        g.setColour (palette (juce::Colour (0xff121318)));
        g.fillEllipse (juce::Rectangle<float> (9.0f, 9.0f).withCentre (centre));
        // the value, under the dial's hub
        g.setColour (palette (measuring ? (turned ? lime : statusColour (status)) : grey));
        g.setFont (gk::GrooveFonts::font (17.0f));
        const auto value = measuring ? (error >= 0.05f ? "+" : "") + num (error, 1) + fr ("\xc2\xb0") : juce::String ("--");
        g.drawText (value, juce::Rectangle<float> (b.getWidth(), 20.0f).withPosition (b.getX(), centre.y + 4.0f), juce::Justification::centred);
        g.setColour (palette (cream).withAlpha (0.5f));
        g.setFont (gk::GrooveFonts::font (10.0f));
        g.drawText (turned ? tr ("la meilleure sur la collision", "best on the collision") : tr ("confiance ", "confidence ") +(measuring ? juce::String (juce::roundToInt (confidence * 100.0f)) + " %" : juce::String ("--")),
                    juce::Rectangle<float> (b.getWidth(), 13.0f).withPosition (b.getX(), centre.y + 23.0f), juce::Justification::centred);
    }

private:
    KickLockProcessor& proc;
    const gk::Palette& palette;
    float error = 0.0f, confidence = 0.0f, shownError = 1.0e9f, shownConfidence = -1.0f;
    bool turned = false; // PRECISE + LOCK: the correction made, not what is left
    int status = -1;
};

//==============================================================================
/** The oscilloscope, one beat from the last kick: the kick (orange) and the
    bass as heard — its low band (lime: under SUB CUT, where the phase is), or the whole
    signal when there is no phase analysis (a plain sidechain) — and over them the ducking curve, editable like
    LFOTool's: drag a point; double-click to add one (or remove it); drag the
    small ring in the middle of a segment to bend it; right-click for the
    presets. */
class KickLockEditor::Scope final : public juce::Component, public juce::SettableTooltipClient
{
public:
    using Node = KickLockDsp::CurveNode;
    static constexpr double preBeats = 0.06;

    Scope (KickLockProcessor& p, const gk::Palette& pal) : proc (p), palette (pal)
    {
        resizeRings (proc.getDsp().getTelemetry().scopeSize.load (std::memory_order_relaxed));
        curvePath.preallocateSpace (4096);
        wavePath.preallocateSpace (16384);
        setTooltip (tr ("Fais glisser les points de la courbe de ducking, double-clic pour en ajouter ou en retirer un, fais glisser l'anneau d'un segment pour le courber, "
                        "clic droit pour les presets et pour enregistrer ou charger une courbe.",
                        "Drag the points of the ducking curve, double-click to add or remove one, drag a segment's ring to bend it, "
                        "right-click for the presets and to save or load a curve."));
    }

    /** Each frame: redrawn only when what it shows changed (a new kick, the
        ducking dot moving, a setting, the curve), at most ~30 times a
        second (it was redrawn at every vertical blank, even with the host stopped). */
    void update()
    {
        auto& tel = proc.getDsp().getTelemetry();
        const int size = juce::jmin (tel.scopeSize.load (std::memory_order_relaxed), KickTelemetry::scopeCapacity);
        if (size <= 0)
            return;
        if ((int) sub.size() != size) // the host changed its rate with the window open
        {
            resizeRings (size);
            write = 0;
            endTime = 0;
            kicks = { -1, -1, -1, -1 };
            dirty = true;
        }
        const double now = juce::Time::getMillisecondCounterHiRes();
        // what the picture depends on, but the waves themselves: the kick shown
        // is one heard entirely (its stretch of the rings no longer changes)
        std::array<std::int64_t, 4> newKicks {};
        const int count = tel.kickEvents.load (std::memory_order_acquire);
        for (int i = 0; i < 4; ++i)
            newKicks[(size_t) i] = count - i > 0 ? tel.recentKicks[(size_t) ((count - i) % 4)].load (std::memory_order_relaxed) : -1;
        const int newWrite = tel.scopeWrite.load (std::memory_order_acquire);
        const auto newEnd = tel.scopeTime.load (std::memory_order_relaxed);
        const auto shownNow = findShown (newKicks, newEnd, size);
        const auto key = juce::String (proc.getCurveVersion()) + "/" + juce::String (proc.getShapeParameter().getIndex()) + "/"
                         + juce::String (proc.getReleaseParameter().getIndex()) + "/" + juce::String (proc.getTriggerParameter().getIndex()) + "/"
                         + juce::String (proc.getLinkChannelParameter().getIndex()) + "/" + juce::String ((int) proc.getPhaseParameter().get()) + "/"
                         + juce::String ((int) proc.getBypassParameterObject().get()) + "/" + juce::String (tel.triggerSource.load (std::memory_order_relaxed)) + "/"
                         + juce::String (tel.analysisReason.load (std::memory_order_relaxed)) + "/" + juce::String ((int) tel.hostPlaying.load (std::memory_order_relaxed)) + "/"
                         + juce::String (tel.linkSlot.load (std::memory_order_relaxed) >= 0 ? 1 : 0) + "/" + juce::String ((juce::int64) shownNow) + "/"
                         + juce::String (juce::roundToInt (bpmNow() * 10.0)) + "/" + juce::String ((int) kickLit()) + "/" + releaseLabel() + "/" + tuningKey();
        if (key != shownKey)
        {
            shownKey = key;
            dirty = true;
        }
        // the ducking dot moves while the release runs
        const auto since = tel.outputClock.load (std::memory_order_relaxed) - tel.lastKickSample.load (std::memory_order_relaxed);
        const double rel = releaseBeatsNow() * 60.0 / bpmNow() * scopeRate();
        const bool dotMoving = shownNow >= 0 && since >= 0 && (double) since < rel + 0.05 * scopeRate();
        if (dotMoving && newWrite != write)
            dirty = true;
        if (! dirty || now - lastPaint < 1000.0 / 30.0)
            return;
        dirty = false;
        lastPaint = now;
        kicks = newKicks;
        write = newWrite;
        endTime = newEnd;
        for (int i = 0; i < size; ++i)
        {
            sub[(size_t) i] = tel.scopeSub[(size_t) i].load (std::memory_order_relaxed);
            kick[(size_t) i] = tel.scopeKick[(size_t) i].load (std::memory_order_relaxed);
            bass[(size_t) i] = tel.scopeBass[(size_t) i].load (std::memory_order_relaxed);
        }
        ++paints;
        repaint();
    }

    /** Screenshots / tests: the next update() redraws. */
    void invalidate() noexcept { dirty = true; lastPaint = 0.0; }
    int getPaintCount() const noexcept { return paints; }

    /** The window's "kick" light: a kick heard (the sidechain's or Kick Lock Send's, not a beat) in the last 120 ms. */
    bool kickLit() const noexcept
    {
        auto& tel = proc.getDsp().getTelemetry();
        const auto since = tel.outputClock.load (std::memory_order_relaxed) - tel.lastHeardKick.load (std::memory_order_relaxed);
        return since >= 0 && (double) since < 0.12 * scopeRate();
    }

    //==========================================================================
    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        g.setColour (palette (navy));
        g.fillRoundedRectangle (b, 10.0f);
        g.setColour (palette (palette.outline));
        g.drawRoundedRectangle (b.reduced (0.5f), 10.0f, 1.5f);
        if (explainKnob >= 0)
        {
            paintExplanation (g, b);
            return;
        }
        g.setColour (palette (cream).withAlpha (0.5f));
        g.setFont (gk::GrooveFonts::font (10.5f).withExtraKerningFactor (0.12f));
        const bool beats = proc.getDsp().getTelemetry().triggerSource.load (std::memory_order_relaxed) == 2;
        const int source = proc.getDsp().getTelemetry().triggerSource.load (std::memory_order_relaxed);
        {
            // the kick light: flashes as each kick arrives (Kick Lock Send's
            // or the sidechain's, as it is heard; not the tempo's beats)
            const auto led = juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ b.getX() + 15.5f, b.getY() + 11.0f });
            const bool lit = kickLit();
            if (lit)
            {
                g.setColour (palette (orange).withAlpha (0.35f));
                g.fillEllipse (led.expanded (3.0f));
            }
            g.setColour (lit ? palette (orange) : palette (cream).withAlpha (0.18f));
            g.fillEllipse (led);
            g.setColour (palette (cream).withAlpha (0.5f));
        }
        const auto header = b.reduced (12.0f, 4.0f).withHeight (14.0f).withTrimmedLeft (12.0f);
        g.drawText (beats ? "TEMPO" : source == 3 ? "LINK" : "SIDECHAIN", header, juce::Justification::centredLeft);
        g.drawText (beatsLabel(), header.withTrimmedLeft (80.0f), juce::Justification::centredLeft);

        const auto m = mainArea();
        const int size = (int) sub.size();
        const double sr = scopeRate();
        const int dec = KickTelemetry::scopeDecimation;
        auto valueAt = [&] (const std::vector<float>& ring, std::int64_t time, bool& ok)
        {
            const auto back = (endTime - time) / dec;
            ok = back >= 0 && back < size - 1;
            return ok ? ring[(size_t) ((((std::int64_t) write - 1 - back) % size + size) % size)] : 0.0f;
        };

        // grid: gain 0 / 50 / 100 %
        g.setColour (palette (juce::Colours::white).withAlpha (0.07f));
        for (float y : { 0.0f, 0.5f, 1.0f })
            g.drawHorizontalLine (juce::roundToInt (gainY (m, y)), m.getX(), m.getRight());

        // the kick to show: the latest one heard entirely over the window
        const double beat = 60.0 / bpmNow();
        const double winBeats = windowBeats();
        const auto pre = (std::int64_t) (preBeats * beat * sr), span = (std::int64_t) ((preBeats + winBeats) * beat * sr);
        const std::int64_t shown = findShown (kicks, endTime, size);
        const float kickX = m.getX() + (float) (preBeats / (preBeats + winBeats)) * m.getWidth();
        if (shown >= 0)
        {
            // the waveforms themselves (Alan: the wave, not blocks): every
            // stored sample (1 in 8) on a line, the kick behind, the bass as
            // heard in front, under the curve
            // each wave at its own scale (the scope shows when and how, not
            // which is louder: a loud bass made the kick look tiny)
            float peakBass = 0.05f, peakKick = 0.05f;
            for (auto t = shown - pre; t < shown - pre + span; t += dec)
            {
                bool ok = false;
                peakBass = juce::jmax (peakBass, std::abs (valueAt (bass, t, ok)));
                peakKick = juce::jmax (peakKick, std::abs (valueAt (kick, t, ok)));
            }
            const float mid = m.getCentreY();
            for (int pass = beats ? 1 : 0; pass < 2; ++pass)
            {
                const auto& ring = pass == 0 ? kick : bass;
                const float half = m.getHeight() * 0.46f / (pass == 0 ? peakKick : peakBass);
                wavePath.clear();
                bool started = false;
                for (auto t = shown - pre; t < shown - pre + span; t += dec)
                {
                    bool ok = false;
                    const float v = valueAt (ring, t, ok);
                    if (! ok)
                        continue;
                    const float x = m.getX() + (float) (t - (shown - pre)) / (float) span * m.getWidth();
                    const float y = mid - juce::jlimit (-1.0f, 1.0f, v * half / (m.getHeight() * 0.5f)) * m.getHeight() * 0.5f;
                    if (! started)
                        wavePath.startNewSubPath (x, y);
                    else
                        wavePath.lineTo (x, y);
                    started = true;
                }
                g.setColour (palette (pass == 0 ? orange : lime).withAlpha (pass == 0 ? 0.55f : 0.9f));
                g.strokePath (wavePath, juce::PathStrokeType (pass == 0 ? 1.0f : 1.2f));
            }
            if (! beats)
            {
                paintPhaseClash (g, m, shown - pre, span);
                paintTuning (g, m);
            }
        }
        else
        {
            g.setColour (palette (cream).withAlpha (0.85f));
            g.setFont (gk::GrooveFonts::font (15.0f));
            // why there is nothing to show
            auto& tl = proc.getDsp().getTelemetry();
            const auto linkNo = proc.getLinkChannelParameter().getCurrentChoiceName();
            const int trig = proc.getTriggerParameter().getIndex();
            const bool playing = tl.hostPlaying.load (std::memory_order_relaxed), linked = tl.linkSlot.load (std::memory_order_relaxed) >= 0;
            juce::String title, hint;
            if (! playing)
            {
                title = tr ("LANCE LA LECTURE", "PRESS PLAY");
                hint = linked ? tr ("Kick Lock Send trouv\xc3\xa9 sur LINK ", "Kick Lock Send found on LINK ") + linkNo
                              : tr ("pas de Kick Lock Send sur LINK ", "no Kick Lock Send on LINK ") + linkNo + tr (" : c'est le tempo qui m\xc3\xa8nera", ": the tempo will lead");
            }
            else if (trig == KickLockDsp::triggerSidechain)
            {
                title = tr ("PAS DE KICK SUR LE SIDECHAIN", "NO KICK ON THE SIDECHAIN");
                hint = tr ("ou TRIGGER Auto / Link, avec Kick Lock Send sur la piste du kick", "or TRIGGER Auto / Link, with Kick Lock Send on the kick's track");
            }
            else if (linked)
            {
                title = tr ("EN ATTENTE DE KICKS", "WAITING FOR KICKS");
                hint = tr ("Kick Lock Send sur LINK ", "Kick Lock Send on LINK ") + linkNo
                       + tr (" n'envoie rien : son kick joue-t-il, SENS est-il assez haut ?", " sends nothing: is its kick playing, SENS high enough?");
            }
            else
            {
                title = tr ("PAS DE KICK LOCK SEND SUR LINK ", "NO KICK LOCK SEND ON LINK ") + linkNo;
                hint = tr ("mets Kick Lock Send sur la piste du kick, LINK ", "put Kick Lock Send on the kick's track, LINK ") + linkNo;
            }
            g.drawFittedText (title, m.withTrimmedBottom (m.getHeight() * 0.5f).toNearestInt(), juce::Justification::centredBottom, 1, 0.7f);
            g.setColour (palette (cream).withAlpha (0.6f));
            g.setFont (gk::GrooveFonts::font (11.5f));
            g.drawFittedText (hint, m.withTrimmedTop (m.getHeight() * 0.55f).withHeight (18.0f).toNearestInt(), juce::Justification::centred, 1, 0.8f);
        }
        dashed (g, kickX, m.getY(), m.getBottom(), 0.75f);

        // the ducking curve (gain over the release, then held)
        const auto nodes = proc.curveFor (proc.getShapeParameter().getIndex());
        curvePath.clear();
        curvePath.startNewSubPath (m.getX(), gainY (m, 1.0f));
        curvePath.lineTo (kickX - 3.0f, gainY (m, 1.0f));
        const int steps = 160;
        for (int i = 0; i <= steps; ++i)
        {
            const float x = (float) i / (float) steps;
            curvePath.lineTo (curveX (m, x), gainY (m, KickLockDsp::evalCurve (nodes, x)));
        }
        curvePath.lineTo (m.getRight(), gainY (m, nodes.back().y));
        juce::Path fill (curvePath);
        fill.lineTo (m.getRight(), m.getY());
        fill.lineTo (m.getX(), m.getY());
        fill.closeSubPath();
        g.setColour (palette (juce::Colours::black).withAlpha (0.22f)); // what the ducking takes away
        g.fillPath (fill);
        g.setColour (palette (cream));
        g.strokePath (curvePath, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        for (size_t i = 0; i + 1 < nodes.size(); ++i)
        {
            const auto h = handlePos (m, nodes, (int) i);
            g.setColour (palette (cream).withAlpha (hover == handleId ((int) i) ? 1.0f : 0.55f));
            g.drawEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre (h), 1.3f);
        }
        for (size_t i = 0; i < nodes.size(); ++i)
        {
            const auto pt = nodePos (m, nodes[i]);
            const float r = hover == (int) i || dragging == (int) i ? 6.5f : 5.0f;
            g.setColour (palette (lime));
            g.fillEllipse (juce::Rectangle<float> (2 * r, 2 * r).withCentre (pt));
            g.setColour (palette (palette.outline));
            g.drawEllipse (juce::Rectangle<float> (2 * r, 2 * r).withCentre (pt), 1.5f);
        }
        // where the ducking is now
        auto& tel = proc.getDsp().getTelemetry();
        const auto since = tel.outputClock.load (std::memory_order_relaxed) - tel.lastKickSample.load (std::memory_order_relaxed);
        const double rel = releaseBeatsNow() * beat * sr;
        if (shown >= 0 && since >= 0 && (double) since < rel && ! proc.getBypassParameterObject().get())
        {
            const float x = (float) ((double) since / rel);
            g.setColour (palette (orange));
            g.fillEllipse (juce::Rectangle<float> (8.0f, 8.0f).withCentre ({ curveX (m, x), gainY (m, KickLockDsp::evalCurve (nodes, x)) }));
        }
        g.setColour (palette (cream).withAlpha (0.4f));
        g.setFont (gk::GrooveFonts::font (9.0f));
        g.drawText ("100 %", juce::Rectangle<float> (m.getX() + 2.0f, gainY (m, 1.0f) + 1.0f, 40.0f, 10.0f), juce::Justification::topLeft);
        g.drawText (beats ? "BEAT" : "KICK", juce::Rectangle<float> (40.0f, 10.0f).withCentre ({ kickX, m.getBottom() + 6.0f }), juce::Justification::centred);

    }

    /** The kick's tail note against the bass's (Alan: the red left when LOCKED
        is two notes drifting apart, which no rotation fixes): both, and how
        far to tune the kick (to the nearest octave of the bass). */
    juce::String tuningText (bool& inTune) const
    {
        auto& tel = proc.getDsp().getTelemetry();
        const float kickHz = tel.kickHz.load (std::memory_order_relaxed), bassHz = tel.f0Hz.load (std::memory_order_relaxed);
        inTune = true;
        if (kickHz <= 0.0f || bassHz <= 0.0f || tel.analysisReason.load (std::memory_order_relaxed) != 0)
            return {};
        double st = 12.0 * std::log2 ((double) bassHz / kickHz);
        st -= 12.0 * std::round (st / 12.0);
        const auto notes = "KICK " + num (kickHz, 0) + " Hz " + fr ("\xc2\xb7 ") + tr ("BASSE ", "BASS ") + num (bassHz, 0) + " Hz";
        inTune = std::abs (st) < 0.5;
        if (inTune)
            return notes + tr (" : accord\xc3\xa9s", ": in tune");
        const auto amount = (st > 0.0 ? "+" : fr ("\xe2\x88\x92")) + num (std::abs (st), 1);
        return notes + fr (" \xe2\x86\x92 ") + tr ("accorde le kick de ", "tune the kick ") + amount + tr (" demi-ton", " st");
    }
    void paintTuning (juce::Graphics& g, juce::Rectangle<float> m)
    {
        bool inTune = true;
        const auto text = tuningText (inTune);
        if (text.isEmpty())
            return;
        const auto font = gk::GrooveFonts::font (10.5f);
        g.setFont (font);
        const float w = juce::GlyphArrangement::getStringWidth (font, text) + 24.0f;
        const auto r = juce::Rectangle<float> (m.getRight() - 4.0f - w, m.getBottom() - 26.0f, w, 17.0f);
        g.setColour (palette (navy).withAlpha (0.88f));
        g.fillRoundedRectangle (r, 8.5f);
        g.setColour (palette (inTune ? juce::Colour (0xff3ddc84) : juce::Colour (0xffff4d4d)));
        g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ r.getX() + 10.0f, r.getCentreY() }));
        g.setColour (palette (cream).withAlpha (0.9f));
        g.drawText (text, r.withTrimmedLeft (18.0f).withTrimmedRight (6.0f), juce::Justification::centredLeft);
    }

    /** Where the kick and the bass cancel each other, as heard (Alan: "où se
        situe le problème de phase, barre rouge"): over one period of the note,
        what kick + bass weigh against the two apart; more than 2 dB lost
        there, the stretch is red (deeper red, more lost) and a red bar runs
        under it. Their real levels, not the scales they are drawn at. */
    void paintPhaseClash (juce::Graphics& g, juce::Rectangle<float> m, std::int64_t from, std::int64_t span)
    {
        const int dec = KickTelemetry::scopeDecimation, size = (int) sub.size();
        const int n = (int) (span / dec);
        if (n < 4)
            return;
        sumK.resize ((size_t) n + 1);
        sumB.resize ((size_t) n + 1);
        sumKB.resize ((size_t) n + 1);
        sumK[0] = sumB[0] = sumKB[0] = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const auto back = (endTime - (from + (std::int64_t) i * dec)) / dec;
            double k = 0.0, b = 0.0;
            if (back >= 0 && back < size - 1)
            {
                const auto at = (size_t) ((((std::int64_t) write - 1 - back) % size + size) % size);
                k = kick[at];
                b = bass[at];
            }
            sumK[(size_t) i + 1] = sumK[(size_t) i] + k * k;
            sumB[(size_t) i + 1] = sumB[(size_t) i] + b * b;
            sumKB[(size_t) i + 1] = sumKB[(size_t) i] + k * b;
        }
        const double sr = scopeRate();
        const float f0 = proc.getDsp().getTelemetry().f0Hz.load (std::memory_order_relaxed);
        const double period = juce::jlimit (0.01, 0.03, f0 > 1.0f ? 1.0 / f0 : 0.02);
        const int half = juce::jmax (2, (int) (0.5 * period * sr / dec));
        const auto red = palette (juce::Colour (0xffff4d4d));
        constexpr double clashDb = 2.0; // lost under it: barely heard, not shown
        float runStart = -1.0f, runWorst = 0.0f;
        auto flush = [&] (float x)
        {
            if (runStart < 0.0f)
                return;
            const auto r = juce::Rectangle<float> (runStart, m.getY(), x - runStart, m.getHeight());
            g.setColour (red.withAlpha (0.08f + 0.22f * runWorst));
            g.fillRect (r);
            g.setColour (red.withAlpha (0.55f + 0.45f * runWorst));
            g.fillRoundedRectangle (r.withTop (m.getBottom() - 5.0f), 2.0f);
            runStart = -1.0f;
            runWorst = 0.0f;
        };
        const int columns = juce::jmax (1, juce::roundToInt (m.getWidth()));
        for (int c = 0; c < columns; ++c)
        {
            const int i = (int) ((double) c / columns * n);
            const int a = juce::jmax (0, i - half), z = juce::jmin (n, i + half);
            const double ek = sumK[(size_t) z] - sumK[(size_t) a], eb = sumB[(size_t) z] - sumB[(size_t) a];
            const double ekb = sumKB[(size_t) z] - sumKB[(size_t) a];
            float severity = 0.0f;
            // both there (a bass far under the kick, or the other way, cancels nothing)
            if (ek > 1.0e-7 * (z - a) && eb > 1.0e-7 * (z - a) && juce::jmin (ek, eb) > 0.02 * juce::jmax (ek, eb))
            {
                const double lossDb = 10.0 * std::log10 (juce::jmax (1.0e-6, (ek + eb + 2.0 * ekb) / (ek + eb)));
                severity = (float) juce::jlimit (0.0, 1.0, (-lossDb - clashDb) / 5.0);
                if (lossDb > -clashDb)
                    severity = 0.0f;
                else
                    severity = juce::jmax (0.05f, severity);
            }
            const float x = m.getX() + (float) c;
            if (severity > 0.0f)
            {
                if (runStart < 0.0f)
                    runStart = x;
                runWorst = juce::jmax (runWorst, severity);
            }
            else
                flush (x);
        }
        flush (m.getRight());
    }

    //==========================================================================
    /** TARGET (0), OFFSET (1), SUB CUT (2), WAVE START (3): the screen explains it for a moment. */
    enum Explained { explainTarget, explainOffset, explainSubCut, explainWaveStart };
    void explain (int which, double dt)
    {
        if (which >= 0)
        {
            explainKnob = which;
            explainLeft = 1.5;
        }
        else if (explainKnob >= 0 && (explainLeft -= dt) <= 0.0)
            explainKnob = -1;
        explainTime += dt;
        if (explainKnob >= 0)
            repaint();
    }
    bool isExplaining() const noexcept { return explainKnob >= 0; }

    void paintExplanation (juce::Graphics& g, juce::Rectangle<float> b)
    {
        auto area = b.reduced (12.0f, 6.0f);
        auto plain = [] (juce::RangedAudioParameter& p) { return p.convertFrom0to1 (p.getValue()); };
        const float target = plain (proc.getTargetPhaseParameter()), offset = plain (proc.getOffsetParameter());
        const float cut = plain (proc.getSubCutoffParameter()), start = plain (proc.getWaveStartParameter());
        const float f0 = proc.getDsp().getTelemetry().f0Hz.load (std::memory_order_relaxed);
        const float hz = f0 > 1.0f ? f0 : 55.0f;
        const float pulse = 0.5f + 0.5f * (float) std::sin (explainTime * 5.0);
        const juce::String titles[] { tr ("TARGET  \xc2\xb7  le sub face au kick l\xc3\xa0 o\xc3\xb9 ils se heurtent (0 = en phase)",
                                          "TARGET  \xc2\xb7  the sub against the kick where they collide (0 = in phase)"),
                                      tr ("OFFSET  \xc2\xb7  le sub d\xc3\xa9plac\xc3\xa9 plus tard / plus t\xc3\xb4t que le kick",
                                          "OFFSET  \xc2\xb7  the sub moved later / earlier than the kick"),
                                      tr ("SUB CUT  \xc2\xb7  la note la plus haute dont le sub est verrouill\xc3\xa9",
                                          "SUB CUT  \xc2\xb7  the highest note whose sub is locked"),
                                      tr ("WAVE START  \xc2\xb7  le cycle du sub tourn\xc3\xa9, par-dessus le verrouillage",
                                          "WAVE START  \xc2\xb7  the sub's cycle turned, on top of the lock") };
        g.setColour (palette (cream).withAlpha (0.85f));
        g.setFont (gk::GrooveFonts::font (11.5f).withExtraKerningFactor (0.04f));
        g.drawText (titles[explainKnob],area.withHeight (16.0f), juce::Justification::centredLeft);
        auto m = area.withTrimmedTop (22.0f).withTrimmedBottom (18.0f);
        const float mid = m.getCentreY(), amp = m.getHeight() * 0.36f;
        const float kickX = m.getX() + m.getWidth() * 0.36f;
        const float cycle = m.getWidth() * 0.3f; // one cycle of the sub on screen
        auto sine = [&] (float phaseAtKickDeg, float shiftPx, juce::Colour c, float width, bool dashedLine)
        {
            juce::Path p;
            for (int i = 0; i <= 200; ++i)
            {
                const float x = m.getX() + m.getWidth() * (float) i / 200.0f;
                const float ph = juce::MathConstants<float>::twoPi * (x - kickX - shiftPx) / cycle + juce::degreesToRadians (phaseAtKickDeg);
                const float y = mid - amp * std::sin (ph);
                if (i == 0)
                    p.startNewSubPath (x, y);
                else
                    p.lineTo (x, y);
            }
            if (dashedLine)
            {
                juce::Path d;
                const float dashes[] { 5.0f, 4.0f };
                juce::PathStrokeType (width).createDashedStroke (d, p, dashes, 2);
                g.setColour (c);
                g.fillPath (d);
            }
            else
            {
                g.setColour (c);
                g.strokePath (p, juce::PathStrokeType (width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
        };
        auto kickMark = [&]
        {
            // the kick: its line, and a small burst that flashes like a hit
            dashed (g, kickX, m.getY(), m.getBottom(), 0.8f);
            g.setColour (palette (orange).withAlpha (0.35f + 0.65f * pulse));
            g.fillEllipse (juce::Rectangle<float> (10.0f, 10.0f).withCentre ({ kickX, m.getBottom() + 6.0f }));
            g.setColour (palette (cream).withAlpha (0.6f));
            g.setFont (gk::GrooveFonts::font (9.5f));
            g.drawText ("KICK", juce::Rectangle<float> (40.0f, 12.0f).withCentre ({ kickX + 22.0f, m.getBottom() + 6.0f }), juce::Justification::centred);
        };
        auto dial = [&] (juce::Point<float> c, float deg, const juce::String& label)
        {
            const float r = 20.0f;
            g.setColour (palette (juce::Colours::white).withAlpha (0.15f));
            g.drawEllipse (juce::Rectangle<float> (2 * r, 2 * r).withCentre (c), 2.0f);
            // 0° = the rising zero crossing: at 9 o'clock... drawn as a phasor, 0° pointing right, turning anticlockwise
            const float a = juce::degreesToRadians (deg);
            const juce::Point<float> tip (c.x + r * std::cos (a), c.y - r * std::sin (a));
            g.setColour (palette (lime));
            g.drawLine (juce::Line<float> (c, tip), 2.5f);
            g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre (tip));
            g.setColour (palette (cream));
            g.setFont (gk::GrooveFonts::font (13.0f));
            g.drawText (label, juce::Rectangle<float> (80.0f, 16.0f).withCentre ({ c.x, c.y + r + 12.0f }), juce::Justification::centred);
        };
        auto dotOnWave = [&] (float x, float phaseDeg)
        {
            const float y = mid - amp * std::sin (juce::degreesToRadians (phaseDeg));
            g.setColour (palette (cream).withAlpha (0.4f + 0.6f * pulse));
            g.fillEllipse (juce::Rectangle<float> (11.0f, 11.0f).withCentre ({ x, y }));
        };
        g.setColour (palette (juce::Colours::white).withAlpha (0.08f));
        g.drawHorizontalLine (juce::roundToInt (mid), m.getX(), m.getRight());
        g.setFont (gk::GrooveFonts::font (10.5f));
        const auto note = area.removeFromBottom (14.0f);
        switch (explainKnob)
        {
            case explainTarget:
            {
                sine (0.0f, 0.0f, palette (cream).withAlpha (0.25f), 1.2f, true); // 0°: rising through zero on the kick
                sine (target, 0.0f, palette (lime), 2.4f, false);
                kickMark();
                dotOnWave (kickX, target);
                dial ({ m.getRight() - 34.0f, m.getY() + 26.0f }, target, juce::String (juce::roundToInt (target)) + fr ("\xc2\xb0"));
                g.setColour (palette (cream).withAlpha (0.6f));
                g.drawText (tr ("pointill\xc3\xa9s : 0\xc2\xb0, en phase avec le kick o\xc3\xb9 le sub revient (l'usage)",
                                "dashed: 0\xc2\xb0, in phase with the kick where the sub comes back (the usual)"), note, juce::Justification::centredLeft);
                break;
            }
            case explainOffset:
            {
                const float pxPerMs = cycle * hz / 1000.0f;
                const float shift = juce::jlimit (-m.getWidth() * 0.3f, m.getWidth() * 0.3f, offset * pxPerMs);
                sine (target, 0.0f, palette (cream).withAlpha (0.25f), 1.2f, true); // locked, no offset
                sine (target, shift, palette (lime), 2.4f, false);
                kickMark();
                // the arrow from where it was to where it goes
                const float y = m.getY() + 8.0f;
                if (std::abs (shift) > 3.0f)
                {
                    juce::Path arrow;
                    arrow.addArrow (juce::Line<float> (kickX, y, kickX + shift, y), 2.0f, 9.0f, 9.0f);
                    g.setColour (palette (orange));
                    g.fillPath (arrow);
                }
                g.setColour (palette (cream));
                g.setFont (gk::GrooveFonts::font (13.0f));
                g.drawText ((offset >= 0.05f ? "+" : "") + num (offset, 1) + " ms " + (offset > 0.05f ? tr ("(plus tard)", "(later)") : offset < -0.05f ? tr ("(plus t\xc3\xb4t)", "(earlier)") : juce::String()),
                            juce::Rectangle<float> (150.0f, 16.0f).withCentre ({ kickX + shift * 0.5f, y + 14.0f }), juce::Justification::centred);
                g.setColour (palette (cream).withAlpha (0.6f));
                g.setFont (gk::GrooveFonts::font (10.5f));
                g.drawText (tr ("pointill\xc3\xa9s : o\xc3\xb9 le verrouillage met le sub \xc2\xb7 vert : d\xc3\xa9plac\xc3\xa9 par OFFSET (",
                                "dashed: where the lock puts the sub \xc2\xb7 lime: moved by OFFSET (") + num (hz, 0) + " Hz)", note, juce::Justification::centredLeft);
                break;
            }
            case explainSubCut:
            {
                // a frequency axis 20..500 Hz (log): what is locked, the cut, the note now
                auto xOf = [&] (float f) { return m.getX() + m.getWidth() * std::log (f / 20.0f) / std::log (500.0f / 20.0f); };
                const float base = m.getBottom() - 14.0f, top = m.getY() + 10.0f;
                juce::Path resp;
                for (int i = 0; i <= 160; ++i)
                {
                    const float f = 20.0f * std::pow (25.0f, (float) i / 160.0f);
                    const float level = f <= cut ? 1.0f : juce::jmax (0.0f, 1.0f - (f - cut) / 180.0f);
                    const float x = xOf (f), y = base - (base - top) * level;
                    if (i == 0)
                        resp.startNewSubPath (x, y);
                    else
                        resp.lineTo (x, y);
                }
                juce::Path fill (resp);
                fill.lineTo (xOf (500.0f), base);
                fill.lineTo (xOf (20.0f), base);
                fill.closeSubPath();
                g.setColour (palette (lime).withAlpha (0.18f));
                g.fillPath (fill);
                g.setColour (palette (lime));
                g.strokePath (resp, juce::PathStrokeType (2.2f));
                g.setColour (palette (juce::Colours::white).withAlpha (0.25f));
                g.drawHorizontalLine (juce::roundToInt (base), m.getX(), m.getRight());
                g.setFont (gk::GrooveFonts::font (9.5f));
                for (float f : { 20.0f, 50.0f, 100.0f, 200.0f, 500.0f })
                {
                    g.setColour (palette (cream).withAlpha (0.5f));
                    g.drawText (juce::String (juce::roundToInt (f)), juce::Rectangle<float> (30.0f, 12.0f).withCentre ({ juce::jlimit (m.getX() + 10.0f, m.getRight() - 10.0f, xOf (f)), base + 8.0f }),
                                juce::Justification::centred);
                }
                dashed (g, xOf (cut), top, base, 0.8f);
                g.setColour (palette (cream));
                g.setFont (gk::GrooveFonts::font (13.0f));
                g.drawText ("SUB CUT " + juce::String (juce::roundToInt (cut)) + " Hz", juce::Rectangle<float> (130.0f, 16.0f).withCentre ({ xOf (cut), top - 2.0f }), juce::Justification::centred);
                if (f0 > 1.0f)
                {
                    const bool locked = f0 <= cut * 1.05f;
                    const float x = xOf (juce::jlimit (20.0f, 500.0f, f0));
                    g.setColour (palette (locked ? juce::Colour (0xff3ddc84) : juce::Colour (0xffff4d4d)).withAlpha (0.5f + 0.5f * pulse));
                    g.fillEllipse (juce::Rectangle<float> (12.0f, 12.0f).withCentre ({ x, base - (base - top) * 0.5f }));
                    g.setFont (gk::GrooveFonts::font (11.0f));
                    g.drawText (tr ("ta note ", "your note ") + num (f0, 0) + tr (" Hz : ", " Hz: ")
                                    + (locked ? tr ("verrouill\xc3\xa9" "e", "locked") : tr ("non verrouill\xc3\xa9" "e", "above: not locked")),
                                juce::Rectangle<float> (170.0f, 14.0f).withCentre ({ juce::jlimit (m.getX() + 85.0f, m.getRight() - 85.0f, x), base - (base - top) * 0.5f - 16.0f }),
                                juce::Justification::centred);
                }
                g.setColour (palette (cream).withAlpha (0.6f));
                g.setFont (gk::GrooveFonts::font (10.5f));
                g.drawText (tr ("seule la fondamentale sous la coupure tourne, le reste est intact",
                                "only the fundamental under the cut is turned, the rest is never touched"), note, juce::Justification::centredLeft);
                break;
            }
            case explainWaveStart:
            default:
            {
                // the cycle turned by WAVE START, on top of the lock: the dashed one without it
                sine (target, 0.0f, palette (cream).withAlpha (0.25f), 1.2f, true);
                sine (target - start, 0.0f, palette (lime), 2.4f, false);
                kickMark();
                dotOnWave (kickX, target - start);
                dial ({ m.getRight() - 34.0f, m.getY() + 26.0f }, -start, juce::String (juce::roundToInt (start)) + fr ("\xc2\xb0"));
                g.setColour (palette (cream).withAlpha (0.6f));
                g.drawText (tr ("pointill\xc3\xa9s : sans \xc2\xb7 marche m\xc3\xaame sans LOCK : une couleur, pas un correctif",
                                "dashed: without it \xc2\xb7 works with LOCK off too: a colour, not a fix"), note, juce::Justification::centredLeft);
                break;
            }
        }
    }

    //==========================================================================
    void mouseMove (const juce::MouseEvent& e) override
    {
        const int h = hitTestCurve (e.position);
        if (h != hover)
        {
            hover = h;
            setMouseCursor (h >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
            repaint();
        }
    }
    void mouseExit (const juce::MouseEvent&) override
    {
        hover = -1;
        repaint();
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
        {
            showPresets();
            return;
        }
        dragging = hitTestCurve (e.position);
        if (dragging < 0)
            return;
        edit = startEditing();
        lastY = e.position.y;
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging < 0)
            return;
        const auto m = mainArea();
        const float fine = e.mods.isShiftDown() ? 0.2f : 1.0f;
        if (dragging >= handleBase)
        {
            // bend the segment: up = rises fast (negative tension)
            auto& n = edit[(size_t) (dragging - handleBase)];
            const float dir = edit[(size_t) (dragging - handleBase) + 1].y >= n.y ? 1.0f : -1.0f;
            n.tension = juce::jlimit (-12.0f, 12.0f, n.tension + dir * (e.position.y - lastY) * 0.08f * fine);
            lastY = e.position.y;
        }
        else
        {
            auto& n = edit[(size_t) dragging];
            const bool end = dragging == 0 || dragging == (int) edit.size() - 1;
            if (! end)
            {
                const float lo = edit[(size_t) dragging - 1].x + 0.005f, hi = edit[(size_t) dragging + 1].x - 0.005f;
                n.x = juce::jlimit (lo, hi, xFromCurve (m, e.position.x));
            }
            n.y = juce::jlimit (0.0f, 1.0f, yFromGain (m, e.position.y));
        }
        proc.setCustomCurve (edit);
        repaint();
    }

    void mouseUp (const juce::MouseEvent&) override { dragging = -1; }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int h = hitTestCurve (e.position);
        edit = startEditing();
        if (h >= 0 && h < handleBase)
        {
            if (h > 0 && h < (int) edit.size() - 1) // the ends stay
                edit.erase (edit.begin() + h);
        }
        else if (h >= handleBase)
            edit[(size_t) (h - handleBase)].tension = 0.0f; // straight again
        else if ((int) edit.size() < KickLockDsp::maxCurveNodes)
        {
            const auto m = mainArea();
            const float x = xFromCurve (m, e.position.x);
            if (x > 0.0f && x < 1.0f)
            {
                Node n { x, juce::jlimit (0.0f, 1.0f, yFromGain (m, e.position.y)), 0.0f };
                edit.insert (std::upper_bound (edit.begin(), edit.end(), n, [] (const Node& a, const Node& b) { return a.x < b.x; }), n);
            }
        }
        proc.setCustomCurve (edit);
        hover = -1;
        repaint();
    }

private:
    static constexpr int handleBase = 1000;
    static int handleId (int segment) noexcept { return handleBase + segment; }

    void resizeRings (int size)
    {
        sub.assign ((size_t) juce::jmax (1, size), 0.0f);
        kick.assign (sub.size(), 0.0f);
        bass.assign (sub.size(), 0.0f);
    }
    double scopeRate() const noexcept { return juce::jmax (1000.0, proc.getDsp().getTelemetry().sampleRate.load (std::memory_order_relaxed)); }
    /** The latest kick heard entirely over the window, still in the rings (-1: none). */
    std::int64_t findShown (const std::array<std::int64_t, 4>& ks, std::int64_t end, int size) const
    {
        const double beat = 60.0 / bpmNow(), sr = scopeRate();
        const auto pre = (std::int64_t) (preBeats * beat * sr), span = (std::int64_t) ((preBeats + windowBeats()) * beat * sr);
        for (auto k : ks)
            if (k >= 0 && k - pre + span <= end && end - (k - pre) < (std::int64_t) (size - 2) * KickTelemetry::scopeDecimation)
                return k;
        return -1;
    }

    juce::Rectangle<float> mainArea() const { return getLocalBounds().toFloat().reduced (10.0f, 0.0f).withTrimmedTop (22.0f).withTrimmedBottom (14.0f); }
    double bpmNow() const { return juce::jmax (40.0, (double) proc.getFeatures().bpm.load (std::memory_order_relaxed)); }
    double windowBeats() const { return juce::jmax (1.0, releaseBeatsNow()); }
    juce::String tuningKey() const
    {
        bool inTune = true;
        return tuningText (inTune);
    }
    /** The release in beats: FOLLOW's measured kick length, else RELEASE. */
    double releaseBeatsNow() const
    {
        if (proc.getFollowParameter().get())
            if (const float ms = proc.getDsp().getTelemetry().kickLengthMs.load (std::memory_order_relaxed); ms > 0.0f)
                return (double) ms / 1000.0 / (60.0 / bpmNow());
        return KickLockDsp::releaseBeats (proc.getReleaseParameter().getIndex());
    }
    juce::String releaseLabel() const
    {
        if (! proc.getFollowParameter().get())
            return "RELEASE " + proc.getReleaseParameter().getCurrentChoiceName();
        const float ms = proc.getDsp().getTelemetry().kickLengthMs.load (std::memory_order_relaxed);
        return ms > 0.0f ? "FOLLOW " + juce::String (juce::roundToInt (ms)) + " ms" : tr ("FOLLOW (en attente d'un kick)", "FOLLOW (waiting for a kick)");
    }
    juce::String beatsLabel() const
    {
        // what the lime wave is: the sub (phase analysis on) or the whole track (a plain sidechain)
        const bool whole = ! proc.getPhaseParameter().get() || proc.getDsp().getTelemetry().analysisReason.load (std::memory_order_relaxed) != 0;
        return tr ("1 temps \xc2\xb7 courbe = ", "1 beat \xc2\xb7 curve = ") + releaseLabel() + (whole ? tr (" \xc2\xb7 signal entier", " \xc2\xb7 full signal") : fr (" \xc2\xb7 sub"));
    }

    float curveX (juce::Rectangle<float> m, float x) const
    {
        const double total = preBeats + windowBeats(), rel = releaseBeatsNow();
        return m.getX() + (float) ((preBeats + x * rel) / total) * m.getWidth();
    }
    float xFromCurve (juce::Rectangle<float> m, float px) const
    {
        const double total = preBeats + windowBeats(), rel = releaseBeatsNow();
        return (float) juce::jlimit (0.0, 1.0, (((double) (px - m.getX()) / m.getWidth()) * total - preBeats) / rel);
    }
    static float gainY (juce::Rectangle<float> m, float gain) { return m.getBottom() - 4.0f - gain * (m.getHeight() - 10.0f); }
    static float yFromGain (juce::Rectangle<float> m, float y) { return (m.getBottom() - 4.0f - y) / (m.getHeight() - 10.0f); }
    juce::Point<float> nodePos (juce::Rectangle<float> m, const Node& n) const { return { curveX (m, n.x), gainY (m, n.y) }; }
    juce::Point<float> handlePos (juce::Rectangle<float> m, const std::vector<Node>& n, int seg) const
    {
        const float x = 0.5f * (n[(size_t) seg].x + n[(size_t) seg + 1].x);
        return { curveX (m, x), gainY (m, KickLockDsp::evalCurve (n, x)) };
    }

    int hitTestCurve (juce::Point<float> p) const
    {
        const auto m = mainArea();
        const auto nodes = proc.curveFor (proc.getShapeParameter().getIndex());
        for (size_t i = 0; i < nodes.size(); ++i)
            if (p.getDistanceFrom (nodePos (m, nodes[i])) < 9.0f)
                return (int) i;
        for (size_t i = 0; i + 1 < nodes.size(); ++i)
            if (p.getDistanceFrom (handlePos (m, nodes, (int) i)) < 7.0f)
                return handleId ((int) i);
        return -1;
    }

    /** Editing a preset turns it into the custom curve (SHAPE = Custom). */
    std::vector<Node> startEditing()
    {
        auto& shapeParam = proc.getShapeParameter();
        const int current = shapeParam.getIndex();
        if (current != KickLockDsp::custom)
        {
            proc.setCustomCurve (proc.curveFor (current));
            shapeParam.beginChangeGesture();
            shapeParam.setValueNotifyingHost (shapeParam.convertTo0to1 ((float) KickLockDsp::custom));
            shapeParam.endChangeGesture();
        }
        return proc.getCustomCurve();
    }

    void showPresets()
    {
        juce::PopupMenu menu;
        menu.addSectionHeader (tr ("Courbe de ducking", "Ducking curve"));
        const char* names[] { "Exponential", "Linear", "S-curve", "Bounce" };
        for (int s = 0; s < 4; ++s)
            menu.addItem (names[s], [this, s]
                          {
                              auto& shapeParam = proc.getShapeParameter();
                              proc.setCustomCurve (KickLockDsp::presetCurve (s));
                              shapeParam.beginChangeGesture();
                              shapeParam.setValueNotifyingHost (shapeParam.convertTo0to1 ((float) KickLockDsp::custom));
                              shapeParam.endChangeGesture();
                              repaint();
                          });
        menu.addSeparator();
        menu.addItem (tr ("Enregistrer la courbe...", "Save curve..."), [this] { saveCurve(); });
        menu.addItem (tr ("Charger une courbe...", "Load curve..."), [this] { loadCurve(); });
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
    }

    // the curve as a file, ~/Music/Kick Lock/Curves (async choosers: no modal loop in a plug-in)
    void saveCurve()
    {
        const auto folder = KickLockProcessor::curvesFolder();
        (void) folder.createDirectory();
        const auto nodes = proc.curveFor (proc.getShapeParameter().getIndex()); // (what is shown: a preset too)
        chooser = std::make_unique<juce::FileChooser> (tr ("Enregistrer la courbe de ducking", "Save the ducking curve"),folder.getChildFile ("Curve.json"), "*.json");
        juce::Component::SafePointer<Scope> safe (this);
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                              [safe, nodes] (const juce::FileChooser& fc)
                              {
                                  auto file = fc.getResult();
                                  if (file == juce::File())
                                      return;
                                  if (! file.hasFileExtension ("json"))
                                      file = file.withFileExtension ("json");
                                  if (! file.replaceWithText (KickLockProcessor::curveToJson (nodes)) && safe != nullptr)
                                      juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Kick Lock", tr ("Impossible d'\xc3\xa9" "crire ", "Could not write ") + file.getFullPathName());
                              });
    }

    void loadCurve()
    {
        const auto folder = KickLockProcessor::curvesFolder();
        chooser = std::make_unique<juce::FileChooser> (tr ("Charger une courbe de ducking", "Load a ducking curve"),folder.isDirectory() ? folder : juce::File(), "*.json");
        juce::Component::SafePointer<Scope> safe (this);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [safe] (const juce::FileChooser& fc)
                              {
                                  const auto file = fc.getResult();
                                  if (safe == nullptr || ! file.existsAsFile())
                                      return;
                                  if (safe->proc.loadCurve (file.loadFileAsString()))
                                      safe->repaint();
                                  else
                                      juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Kick Lock", file.getFileName() + tr (" n'est pas une courbe Kick Lock", " is not a Kick Lock curve"));
                              });
    }

    void dashed (juce::Graphics& g, float x, float y0, float y1, float alpha)
    {
        juce::Path line, out;
        line.startNewSubPath (x, y0);
        line.lineTo (x, y1);
        const float dashes[] { 4.0f, 4.0f };
        juce::PathStrokeType (1.2f).createDashedStroke (out, line, dashes, 2);
        g.setColour (palette (juce::Colours::white).withAlpha (alpha));
        g.fillPath (out);
    }

    KickLockProcessor& proc;
    const gk::Palette& palette;
    std::vector<float> sub, kick, bass;
    std::vector<double> sumK, sumB, sumKB; // the phase clash's prefix sums (kept between frames: no allocation)
    int write = 0;
    std::int64_t endTime = 0;
    std::array<std::int64_t, 4> kicks { -1, -1, -1, -1 };
    juce::Path curvePath, wavePath;
    int explainKnob = -1;
    double explainLeft = 0.0, explainTime = 0.0;
    std::vector<Node> edit;
    int hover = -1, dragging = -1;
    float lastY = 0.0f;
    juce::String shownKey;
    bool dirty = true;
    double lastPaint = 0.0;
    int paints = 0;
    std::unique_ptr<juce::FileChooser> chooser;
};

//==============================================================================
class KickLockEditor::MetricsBar final : public juce::Component
{
public:
    MetricsBar (KickLockProcessor& p, const gk::Palette& pal) : proc (p), palette (pal)
    {
        showReset();
        reset.onClick = [this]
        {
            if (undoUntil > 0.0)
            {
                proc.undoReset();
                showReset();
                return;
            }
            proc.resetAllToDefaults();
            // for a moment, the button takes it back (the custom curve was lost for good)
            undoUntil = juce::Time::getMillisecondCounterHiRes() + undoSeconds * 1000.0;
            reset.setButtonText (tr ("Annuler", "Undo reset"));
            reset.setTooltip (tr ("Remet chaque r\xc3\xa9glage et la courbe perso comme avant la r\xc3\xa9initialisation",
                                  "Puts back every setting and the custom curve as they were before Reset"));
            reset.repaint();
        };
        addAndMakeVisible (reset);
    }

    static constexpr double undoSeconds = 10.0;

    void showReset()
    {
        undoUntil = 0.0;
        reset.setButtonText (tr ("R\xc3\xa9initialiser", "Reset"));
        reset.setTooltip (tr ("Chaque r\xc3\xa9glage revient \xc3\xa0 sa valeur par d\xc3\xa9" "faut, la courbe perso aussi (TRIGGER et LINK restent) ; "
                              "le bouton propose ensuite de l'annuler pendant 10 s",
                              "Every setting back to its default, the custom curve too (TRIGGER and LINK stay); "
                              "the button then offers to undo it for 10 s"));
        reset.repaint();
    }

    void update()
    {
        if (undoUntil > 0.0 && (juce::Time::getMillisecondCounterHiRes() > undoUntil || ! proc.canUndoReset()))
        {
            proc.forgetReset();
            showReset();
        }
        auto& tel = proc.getDsp().getTelemetry();
        const int st = tel.status.load (std::memory_order_relaxed);
        const bool measuring = st != (int) Status::noKick && st != (int) Status::weakSub && st != (int) Status::ducking;
        const double sr = juce::jmax (1.0, tel.sampleRate.load (std::memory_order_relaxed));
        const float f0 = tel.f0Hz.load (std::memory_order_relaxed);
        const auto dot = fr ("  \xc2\xb7  ");
        juce::String t;
        t << tr ("erreur ", "error ") << (measuring ? num (tel.phaseErrorDeg.load (std::memory_order_relaxed), 1) + fr ("\xc2\xb0") : juce::String ("--")) << dot
          << tr ("confiance ", "confidence ") << (measuring ? num (tel.phaseConfidence.load (std::memory_order_relaxed), 2) : juce::String ("--")) << dot
          << tr ("kick \xc3\xa0 la collision ", "kick at collision ") << (measuring ? num (tel.kickPhaseDeg.load (std::memory_order_relaxed), 0) + fr ("\xc2\xb0") : juce::String ("--")) << dot
          << tr ("somme mono ", "mono sum ") << fr ("\xe2\x88\x92") << num (tel.monoSumLossDb.load (std::memory_order_relaxed), 1) << " dB" << dot
          << "f0 " << (f0 > 1.0f ? num (f0, 1) + " Hz" : juce::String ("--")) << dot
          << (tel.linkSlot.load (std::memory_order_relaxed) >= 0
              ? "link " + proc.getLinkChannelParameter().getCurrentChoiceName() + ": " + proc.getDsp().linkName() + " (" + juce::String (tel.linkKicks.load (std::memory_order_relaxed)) + " kicks)"
                    + (proc.getDsp().linkSendersOnChannel() > 1 ? " (" + juce::String (proc.getDsp().linkSendersOnChannel()) + tr (" Sends dessus !)", " Sends on it!)") : juce::String())
                    + (proc.getDsp().linkLateKicks() > 0 ? tr (" (kicks en retard : ", " (late kicks: ") + juce::String (proc.getDsp().linkLateKicks()) + ")" : juce::String()) + dot
              : juce::String())
          << tr ("latence ", "latency ")
          << num (1000.0 * proc.getLatencySamples() / sr, 0) << " ms";
        if (t != text)
        {
            text = t;
            repaint();
        }
    }

    void resized() override { reset.setBounds (getWidth() - 136, 8, 106, 24); }

    void paint (juce::Graphics& g) override
    {
        g.setColour (palette (juce::Colours::black).withAlpha (0.25f));
        g.fillRect (getLocalBounds().toFloat().withTrimmedTop (2.0f));
        g.setColour (palette (cream).withAlpha (0.7f));
        g.setFont (gk::GrooveFonts::font (11.5f));
        g.drawFittedText (text, getLocalBounds().withTrimmedLeft (14).withTrimmedRight (146), juce::Justification::centredLeft, 1, 0.85f);
    }

private:
    class ResetButton final : public juce::Button
    {
    public:
        explicit ResetButton (const gk::Palette& p) : juce::Button ("Reset"), palette (p) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const auto b = getLocalBounds().toFloat().reduced (1.0f).translated (0.0f, down ? 1.0f : 0.0f);
            g.setColour (palette (palette.surface).withMultipliedBrightness (over ? 1.25f : 1.0f));
            g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
            g.setColour (palette (palette.outline));
            g.drawRoundedRectangle (b, b.getHeight() * 0.5f, 1.5f);
            g.setColour (palette (cream));
            g.setFont (gk::GrooveFonts::font (11.5f));
            g.drawText (getButtonText(), b, juce::Justification::centred);
        }

    private:
        const gk::Palette& palette;
    };

    KickLockProcessor& proc;
    const gk::Palette& palette;
    ResetButton reset { palette };
    juce::String text;
    double undoUntil = 0.0; // > 0: the button is "Undo reset" until then
};

//==============================================================================
/** LOCK: a pill with a padlock, lit lime when the phase lock is on. */
/** LIVE / PRECISE: the engine (a toggle pill in the title bar). */
class KickLockEditor::EnginePill final : public juce::Button
{
public:
    explicit EnginePill (const gk::Palette& p) : juce::Button ("Engine"), palette (p)
    {
        setClickingTogglesState (true);
        setTitle ("Precise");
        setTooltip (engineTip());
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const bool on = getToggleState();
        const auto b = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (on ? palette (lime) : palette (juce::Colour (0xff121318)).withAlpha (0.85f));
        g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
        if (over)
        {
            g.setColour (juce::Colours::white.withAlpha (0.1f));
            g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
        }
        g.setColour (on ? palette (palette.outline) : palette (lime).withAlpha (0.7f));
        g.drawRoundedRectangle (b, b.getHeight() * 0.5f, 1.5f);
        // the word, and under it the latency it costs (the host compensates it)
        g.setFont (gk::GrooveFonts::font (12.5f).withExtraKerningFactor (0.08f));
        g.drawText (on ? "PRECISE" : "LIVE", b.withTrimmedBottom (b.getHeight() * 0.36f).translated (0.0f, 1.5f), juce::Justification::centredBottom);
        g.setFont (gk::GrooveFonts::font (9.0f));
        g.drawText (latency, b.withTrimmedTop (b.getHeight() * 0.62f).translated (0.0f, -1.5f), juce::Justification::centredTop);
    }

    void setLatency (const juce::String& text)
    {
        if (text != latency)
        {
            latency = text;
            repaint();
        }
    }

private:
    const gk::Palette& palette;
    juce::String latency;
};

/** FOLLOW, under RELEASE: the ducking's release is the kick's own length. */
class KickLockEditor::FollowButton final : public juce::Button
{
public:
    explicit FollowButton (const gk::Palette& p) : juce::Button ("Follow"), palette (p)
    {
        setClickingTogglesState (true);
        setTitle ("Follow kick length");
        setTooltip (followTip());
        setWantsKeyboardFocus (true);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const bool on = getToggleState();
        const auto b = getLocalBounds().toFloat().reduced (2.0f).translated (0.0f, down ? 1.0f : 0.0f);
        if (on)
            g.setGradientFill (juce::ColourGradient (palette (orange), b.getX(), b.getY(), palette (orange).darker (0.35f), b.getRight(), b.getBottom(), false));
        else
            g.setColour (palette (palette.surface));
        g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
        if (over)
        {
            g.setColour (juce::Colours::white.withAlpha (0.12f));
            g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
        }
        g.setColour (palette (palette.outline));
        g.drawRoundedRectangle (b, b.getHeight() * 0.5f, 2.0f);
        g.setColour (on ? palette (palette.outline) : palette (cream).withAlpha (0.75f));
        g.setFont (gk::GrooveFonts::font (12.5f).withExtraKerningFactor (0.08f));
        g.drawText ("FOLLOW", b, juce::Justification::centred);
    }

private:
    const gk::Palette& palette;
};

class KickLockEditor::LockButton final : public juce::Button
{
public:
    explicit LockButton (const gk::Palette& p, bool phaseIcon = false) : juce::Button (phaseIcon ? "Phase" : "Lock"), palette (p), phase (phaseIcon)
    {
        setClickingTogglesState (true);
        setTitle (phaseIcon ? "Phase analysis" : "Lock");
        setTooltip (phaseIcon ? tr ("PHASE : analyse la phase du sub \xc3\xa0 chaque kick (n\xc3\xa9" "cessaire \xc3\xa0 LOCK). Coup\xc3\xa9 : le ducking seul, sans analyse "
                                    "(pour un pad, un synth...). Se coupe tout seul quand il n'y a pas de basse ou pas de kick entendu.",
                                    "PHASE: analyses the sub's phase at each kick (needed by LOCK). Off: the ducking alone, no analysis "
                                    "(for a pad, a synth...). Off by itself when there is no bass or no kick heard.")
                              : lockTip());
        setWantsKeyboardFocus (true);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const bool on = getToggleState();
        const auto b = getLocalBounds().toFloat().reduced (2.0f).translated (0.0f, down ? 1.0f : 0.0f);
        if (on)
            g.setGradientFill (juce::ColourGradient (palette (lime), b.getX(), b.getY(), palette (limeDeep), b.getRight(), b.getBottom(), false));
        else
            g.setColour (palette (palette.surface));
        g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
        if (over)
        {
            g.setColour (juce::Colours::white.withAlpha (0.12f));
            g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
        }
        g.setColour (palette (palette.outline));
        g.drawRoundedRectangle (b, b.getHeight() * 0.5f, 2.0f);
        const float alpha = isEnabled() ? 1.0f : 0.35f;
        if (phase)
        {
            // a sine
            const auto ink = on ? palette (palette.outline) : palette (cream).withAlpha (0.6f * alpha);
            const float cx = b.getX() + b.getHeight() * 0.62f, cy = b.getCentreY(), w = b.getHeight() * 0.5f, h = b.getHeight() * 0.18f;
            juce::Path sine;
            for (int i = 0; i <= 24; ++i)
            {
                const float x = cx - w * 0.5f + w * (float) i / 24.0f, y = cy - h * std::sin (juce::MathConstants<float>::twoPi * (float) i / 24.0f);
                if (i == 0)
                    sine.startNewSubPath (x, y);
                else
                    sine.lineTo (x, y);
            }
            g.setColour (ink);
            g.strokePath (sine, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (on ? palette (palette.outline) : palette (cream).withAlpha (0.75f * alpha));
            g.setFont (gk::GrooveFonts::font (16.0f).withExtraKerningFactor (0.08f));
            g.drawText ("PHASE", b.withTrimmedLeft (b.getHeight() * 1.05f), juce::Justification::centredLeft);
            return;
        }
        // padlock: body + shackle (open when off)
        const float s = b.getHeight() * 0.42f;
        const auto body = juce::Rectangle<float> (s, s * 0.78f).withCentre ({ b.getX() + b.getHeight() * 0.62f, b.getCentreY() + s * 0.22f });
        juce::Path shackle;
        const float lift = on ? 0.0f : s * 0.22f;
        shackle.addCentredArc (body.getCentreX(), body.getY() - lift, s * 0.3f, s * 0.36f, 0.0f, -juce::MathConstants<float>::halfPi,
                               juce::MathConstants<float>::halfPi, true);
        const auto ink = on ? palette (palette.outline) : palette (cream).withAlpha (0.6f * alpha);
        g.setColour (ink);
        g.strokePath (shackle, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.fillRoundedRectangle (body, 2.0f);
        g.setColour (on ? palette (palette.outline) : palette (cream).withAlpha (0.75f * alpha));
        g.setFont (gk::GrooveFonts::font (16.0f).withExtraKerningFactor (0.08f));
        g.drawText ("LOCK", b.withTrimmedLeft (b.getHeight() * 1.05f), juce::Justification::centredLeft);
    }

private:
    const gk::Palette& palette;
    bool phase = false;
};

//==============================================================================
gk::Palette KickLockEditor::makePalette()
{
    gk::Palette p;
    p.background = juce::Colour (0xff35382f); // the suite's charcoal, a touch of Phaze's green
    p.backgroundEdge = juce::Colour (0xff1a1c17);
    p.surface = juce::Colour (0xff454b3c);
    p.outline = juce::Colour (0xff141414);
    p.text = cream;
    p.accent = lime;
    p.beret = lime; // power button, credit
    p.track = juce::Colours::white.withAlpha (0.12f);
    p.pointer = juce::Colour (0xff17171a);
    p.plaque = cream;
    p.arcStops = { lime, limeDeep };                 // MIX: lime → deep green
    p.knobBands = { lime, limeDeep, lime, limeDeep }; // the drum's shell
    p.pulse = orange;
    p.arrowLeft = lime;
    p.arrowRight = limeDeep;
    p.lowLabel = cream;                    // DRY
    p.highLabel = lime;                    // WET
    return p;
}

KickLockEditor::KickLockEditor (KickLockProcessor& p)
    : OneKnobEditor (p, makePalette(), KL_PRODUCT_NAME,
                     [&p] (gk::AudioFeatures&, const gk::Palette& palette) { return std::make_unique<PhazeMascot> (p, palette); }),
      proc (p)
{
    auto& pal = getPalette();
    setBackgroundCached (true);

    auto panels = std::make_unique<Panels> (pal);
    addToCanvas (*panels, { 0, 0, getBaseWidth(), getBaseHeight() });
    panels->toBack();
    panelsHolder = std::move (panels);

    placeMascotAndKnob ({ 26, 196, 150, 172 }, juce::Rectangle<int> (176, 176).withCentre ({ 391, 352 }));

    status = std::make_unique<StatusPill> (p, pal);
    addToCanvas (*status, { 542, 17, 132, 28 }); // (left of the "?" guide button)
    engine = std::make_unique<EnginePill> (pal);
    engineAttachment = std::make_unique<juce::ButtonParameterAttachment> (proc.getPreciseParameter(), *engine);
    // (under LOCK, where MODE was: Hold / Transition is gone, Alan)
    addToCanvas (*engine, { 488, 350, 86, 26 });
    // under it: PRECISE's latency, how much of the collision it sees ahead
    precisionSel = std::make_unique<gk::ChoiceSelector> (p.getPrecisionParameter(), "PRECISION", lime, pal);
    precisionSel->setTooltip (precisionTip());
    addToCanvas (*precisionSel, { 488, 380, 86, 38 });
    gauge = std::make_unique<PhaseGauge> (p, pal);
    addToCanvas (*gauge, { 10, 70, 182, 104 });
    scope = std::make_unique<Scope> (p, pal);
    addToCanvas (*scope, { 204, 66, 374, 202 });
    metrics = std::make_unique<MetricsBar> (p, pal);
    addToCanvas (*metrics, { 0, 440, getBaseWidth(), 40 });

    // next to MIX: the kick threshold (left), LOCK and its MODE (right)
    lockButton = std::make_unique<LockButton> (pal);
    lockAttachment = std::make_unique<juce::ButtonParameterAttachment> (proc.getLockParameter(), *lockButton);
    addToCanvas (*lockButton, { 488, 314, 86, 32 });
    phaseButton = std::make_unique<LockButton> (pal, true);
    phaseAttachment = std::make_unique<juce::ButtonParameterAttachment> (proc.getPhaseParameter(), *phaseButton);
    addToCanvas (*phaseButton, { 488, 278, 86, 32 });

    trigger = std::make_unique<gk::ChoiceSelector> (p.getTriggerParameter(), "TRIGGER", orange, pal);
    trigger->setTooltip (tr ("Auto : les kicks de Kick Lock Send sur le m\xc3\xaame num\xc3\xa9ro LINK (mets-le sur la piste du kick), sinon les temps de l'h\xc3\xb4te. "
                             "Link : Kick Lock Send seulement. Beat : le tempo seulement. Sidechain : le routage sidechain de l'h\xc3\xb4te seulement.",
                             "Auto: the kicks of Kick Lock Send on the same LINK number (put it on the kick's track), else the host's beats. "
                             "Link: Kick Lock Send only. Beat: the tempo only. Sidechain: the host's sidechain routing only."));
    addToCanvas (*trigger, { 210, 280, 84, 38 });
    linkSel = std::make_unique<gk::ChoiceSelector> (p.getLinkChannelParameter(), "LINK", lime, pal);
    linkSel->setTooltip (linkTip());
    addToCanvas (*linkSel, { 210, 322, 84, 38 });

    // under Phaze: the bass's low end made mono (the bottom bar measures the
    // loss in mono; this cures it)
    monoSel = std::make_unique<gk::ChoiceSelector> (p.getMonoBelowParameter(), "MONO BELOW", lime, pal);
    monoSel->setTooltip (tr ("Rend la basse mono sous cette fr\xc3\xa9quence (enti\xc3\xa8rement en dessous, en douceur jusqu'\xc3\xa0 ~180 Hz au-dessus), sans d\xc3\xa9phasage : "
                             "la st\xc3\xa9r\xc3\xa9o des aigus reste intacte. Les clubs et les t\xc3\xa9l\xc3\xa9phones jouent le grave en mono.",
                             "Makes the bass mono under this frequency (fully below it, gently up to ~180 Hz above), with no phase shift: "
                             "the stereo of the highs untouched. Clubs and phones play the low end in mono."));
    addToCanvas (*monoSel, { 51, 386, 100, 38 });

    // the right column: ducking shape, release, the lock's settings, depth
    shape = std::make_unique<gk::ChoiceSelector> (p.getShapeParameter(), "SHAPE", orange, pal);
    release = std::make_unique<gk::ChoiceSelector> (p.getReleaseParameter(), "RELEASE", orange, pal);
    shape->setDisplayNames ({ "Expo", "Linear", "S-curve", "Bounce", "Custom" });
    addToCanvas (*shape, { 590, 274, 78, 38 });
    addToCanvas (*release, { 672, 274, 78, 38 });
    followButton = std::make_unique<FollowButton> (pal);
    followAttachment = std::make_unique<juce::ButtonParameterAttachment> (proc.getFollowParameter(), *followButton);
    addToCanvas (*followButton, { 672, 314, 78, 24 });
    duckSel = std::make_unique<gk::ChoiceSelector> (p.getDuckBelowParameter(), "DUCK BELOW", orange, pal);
    duckSel->setTooltip (duckBelowTip());
    addToCanvas (*duckSel, { 672, 356, 78, 38 });
    struct K { juce::RangedAudioParameter& param; const char* caption; juce::Colour colour; juce::Rectangle<int> at; };
    const K ks[] {
        { p.getTargetPhaseParameter(), "TARGET", lime, { 596, 76, 64, 68 } },
        { p.getOffsetParameter(), "OFFSET", lime, { 680, 76, 64, 68 } },
        { p.getSubCutoffParameter(), "SUB CUT", limeDeep.brighter (0.3f), { 596, 160, 64, 68 } },
        { p.getWaveStartParameter(), "WAVE START", limeDeep.brighter (0.3f), { 680, 160, 64, 68 } },
        { p.getDepthParameter(), "DEPTH", orange, { 598, 344, 64, 68 } },
        { p.getThresholdParameter(), "THRESHOLD", orange, { 222, 364, 64, 68 } },
    };
    for (const auto& k : ks)
    {
        knobs.push_back (std::make_unique<gk::SmallKnob> (k.param, pal, k.caption, k.colour));
        addToCanvas (*knobs.back(), k.at);
    }
    editorTick (0.0);
}

KickLockEditor::~KickLockEditor() = default;

void KickLockEditor::setPreviewExplanation (int which)
{
    scope->explain (which, 0.0);
    scope->repaint();
}

void KickLockEditor::setPreviewStatus (int st, int kicks)
{
    previewStatus = st;
    if (auto* m = dynamic_cast<PhazeMascot*> (&getMascot()))
        m->setPreview (st, kicks);
    snapForSnapshot();
}

void KickLockEditor::editorTick (double dt)
{
    const bool snap = dt <= 0.0;
    if (status == nullptr)
        return;
    status->update (previewStatus);
    gauge->update (previewStatus, snap);
    // LOCK needs the phase analysis
    const bool phaseOn = proc.getPhaseParameter().get(), preciseOn = proc.getPreciseParameter().get();
    if (lockButton->isEnabled() != phaseOn || ! tooltipsSet)
    {
        lockButton->setEnabled (phaseOn);
        engine->setEnabled (phaseOn);
        // greyed out: the tooltip says why (it was silent)
        lockButton->setTooltip (lockTip() + (phaseOn ? juce::String() : tr (". Gris\xc3\xa9 : PHASE est coup\xc3\xa9" "e (LOCK a besoin de l'analyse de phase)",
                                                                             ". Greyed out: PHASE is off (LOCK needs the phase analysis)")));
        engine->setTooltip (engineTip() + (phaseOn ? juce::String() : tr (". Gris\xc3\xa9 : PHASE est coup\xc3\xa9" "e (LIVE / PRECISE choisissent comment la phase est analys\xc3\xa9" "e)",
                                                                         ". Greyed out: PHASE is off (LIVE / PRECISE choose how the phase is analysed)")));
    }
    // PRECISION only means something in PRECISE
    if (const bool on = phaseOn && preciseOn; precisionSel->isEnabled() != on || preciseOn != shownPrecise || ! tooltipsSet)
    {
        precisionSel->setEnabled (on);
        precisionSel->setTooltip (precisionTip()
                                  + (on ? juce::String() : ! phaseOn ? tr (" Gris\xc3\xa9 : PHASE est coup\xc3\xa9" "e.", " Greyed out: PHASE is off.")
                                                                     : tr (" Gris\xc3\xa9 : LIVE est actif (PRECISION est la latence de PRECISE).",
                                                                           " Greyed out: LIVE is on (PRECISION is PRECISE's latency).")));
        shownPrecise = preciseOn;
    }
    // FOLLOW with a kick measured: RELEASE only stands by (dimmed)
    {
        const float ms = proc.getDsp().getTelemetry().kickLengthMs.load (std::memory_order_relaxed);
        const bool following = proc.getFollowParameter().get() && ms > 0.0f;
        if ((release->getAlpha() < 1.0f) != following || ! tooltipsSet)
        {
            release->setAlpha (following ? 0.4f : 1.0f); // (still settable: it takes over when no kick is measured)
            release->setTooltip (following ? tr ("FOLLOW est actif : la release est la longueur du kick. RELEASE reprend quand aucun kick n'est mesur\xc3\xa9",
                                                 "FOLLOW is on: the release is the kick's length. RELEASE is used again when no kick is measured")
                                            : tr ("La release du ducking, en temps (FOLLOW : la longueur du kick \xc3\xa0 la place)",
                                                 "The ducking's release, in beats (FOLLOW: the kick's own length instead)"));
        }
    }
    tooltipsSet = true;
    // the latency each engine costs, in its pill (the host compensates it)
    {
        const double sr = proc.getDsp().getTelemetry().sampleRate.load (std::memory_order_relaxed);
        engine->setLatency (sr > 0.0 ? juce::String (juce::roundToInt (1000.0 * proc.getLatencySamples() / sr)) + " ms" : juce::String());
    }
    // LINK: the Kick Lock Send followed, named in the selector itself
    {
        const auto name = proc.getDsp().getTelemetry().linkSlot.load (std::memory_order_relaxed) >= 0 ? proc.getDsp().linkName() : juce::String();
        const int channel = proc.getLinkChannelParameter().getIndex();
        if (name != shownLinkName || channel != shownLinkChannel)
        {
            shownLinkName = name;
            shownLinkChannel = channel;
            juce::StringArray names;
            for (int c = 0; c < KickLinkMemory::channels; ++c)
                names.add (c == channel && name.isNotEmpty() ? juce::String (c) + fr (" \xc2\xb7 ") + name : juce::String (c));
            linkSel->setDisplayNames (names);
            linkText = names[channel];
            linkSel->setTooltip (linkTip() + (name.isNotEmpty() ? tr (" Suivi : ", " Following: ") + name + "."
                                                                : tr (" Aucun Kick Lock Send sur LINK ", " No Kick Lock Send on LINK ") + juce::String (channel)
                                                                      + tr (" pour l'instant.", " now.")));
        }
    }
    // TARGET, OFFSET, SUB CUT, WAVE START (knobs 0..3): touched, hovered or
    // automated, the scope explains what it does (Alan: "trop obscur")
    {
        int which = -1;
        for (int k = 0; k < 4 && k < (int) knobs.size(); ++k)
        {
            const float v = knobs[(size_t) k]->getParameter().getValue();
            if (knobs[(size_t) k]->isMouseOverOrDragging() || (lastKnobValues[(size_t) k] >= 0.0f && std::abs (v - lastKnobValues[(size_t) k]) > 1.0e-5f))
                which = k;
            lastKnobValues[(size_t) k] = v;
        }
        scope->explain (which, snap ? 0.0 : dt);
    }
    if (snap)
        scope->invalidate();
    scope->update();
    if (snap || ++frameCount % 4 == 0) // the numbers: 15 a second is plenty to read
        metrics->update();
}

int KickLockEditor::scopePaintCount() const noexcept { return scope->getPaintCount(); }
void KickLockEditor::invalidateScope() { scope->invalidate(); }
juce::String KickLockEditor::linkSelectorText() const { return linkText.isNotEmpty() ? linkText : proc.getLinkChannelParameter().getCurrentChoiceName(); }
juce::String KickLockEditor::engineTooltip() const { return engine->getTooltip(); }
juce::String KickLockEditor::precisionTooltip() const { return precisionSel->getTooltip(); }
bool KickLockEditor::kickLightOn() const { return scope->kickLit(); }
} // namespace kl
