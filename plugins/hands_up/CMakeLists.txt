# ---------------------------------------------------------------------------
# HANDS UP — build-up instrument (a held note plays a roll that speeds up,
# HYPE raises the effects, the release is the drop)
#   HandsUpCode  INTERFACE target (plugin, hu_render, hu_tests)
#   HandsUp      the VST3 / AU (aumu) / Standalone instrument
# ---------------------------------------------------------------------------

juce_add_binary_data(HandsUpPresets
    HEADER_NAME HandsUpPresets.h
    NAMESPACE   HUPresets
    SOURCES
        Presets/hands_up.json
        Presets/disco_build.json
        Presets/french_rise.json
        Presets/clap_party.json
        Presets/hey_hey_hey.json
        Presets/tension.json
        Presets/short_fill.json
        Presets/stadium.json
        Presets/chop_rise.json
        Presets/robot_roll.json
        Presets/no_snare.json
        Presets/cool_down.json
        Presets/dice_roll.json
        Presets/pump_it_up.json
        Presets/golden_key.json
        Presets/swing_clap.json
        Presets/four_bar_story.json
        Presets/trap_clusters.json
        Presets/disco_toms.json
        Presets/crowd_chant.json
        Presets/gated_pump.json
        Presets/slow_burn.json
        Presets/hoover_rave.json
        Presets/pulse_shift.json
        Presets/major_lift.json
        Presets/church_organ.json
        Presets/wobble_bass.json
        Presets/laser_room.json
        Presets/noise_only.json
        Presets/riser_only.json
        Presets/stair_climb.json
        Presets/late_bloom.json
        Presets/early_rush.json
        Presets/tom_storm.json
        Presets/line_up.json
        Presets/hustle.json
        Presets/breakline.json
        Presets/halftime_hype.json
        Presets/four_floor.json
        Presets/swing_house.json
        Presets/robot_march.json
        Presets/clap_ladder.json)
set_target_properties(HandsUpPresets PROPERTIES POSITION_INDEPENDENT_CODE ON)

# The pads' sounds (LALZIN's samples, mono FLAC: see ASSETS.md)
file(GLOB HU_SOUNDS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/Assets/sounds/*.flac)
juce_add_binary_data(HandsUpSounds
    HEADER_NAME HandsUpSounds.h
    NAMESPACE   HUSounds
    SOURCES     ${HU_SOUNDS})
set_target_properties(HandsUpSounds PROPERTIES POSITION_INDEPENDENT_CODE ON)

# Hype's poses (cut from Assets/source/hype_poses.png by scripts/make_hype_frames.sh)
file(GLOB HU_HYPE_FRAMES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/Assets/hype_*.png)
gk_add_art(HandsUpArt
    HEADER_NAME HandsUpArt.h
    NAMESPACE   HUArt
    SOURCES     ${HU_HYPE_FRAMES})

add_library(HandsUpCode INTERFACE)
target_sources(HandsUpCode INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/HandsUpDsp.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/HandsUpProcessor.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/HandsUpBounce.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/SoundBank.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/HandsUpEditor.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/HypeMascot.cpp)
target_include_directories(HandsUpCode INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/Source)
target_link_libraries(HandsUpCode INTERFACE
    groove::groove_core
    GrooveCoreAssets
    HandsUpPresets
    HandsUpSounds
    HandsUpArt
    juce::juce_audio_utils
    juce::juce_audio_formats
    juce::juce_dsp)
target_compile_definitions(HandsUpCode INTERFACE
    HU_PRODUCT_NAME="${HU_PRODUCT_NAME}"
    GK_SUITE_NAME="${GK_SUITE_NAME}"
    GK_COMPANY_NAME="${GK_COMPANY_NAME}"
    HU_VERSION_STRING="${HU_VERSION}"
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_MODAL_LOOPS_PERMITTED=0)

if(GK_COPY_PLUGINS)
    set(_hu_copy TRUE)
else()
    set(_hu_copy FALSE)
endif()

juce_add_plugin(HandsUp
    PRODUCT_NAME                "${HU_PRODUCT_NAME}"
    COMPANY_NAME                "${GK_COMPANY_NAME}"
    BUNDLE_ID                   "${HU_BUNDLE_ID}"
    VERSION                     "${HU_VERSION}"
    PLUGIN_MANUFACTURER_CODE    ${GK_MANUFACTURER_CODE}
    PLUGIN_CODE                 ${HU_PLUGIN_CODE}
    FORMATS                     VST3 AU Standalone
    IS_SYNTH                    TRUE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    HARDENED_RUNTIME_ENABLED    TRUE
    AU_MAIN_TYPE                kAudioUnitType_MusicDevice
    VST3_CATEGORIES             Instrument Drum
    DESCRIPTION                 "Build-up roll instrument (${GK_SUITE_NAME})"
    COPY_PLUGIN_AFTER_BUILD     ${_hu_copy})

target_sources(HandsUp PRIVATE Source/PluginEntry.cpp)
target_link_libraries(HandsUp PRIVATE
    HandsUpCode
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags)
gk_enable_warnings(HandsUp)
gk_bundle_art(HandsUp HandsUpArt)
