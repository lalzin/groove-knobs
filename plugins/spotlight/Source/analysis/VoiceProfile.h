#pragma once

namespace sp
{
/** What the analysis knows about the voice, refreshed every block on the
    audio thread and read by the stages of the same block (no sharing with
    other threads). Levels are in dBFS of the input (before any processing). */
struct VoiceProfile
{
    float levelDb = -100.0f;     // fast RMS (~50 ms)
    float shortDb = -100.0f;     // RMS over ~300 ms
    float longDb = -20.0f;       // gated RMS over ~3 s: the "voice level" (stays put in pauses)
    float peakDb = -100.0f;      // peak hold of the last ~300 ms
    float crestDb = 12.0f;       // peak / RMS over the same window (dynamics of the delivery)
    bool active = false;         // a voice is playing (above the silence gate)

    // Spectral measures (step 5; the defaults are neutral)
    float centroidHz = 2000.0f;  // brightness: RMS frequency of the spectrum (dark / bright voice), ~300 ms
    float pitchHz = 0.0f;        // fundamental of the voice now, 0 = unvoiced / unknown
    float lowestPitchHz = 0.0f;  // low percentile of the recent fundamental (drives the auto HPF), 0 = no voice yet
};
} // namespace sp
