#pragma once

#include <array>
#include <atomic>
#include <cstdint>

namespace sp
{
/** Audio -> UI values (the stage lights, the meters, Lumi). Written by the
    audio thread once per block, read by the editor at frame rate; lock-free. */
struct Telemetry
{
    std::atomic<float> levelerDb { 0.0f };   // gain reduction of each stage (dB, >= 0)
    std::atomic<float> deessDb { 0.0f };
    std::atomic<float> compDb { 0.0f };
    std::atomic<float> limiterDb { 0.0f };
    std::atomic<float> deessHz { 6500.0f };  // frequency of the "s" being cut
    std::atomic<float> inputDb { -100.0f };  // peak meters (dBFS)
    std::atomic<float> outputDb { -100.0f };
    std::atomic<float> stagingDb { 0.0f };   // gain staging applied before the chain
    std::atomic<float> hpfHz { 20.0f };
    std::atomic<float> autoGainDb { 0.0f };  // the automatic level compensation
    // the tone EQ as it is now (the knob's curve + the fine settings): the curve on screen
    std::atomic<float> eqBodyHz { 200.0f }, eqPresenceHz { 3200.0f }, eqAirHz { 12000.0f };
    std::atomic<float> eqBodyDb { 0.0f }, eqPresenceDb { 0.0f }, eqAirDb { 0.0f };
    // the resonance suppressor's bands: frequency and gain (dB, <= 0; 0 = idle)
    std::array<std::atomic<float>, 4> resoHz { { { 1000.0f }, { 1000.0f }, { 1000.0f }, { 1000.0f } } };
    std::array<std::atomic<float>, 4> resoDb { { { 0.0f }, { 0.0f }, { 0.0f }, { 0.0f } } };
    std::atomic<float> resoMaxDb { 0.0f };     // deepest cut now (dB, >= 0)
    std::atomic<float> autoHpfHz { 90.0f };     // the AUTO low cut (whether LOW CUT is AUTO or not)
    std::atomic<std::uint32_t> sibilants { 0 }; // counts the "s" (Lumi squints)

    static_assert (std::atomic<float>::is_always_lock_free);
};
} // namespace sp
