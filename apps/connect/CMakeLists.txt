# ---------------------------------------------------------------------------
# Groove Knobs Connect — the desktop app that installs, updates and
# uninstalls the suite's plug-ins (see README.md here).
#   ConnectCore          INTERFACE target: the pure logic (catalog, detection,
#                        versions, statuses, signed manifest, transparent
#                        install steps), juce_core + juce_cryptography — app + tests
#   ConnectMacSystem     INTERFACE target: Security.framework / NSWorkspace /
#                        osascript calls (MacSystem.mm; stubs elsewhere)
#   GrooveKnobsConnect   the GUI app ("Groove Knobs Connect.app" / ".exe")
#   connect_tests        Catch2 tests of ConnectCore (no network)
# ---------------------------------------------------------------------------

add_library(ConnectCore INTERFACE)
target_sources(ConnectCore INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/ConnectCore.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/Transparent.cpp)
target_include_directories(ConnectCore INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/Source)
target_link_libraries(ConnectCore INTERFACE juce::juce_cryptography)

add_library(ConnectMacSystem INTERFACE)
if(APPLE)
    target_sources(ConnectMacSystem INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/Source/MacSystem.mm)
    target_link_libraries(ConnectMacSystem INTERFACE "-framework Security" "-framework CoreServices" "-framework AppKit")
else()
    target_sources(ConnectMacSystem INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/Source/MacSystem.cpp)
endif()
target_include_directories(ConnectMacSystem INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/Source)

# The manifest's public key must be embedded in a release (scripts/make_connect_manifest_key.sh)
file(READ ${CMAKE_CURRENT_SOURCE_DIR}/Source/ManifestKey.h CONNECT_MANIFEST_KEY_H)
if(CONNECT_MANIFEST_KEY_H MATCHES "manifestModulusHex = \"\";")
    message(WARNING "Groove Knobs Connect: no manifest public key in Source/ManifestKey.h "
                    "(run scripts/make_connect_manifest_key.sh before a release)")
endif()

# Images (PNG, from web-assets/ by scripts/prepare_connect_assets.sh)
file(GLOB CONNECT_ASSET_FILES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/*.png
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/plugins/*.png)
juce_add_binary_data(ConnectAssets
    HEADER_NAME ConnectAssets.h
    NAMESPACE   ConnectAssets
    SOURCES     ${CONNECT_ASSET_FILES})

# CFBundleURLTypes (gkconnect://), merged into the app's Info.plist
file(READ ${CMAKE_CURRENT_SOURCE_DIR}/Info-merge.plist CONNECT_PLIST_MERGE)

juce_add_gui_app(GrooveKnobsConnect
    PRODUCT_NAME        "${CONNECT_PRODUCT_NAME}"
    VERSION             "${CONNECT_VERSION}"
    BUNDLE_ID           "${CONNECT_BUNDLE_ID}"
    COMPANY_NAME        "${GK_COMPANY_NAME}"
    ICON_BIG            ${CMAKE_CURRENT_SOURCE_DIR}/assets/suite_icon.png
    COMPANY_COPYRIGHT   "LALZIN"
    PLIST_TO_MERGE      "${CONNECT_PLIST_MERGE}"
    MICROPHONE_PERMISSION_ENABLED FALSE
    HARDENED_RUNTIME_ENABLED TRUE)

target_sources(GrooveKnobsConnect PRIVATE
    Source/Main.cpp
    Source/MainComponent.cpp
    Source/ConnectViews.cpp
    Source/Theme.cpp
    Source/Api.cpp
    Source/AppSettings.cpp
    Source/Platform.cpp
    Source/ConnectStrings.cpp
    Source/DemoData.cpp)

target_compile_definitions(GrooveKnobsConnect PRIVATE
    CONNECT_VERSION_STRING="${CONNECT_VERSION}"
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_MODAL_LOOPS_PERMITTED=0)

target_link_libraries(GrooveKnobsConnect PRIVATE
    ConnectCore
    ConnectMacSystem
    groove::groove_core
    GrooveCoreAssets
    ConnectAssets
    juce::juce_gui_extra
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags)
if(WIN32)
    target_link_libraries(GrooveKnobsConnect PRIVATE version)
endif()
gk_enable_warnings(GrooveKnobsConnect)

# ---------------------------------------------------------------------------
# Tests: ctest -R connect   (or build/apps/connect/connect_tests_artefacts/Release/connect_tests)
# ---------------------------------------------------------------------------
if(GK_BUILD_TESTS)
    juce_add_console_app(connect_tests PRODUCT_NAME "connect_tests")
    target_sources(connect_tests PRIVATE tests/ConnectTests.cpp tests/TransparentTests.cpp)
    target_compile_definitions(connect_tests PRIVATE
        JUCE_STANDALONE_APPLICATION=1
        JUCE_USE_CURL=0
        CONNECT_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")
    target_link_libraries(connect_tests PRIVATE
        ConnectCore
        ConnectMacSystem
        juce::juce_core
        Catch2::Catch2WithMain
        juce::juce_recommended_config_flags)
    gk_enable_warnings(connect_tests)
    include(${catch2_SOURCE_DIR}/extras/Catch.cmake)
    catch_discover_tests(connect_tests DISCOVERY_MODE PRE_TEST)
endif()
