#include "SlapperDsp.h"

namespace slapper
{
namespace
{
double noteHz (int note) { return 440.0 * std::pow (2.0, (note - 69) / 12.0); }
} // namespace

int SlapperDsp::engineIndexOf (const juce::var& json)
{
    const auto e = json.getProperty ("engine", "string").toString();
    return (int) (e == "analog" ? Engine::analog : e == "fm" ? Engine::fm : e == "pulse" ? Engine::pulse : Engine::string);
}

void SlapperDsp::setPresets (const gk::PresetManager& presets)
{
    trims.clear();
    for (int i = 0; i < presets.size(); ++i)
        trims.push_back ((float) presets[i].json.getProperty ("trimDb", 0.0));
}

void SlapperDsp::prepare (double sampleRate, int, int)
{
    sr = sampleRate;
    for (int i = 0; i < numVoices; ++i)
    {
        voices[(size_t) i].prepare (sr);
        synths[(size_t) i].prepare (sr);
        voiceSeed[(size_t) i] = 0x9e3779b9u * (std::uint32_t) (i + 1);
    }
    amp.prepare (sr);
    // (short: FUNK turned fast must be heard at once — Alan: "the effect stays a moment")
    driveSmooth.prepare (sr, 0.010);
    toneSmooth.prepare (sr, 0.010);
    volume.prepare (sr, 0.020);
    reset();
}

void SlapperDsp::reset()
{
    for (auto& v : voices)
        v.reset();
    for (auto& v : synths)
        v.reset();
    voiceNote.fill (-1);
    pressed.fill (0);
    sustained.fill (0);
    sustainDown = false;
    for (auto& e : pending)
        e.used = false;
    numHeld = 0;
    numPatKeys = 0;
    patRunning = patSounding = false;
    patReleaseIn = -1;
    patStepId = std::numeric_limits<std::int64_t>::min();
    patFreeBeat = 0.0;
    runningPattern = pattern;
    telemetry.patternStep.store (-1);
    bendRatio = 1.0;
    amp.reset();
    driveSmooth.snap (std::clamp (knobs[driveKnob] + funk::driveAdd (funk), 0.0f, 1.0f));
    toneSmooth.snap (std::clamp (knobs[toneKnob] + funk::toneAdd (funk), -1.0f, 1.0f));
    volume.snap (knobs[levelKnob] <= -59.9f ? 0.0f : gk::dspmath::dbToGain (knobs[levelKnob] + trimDb));
    envelope = 0.0f;
}

void SlapperDsp::setMidi (const juce::MidiBuffer& m, int start, int count)
{
    midi = &m;
    midiStart = start;
    midiCount = count;
}

void SlapperDsp::setKnobs (const float* values, int n)
{
    for (int i = 0; i < std::min (n, (int) numKnobs); ++i)
        knobs[i] = values[i];
}

float SlapperDsp::humanRandom (int voice) noexcept
{
    auto& s = voiceSeed[(size_t) voice];
    s = s * 1664525u + 1013904223u;
    return (float) (s >> 8) / 8388608.0f - 1.0f;
}

SynthParams SlapperDsp::synthParamsFor (int voice) noexcept
{
    const float human = std::clamp (knobs[humanKnob], 0.0f, 1.0f);
    SynthParams p;
    p.engine = engine;
    p.attack = knobs[attackKnob];
    p.pick = knobs[pickKnob] * (1.0f + 0.03f * human * humanRandom (voice));
    p.string = knobs[stringKnob];
    p.body = knobs[bodyKnob];
    p.mute = knobs[muteKnob];
    p.funk = funk;
    return p;
}

void SlapperDsp::start (int slot, double hz, float velocity)
{
    // the other kind of voice in this slot, if it still sounds, is let go
    if (engine == Engine::string)
    {
        if (synths[(size_t) slot].isActive())
            synths[(size_t) slot].noteOff();
        voices[(size_t) slot].noteOn (hz, velocity, paramsFor (slot, velocity));
    }
    else
    {
        if (voices[(size_t) slot].isActive())
            voices[(size_t) slot].noteOff();
        synths[(size_t) slot].noteOn (hz, velocity, synthParamsFor (slot));
    }
    slotEngine[(size_t) slot] = engine;
}

void SlapperDsp::slide (int slot, double hz)
{
    const double semis = 12.0 * std::log2 (hz / slotHz (slot));
    // SLIDE: from quick (a hammer-on) to a slow portamento
    const double seconds = glideSeconds (semis) * (0.4 + 2.0 * std::clamp ((double) knobs[slideKnob], 0.0, 1.0));
    if (slotEngine[(size_t) slot] == Engine::string)
        voices[(size_t) slot].glideTo (hz, seconds);
    else
        synths[(size_t) slot].glideTo (hz, seconds);
}

double SlapperDsp::hzOf (int note) const noexcept
{
    return noteHz (note + 12 * (int) std::lround (std::clamp (knobs[octaveKnob], -2.0f, 2.0f)));
}

double SlapperDsp::releaseSeconds() const noexcept
{
    return 0.02 * std::pow (30.0, (double) std::clamp (knobs[releaseKnob], 0.0f, 1.0f));
}

void SlapperDsp::letGo (int slot)
{
    voices[(size_t) slot].noteOff (releaseSeconds());
    synths[(size_t) slot].noteOff (releaseSeconds() / (0.02 * std::pow (30.0, 0.45))); // (the synth's own release, scaled: 1 at the default)
}

NoteParams SlapperDsp::paramsFor (int voice, float velocity) noexcept
{
    juce::ignoreUnused (velocity);
    const float human = std::clamp (knobs[humanKnob], 0.0f, 1.0f);
    NoteParams p;
    p.attack = knobs[attackKnob];
    p.pick = knobs[pickKnob] * (1.0f + 0.03f * human * humanRandom (voice));
    p.string = knobs[stringKnob];
    p.body = knobs[bodyKnob];
    p.mute = knobs[muteKnob];
    p.hardness = funk::hardness (funk);
    p.clank = funk::clank (funk);
    p.rebound = funk::rebound (funk);
    p.sub = funk::sub (funk) * subGain();
    return p;
}

void SlapperDsp::schedule (int note, float velocity, double delaySeconds, bool dead)
{
    for (auto& e : pending)
        if (! e.used)
        {
            e = { clock + (std::int64_t) std::llround (delaySeconds * sr), note, velocity, true, dead };
            return;
        }
    // (64 events in 8 ms: play it now rather than lose it)
    velocity > 0.0f ? play (note, velocity, dead) : release (note);
}

void SlapperDsp::handle (const juce::MidiMessage& m, float)
{
    // PATTERN: the keys are followed in every mode (dead keys aside); when it
    // runs, they choose the line's root and nothing else
    if (m.isNoteOn() && m.getNoteNumber() >= deadKeysBelow)
        patKeyDown (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff() && m.getNoteNumber() >= deadKeysBelow)
        patKeyUp (m.getNoteNumber());
    if (runningPattern != 0 && (m.isNoteOn() || m.isNoteOff()))
        return;

    if (m.isNoteOn())
    {
        // DEAD NOTES: the keys under B0 play a muted thump two octaves up
        const bool dead = m.getNoteNumber() < deadKeysBelow;
        const int note = dead ? m.getNoteNumber() + deadKeyShift : m.getNoteNumber();
        const float human = std::clamp (knobs[humanKnob], 0.0f, 1.0f);
        // HUMAIN: a little late, never early (no latency)
        timingSeed = timingSeed * 1664525u + 1013904223u;
        const double delay = human * maxHumanSeconds * (double) (timingSeed >> 8) / 16777216.0;
        noteDelay[(size_t) note] = delay;
        if (delay > 0.0)
            schedule (note, m.getFloatVelocity(), delay, dead);
        else
            play (note, m.getFloatVelocity(), dead);
    }
    else if (m.isNoteOff())
    {
        const int note = m.getNoteNumber() < deadKeysBelow ? m.getNoteNumber() + deadKeyShift : m.getNoteNumber();
        if (noteDelay[(size_t) note] > 0.0)
            schedule (note, 0.0f, noteDelay[(size_t) note], false);
        else
            release (note);
    }
    else if (m.isSustainPedalOn())
        sustainDown = true;
    else if (m.isSustainPedalOff())
    {
        // the pedal comes up: every key let go meanwhile is released now
        sustainDown = false;
        for (int k = numPatKeys; --k >= 0;)
            if (patPedal[(size_t) k])
                patKeyUp (patNotes[(size_t) k]);
        for (int note = 0; note < 128; ++note)
            for (; sustained[(size_t) note] > 0; --sustained[(size_t) note])
                releaseNow (note);
    }
    else if (m.isPitchWheel())
    {
        bendRatio = std::pow (2.0, (m.getPitchWheelValue() - 8192) / 8192.0 * std::clamp ((double) knobs[bendKnob], 1.0, 12.0) / 12.0); // BEND: its range
        for (auto& v : voices)
            v.setBend (bendRatio);
        for (auto& v : synths)
            v.setBend (bendRatio);
    }
    else if (m.isAllNotesOff() || m.isAllSoundOff())
    {
        for (int i = 0; i < numVoices; ++i)
            letGo (i);
        numHeld = 0;
        pressed.fill (0);
        sustained.fill (0); // (the pedal's held notes go too)
        for (auto& e : pending)
            e.used = false;
        numPatKeys = 0;
        patStop();
    }
}

void SlapperDsp::play (int note, float velocity, bool dead)
{
    const double hz = hzOf (note);
    ++order;
    const bool again = pressed[(size_t) note] > 0; // (the same key, still held from before)
    ++pressed[(size_t) note];
    // GHOST: under its velocity (0 .. 0.3, 0.15 by default) a note is a ghost; the
    // voices take ghosts as "under 0.15", so the velocity is brought to their scale
    const float ghostUnder = 0.3f * std::clamp (knobs[ghostKnob], 0.0f, 1.0f);
    const bool ghostNote = dead || velocity < ghostUnder;
    // VEL: how much the velocity counts (0: every note full, 1: all of it)
    const float sens = std::clamp (knobs[velKnob], 0.0f, 1.0f);
    velocity = ghostNote ? 0.01f : std::max (1.0f - sens * (1.0f - velocity), Voice::ghostVelocity);
    if (! poly)
    {
        // HUMAIN: the velocity ±6 %
        const float vel = std::clamp (velocity * (1.0f + 0.06f * knobs[humanKnob] * humanRandom (0)), 0.01f, 1.0f);
        // (a slide stays on the engine that is sounding; a new preset's engine starts with the next pluck)
        const bool legato = knobs[slideKnob] > 0.001f && numHeld > 0 && slotHeld (0) && ! ghostNote && ! again && slotEngine[0] == engine;
        // the held keys: this one on top (moved there if already held)
        for (int i = 0; i < numHeld; ++i)
            if (heldKeys[(size_t) i] == note)
            {
                for (int j = i; j + 1 < numHeld; ++j)
                    heldKeys[(size_t) j] = heldKeys[(size_t) j + 1];
                --numHeld;
                break;
            }
        if (numHeld < (int) heldKeys.size())
            heldKeys[(size_t) numHeld++] = note;
        if (legato)
            slide (0, hz);
        else
            start (0, hz, vel);
        voiceNote[0] = note;
    }
    else
    {
        // poly: the voice already on this note, else a silent one, else a
        // released one, else the oldest
        int best = -1;
        for (int i = 0; i < numVoices && best < 0; ++i)
            if (voiceNote[(size_t) i] == note && slotActive (i))
                best = i;
        for (int i = 0; i < numVoices && best < 0; ++i)
            if (! slotActive (i))
                best = i;
        if (best < 0)
        {
            std::int64_t oldest = std::numeric_limits<std::int64_t>::max();
            for (int pass = 0; pass < 2 && best < 0; ++pass)
                for (int i = 0; i < numVoices; ++i)
                    if ((pass == 1 || ! slotHeld (i)) && voiceOrder[(size_t) i] < oldest)
                    {
                        oldest = voiceOrder[(size_t) i];
                        best = i;
                    }
        }
        const float vel = std::clamp (velocity * (1.0f + 0.06f * knobs[humanKnob] * humanRandom (best)), 0.01f, 1.0f);
        start (best, hz, vel);
        voiceNote[(size_t) best] = note;
        voiceOrder[(size_t) best] = order;
    }
    // the UI: which attack it was
    const float a = knobs[attackKnob];
    telemetry.lastKind.store (ghostNote ? 3 : a < 0.25f ? 0 : a < 0.75f ? 1 : 2);
    telemetry.lastVelocity.store (velocity);
    telemetry.hitCounter.fetch_add (1);
}

void SlapperDsp::release (int note)
{
    // SUSTAIN (CC64): the key is up, the string rings on until the pedal is
    if (sustainDown)
    {
        if (pressed[(size_t) note] > 0)
            ++sustained[(size_t) note];
        return;
    }
    releaseNow (note);
}

void SlapperDsp::releaseNow (int note)
{
    // a key pressed twice (MIDI overlaps): only its last release lets it go
    if (pressed[(size_t) note] > 0 && --pressed[(size_t) note] > 0)
        return;
    if (! poly)
    {
        int at = -1;
        for (int i = 0; i < numHeld; ++i)
            if (heldKeys[(size_t) i] == note)
                at = i;
        if (at < 0)
        {
            // not on the mono line: a key held since POLY (the mode changed
            // with keys down) still lets its own string go
            for (int i = 0; i < numVoices; ++i)
                if (voiceNote[(size_t) i] == note && slotHeld (i) && (i > 0 || numHeld == 0))
                    letGo (i);
            return;
        }
        const bool wasTop = at == numHeld - 1;
        for (int j = at; j + 1 < numHeld; ++j)
            heldKeys[(size_t) j] = heldKeys[(size_t) j + 1];
        --numHeld;
        if (! wasTop)
            return;
        if (numHeld > 0 && slotHeld (0))
        {
            // back to the key still held (a trill, a hammer-on / pull-off)
            const int back = heldKeys[(size_t) numHeld - 1];
            slide (0, hzOf (back));
            voiceNote[0] = back;
        }
        else
            letGo (0);
    }
    else
    {
        for (int i = 0; i < numVoices; ++i)
            if (voiceNote[(size_t) i] == note && slotHeld (i))
                letGo (i);
    }
}

void SlapperDsp::processWet (juce::AudioBuffer<float>& buffer, int numSamples, const float* amount, const gk::BlockTiming& timing)
{
    juce::ScopedNoDenormals noDenormals;
    patTransport = timing.isPlaying;
    patBeatsPerSample = timing.beatsPerSample > 0.0 ? timing.beatsPerSample : 2.0 / sr; // (120 BPM)
    patBeatsPerBar = timing.beatsPerBar > 0.0 ? timing.beatsPerBar : 4.0;
    if (pattern != runningPattern)
    {
        patBeat = patTransport ? timing.beatsAtStart : patFreeBeat;
        patSwitched (runningPattern, pattern);
    }
    funk = amount != nullptr ? std::clamp (amount[0], 0.0f, 1.0f) : funk;
    driveSmooth.setTarget (std::clamp (knobs[driveKnob] + funk::driveAdd (funk), 0.0f, 1.0f));
    toneSmooth.setTarget (std::clamp (knobs[toneKnob] + funk::toneAdd (funk), -1.0f, 1.0f));
    volume.setTarget (knobs[levelKnob] <= -59.9f ? 0.0f : gk::dspmath::dbToGain (knobs[levelKnob] + trimDb)); // (VOL: -inf at the bottom)

    // MIDI of this chunk, in time order, interleaved with the samples
    auto it = midi != nullptr ? midi->findNextSamplePosition (midiStart) : juce::MidiBufferIterator();
    const auto end = midi != nullptr ? midi->cend() : juce::MidiBufferIterator();

    float* left = buffer.getWritePointer (0);
    float* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    int active = 0;
    for (int i = 0; i < numSamples; ++i)
    {
        if (amount != nullptr)
            funk = amount[i];
        // FUNK on the notes already ringing, and on the amp, every 32 samples
        if ((clock & 31) == 0)
        {
            driveSmooth.setTarget (std::clamp (knobs[driveKnob] + funk::driveAdd (funk), 0.0f, 1.0f));
            toneSmooth.setTarget (std::clamp (knobs[toneKnob] + funk::toneAdd (funk), -1.0f, 1.0f));
            for (int v = 0; v < numVoices; ++v)
            {
                voices[(size_t) v].setFunkLive (funk::sub (funk) * subGain(), funk::clank (funk));
                synths[(size_t) v].setFunk (funk);
            }
        }
        // PATTERN: where the line is (the host's bar while it plays, else its own clock)
        if (runningPattern != 0)
            patBeat = patTransport ? timing.beatsAt (i) : patFreeBeat;
        while (midi != nullptr && it != end)
        {
            const auto meta = *it;
            const int at = meta.samplePosition - midiStart;
            if (at > i || at >= midiCount)
                break;
            handle (meta.getMessage(), funk);
            ++it;
        }
        if (runningPattern != 0)
        {
            patTick();
            patFreeBeat = patBeat + patBeatsPerSample;
        }
        for (auto& e : pending)
            if (e.used && e.due <= clock)
            {
                e.used = false;
                e.velocity > 0.0f ? play (e.note, e.velocity, e.dead) : release (e.note);
            }
        float y = 0.0f;
        for (int v = 0; v < numVoices; ++v)
        {
            if (voices[(size_t) v].isActive())
                y += voices[(size_t) v].process();
            if (synths[(size_t) v].isActive())
                y += synths[(size_t) v].process();
        }
        // (both move every sample: the amp is built for it)
        amp.drive = driveSmooth.next();
        amp.tone = toneSmooth.next();
        // (the amp's soft limiter tops out near 0.95: -6 dB after it, VOL +6 dB stays under the safety clip)
        const float out = 0.5f * amp.process (1.5f * y) * volume.next();
        left[i] = out;
        if (right != nullptr)
            right[i] = out;
        envelope = std::max (std::fabs (out), envelope * 0.9995f);
        ++clock;
    }
    for (int v = 0; v < numVoices; ++v)
        active += slotActive (v) ? 1 : 0;
    telemetry.activeVoices.store (active);
    telemetry.level.store (envelope);
    for (int ch = 2; ch < buffer.getNumChannels(); ++ch)
        buffer.copyFrom (ch, 0, buffer, 0, 0, numSamples);
}

// ---------------------------------------------------------------- PATTERN

void SlapperDsp::patKeyDown (int note, float velocity)
{
    for (int k = 0; k < numPatKeys; ++k)
        if (patNotes[(size_t) k] == note)
        {
            // pressed again (held by the pedal, or overlapping clips): its new velocity
            patVelocity[(size_t) k] = velocity;
            patPedal[(size_t) k] = false;
            return;
        }
    if (numPatKeys >= (int) patNotes.size())
        return;
    patNotes[(size_t) numPatKeys] = note;
    patVelocity[(size_t) numPatKeys] = velocity;
    patPedal[(size_t) numPatKeys] = false;
    ++numPatKeys;
    if (runningPattern != 0 && ! patRunning)
        patStart();
    else if (patRunning && patFirstNote && note < patRoot && patSounding && clock - patFiredAt < (std::int64_t) (chordSeconds * sr))
        patFire (patPosition); // a chord's lower key, a hair after the first one: the line's first note is played again on it
}

void SlapperDsp::patKeyUp (int note)
{
    for (int k = 0; k < numPatKeys; ++k)
        if (patNotes[(size_t) k] == note)
        {
            if (sustainDown)
            {
                patPedal[(size_t) k] = true; // the line goes on until the pedal is up
                return;
            }
            for (int j = k; j + 1 < numPatKeys; ++j)
            {
                patNotes[(size_t) j] = patNotes[(size_t) j + 1];
                patVelocity[(size_t) j] = patVelocity[(size_t) j + 1];
                patPedal[(size_t) j] = patPedal[(size_t) j + 1];
            }
            --numPatKeys;
            break;
        }
    if (numPatKeys == 0 && patRunning)
        patStop();
}

int SlapperDsp::patternPosition (double beat, std::int64_t& stepId) const noexcept
{
    // step 1 on each bar's downbeat (a two-bar pattern: on the even bars)
    const double bar = std::floor (beat / patBeatsPerBar + 1.0e-9);
    const double inBar = std::max (0.0, beat - bar * patBeatsPerBar);
    const auto step = (std::int64_t) std::floor (inBar / patterns::stepBeats + 1.0e-6);
    const auto barIndex = (std::int64_t) bar;
    stepId = barIndex * 1024 + step;
    const int length = patterns::get (runningPattern).length;
    const int inPattern = (int) (((barIndex % 2) + 2) % 2) * patterns::stepsPerBar + (int) (step % patterns::stepsPerBar);
    return inPattern % length;
}

void SlapperDsp::patStart()
{
    patRunning = true;
    patFirstNote = false;
    patFiredAt = -1;
    patReleaseIn = -1;
    if (! patTransport)
        patBeat = patFreeBeat = 0.0; // the transport stopped: the line starts on the key
    std::int64_t id = 0;
    const int position = patternPosition (patBeat, id);
    patStepId = id;
    // a key played a little late (under a quarter of a step) still gets the step it missed
    const double intoStep = std::fmod (std::max (0.0, patBeat - std::floor (patBeat / patBeatsPerBar + 1.0e-9) * patBeatsPerBar), patterns::stepBeats) / patterns::stepBeats;
    if (intoStep < 0.25 || intoStep > 0.999999)
        patFire (position);
}

void SlapperDsp::patStop()
{
    // the last note ends with its normal release
    if (patSounding)
        letGo (0);
    patRunning = patSounding = false;
    patReleaseIn = -1;
    telemetry.patternStep.store (-1);
}

void SlapperDsp::patTick()
{
    std::int64_t id = 0;
    const int position = patternPosition (patBeat, id);
    if (! patRunning)
    {
        patStepId = id;
        return;
    }
    if (patReleaseIn > 0 && --patReleaseIn == 0)
    {
        // the step's gate: the note is let go
        if (patSounding)
            letGo (0);
        patSounding = false;
    }
    if (id != patStepId)
    {
        patStepId = id;
        patFire (position);
    }
}

void SlapperDsp::patFire (int position)
{
    const auto& step = patterns::get (runningPattern).steps[(size_t) juce::jlimit (0, 31, position)];
    telemetry.patternStep.store (position);
    if (step.kind == patterns::tie)
        return;
    if (step.kind == patterns::rest)
    {
        if (patSounding)
            letGo (0);
        patSounding = false;
        patReleaseIn = -1;
        return;
    }
    if (numPatKeys <= 0)
        return;
    // the root: the lowest key held; the chord's third and seventh, if held
    int root = patNotes[0];
    float rootVelocity = patVelocity[0];
    for (int k = 1; k < numPatKeys; ++k)
        if (patNotes[(size_t) k] < root)
        {
            root = patNotes[(size_t) k];
            rootVelocity = patVelocity[(size_t) k];
        }
    int third = 0, seventh = 0, thirdFrom = 128, seventhFrom = 128;
    for (int k = 0; k < numPatKeys; ++k)
    {
        const int n = patNotes[(size_t) k], degree = (n - root) % 12;
        if ((degree == 3 || degree == 4) && n < thirdFrom)
        {
            third = degree;
            thirdFrom = n;
        }
        if ((degree == 10 || degree == 11) && n < seventhFrom)
        {
            seventh = degree;
            seventhFrom = n;
        }
    }
    const int interval = step.interval == patterns::third ? (third != 0 ? third : 3)
                       : step.interval == patterns::seventh ? (seventh != 0 ? seventh : 10)
                                                            : step.interval;
    const int note = juce::jlimit (0, 127, root + interval);
    patFirstNote = patFiredAt < 0 || (patFirstNote && position == patPosition); // (the line's first note, since the keys were pressed)
    patFiredAt = clock;
    patRoot = root;
    patPosition = position;
    const bool ghostNote = step.kind == patterns::ghost;
    // the step's accent on the key's velocity, then VEL and HUMAN, as a key would
    const float sens = std::clamp (knobs[velKnob], 0.0f, 1.0f);
    float velocity = std::clamp (rootVelocity * step.accent, 0.0f, 1.0f);
    velocity = ghostNote ? 0.01f : std::max (1.0f - sens * (1.0f - velocity), Voice::ghostVelocity);
    const float vel = ghostNote ? 0.01f : std::clamp (velocity * (1.0f + 0.06f * knobs[humanKnob] * humanRandom (0)), Voice::ghostVelocity, 1.0f);
    const double hz = hzOf (note);
    ++order;
    const bool slid = step.slide && ! ghostNote && patSounding && slotHeld (0) && slotEngine[0] == engine;
    if (slid)
        slide (0, hz); // the marked steps glide from the note before (MONO's glide, SLIDE sets its time)
    else
        start (0, hz, vel);
    voiceNote[0] = -1; // (no key of the keyboard owns it)
    voiceOrder[0] = order;
    patSounding = true;
    patReleaseIn = step.gate > 0.0f ? std::max (1, (int) std::lround (step.gate * patterns::stepBeats / std::max (1.0e-9, patBeatsPerSample))) : -1;
    const float a = knobs[attackKnob];
    telemetry.lastKind.store (ghostNote ? 3 : a < 0.25f ? 0 : a < 0.75f ? 1 : 2);
    telemetry.lastVelocity.store (velocity);
    telemetry.patternNote.store (note);
    telemetry.patternSlid.store (slid);
    telemetry.hitCounter.fetch_add (1);
}

void SlapperDsp::patSwitched (int from, int to)
{
    runningPattern = to;
    if (from == 0)
    {
        // PATTERN on: the keyboard's notes are let go (their keys now choose the root)
        for (int i = 0; i < numVoices; ++i)
            if (slotHeld (i))
                letGo (i);
        numHeld = 0;
        pressed.fill (0);
        sustained.fill (0);
        for (auto& e : pending)
            e.used = false;
        voiceNote.fill (-1);
        patRunning = patSounding = false;
        patStepId = std::numeric_limits<std::int64_t>::min();
        if (numPatKeys > 0)
            patStart();
    }
    else if (to == 0)
        patStop(); // PATTERN off: the line stops, the keys play again when pressed again
    // (one pattern to another: the line goes on, at the same place in the bar)
}
} // namespace slapper
