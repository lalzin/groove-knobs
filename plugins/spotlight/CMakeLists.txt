# ---------------------------------------------------------------------------
# Spotlight — one-knob vocal chain (Groove Knobs, in development)
#   SpotlightCode  INTERFACE target (plugin, sp_tests)
#   Spotlight      the VST3 / AU / Standalone plugin
# ---------------------------------------------------------------------------

juce_add_binary_data(SpotlightPresets
    HEADER_NAME SpotlightPresets.h
    NAMESPACE   SPPresets
    SOURCES
        Presets/house_lead.json
        Presets/disco_silk.json
        Presets/french_filtered.json
        Presets/radio.json
        Presets/chop_punchy.json
        Presets/natural.json
        Presets/pop_shine.json
        Presets/soul_warm.json
        Presets/rap_front.json
        Presets/airy_backs.json
        Presets/podcast_clear.json
        Presets/telephone.json)
set_target_properties(SpotlightPresets PROPERTIES POSITION_INDEPENDENT_CODE ON)

# Lumi's poses and particles (scripts/make_lumi_frames.sh)
file(GLOB SP_LUMI_FRAMES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/Assets/lumi_*.png ${CMAKE_CURRENT_SOURCE_DIR}/Assets/fx_*.png)
gk_add_art(SpotlightArt
    HEADER_NAME SpotlightArt.h
    NAMESPACE   SPArt
    SOURCES     ${SP_LUMI_FRAMES})

add_library(SpotlightCode INTERFACE)
target_sources(SpotlightCode INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/analysis/Analyzer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/stages/InputStage.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/stages/Leveler.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/stages/DeEsser.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/stages/ResonanceSuppressor.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/stages/FetComp.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/stages/ToneEQ.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/stages/Saturator.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/stages/Doubler.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/stages/Ambience.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/stages/AutoGain.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/stages/Limiter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/SpotlightEngine.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/SpotlightProcessor.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/SpotlightEditor.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/ui/LumiMascot.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/ui/EqCurve.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/ui/StageUI.cpp)
target_include_directories(SpotlightCode INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/Source)
target_link_libraries(SpotlightCode INTERFACE
    groove::groove_core
    GrooveCoreAssets
    SpotlightPresets
    SpotlightArt
    juce::juce_audio_utils
    juce::juce_dsp)
target_compile_definitions(SpotlightCode INTERFACE
    SP_PRODUCT_NAME="${SP_PRODUCT_NAME}"
    GK_SUITE_NAME="${GK_SUITE_NAME}"
    GK_COMPANY_NAME="${GK_COMPANY_NAME}"
    SP_VERSION_STRING="${SP_VERSION}"
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_MODAL_LOOPS_PERMITTED=0)

if(GK_COPY_PLUGINS)
    set(_sp_copy TRUE)
else()
    set(_sp_copy FALSE)
endif()

juce_add_plugin(Spotlight
    PRODUCT_NAME                "${SP_PRODUCT_NAME}"
    COMPANY_NAME                "${GK_COMPANY_NAME}"
    BUNDLE_ID                   "${SP_BUNDLE_ID}"
    VERSION                     "${SP_VERSION}"
    PLUGIN_MANUFACTURER_CODE    ${GK_MANUFACTURER_CODE}
    PLUGIN_CODE                 ${SP_PLUGIN_CODE}
    FORMATS                     VST3 AU Standalone
    ICON_BIG                    ${CMAKE_CURRENT_SOURCE_DIR}/Assets/app_icon.png  # Lumi (app icon, macOS and Windows)
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT  "The standalone app processes your audio input."
    HARDENED_RUNTIME_ENABLED    TRUE
    HARDENED_RUNTIME_OPTIONS    com.apple.security.device.audio-input
    AU_MAIN_TYPE                kAudioUnitType_Effect
    VST3_CATEGORIES             Fx Dynamics EQ
    DESCRIPTION                 "One-knob vocal chain (${GK_SUITE_NAME})"
    COPY_PLUGIN_AFTER_BUILD     ${_sp_copy})

target_sources(Spotlight PRIVATE Source/PluginEntry.cpp)
target_link_libraries(Spotlight PRIVATE
    SpotlightCode
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags)
gk_enable_warnings(Spotlight)
gk_bundle_art(Spotlight SpotlightArt)
