# Spotlight test suite (Catch2 v3): ctest --test-dir build -R sp_
juce_add_console_app(sp_tests PRODUCT_NAME "sp_tests")
target_sources(sp_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../TestMain.cpp
    SpTests.cpp)
target_include_directories(sp_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/../common)
target_link_libraries(sp_tests PRIVATE
    SpotlightCode
    Catch2::Catch2
    juce::juce_recommended_config_flags)
target_compile_definitions(sp_tests PRIVATE JUCE_STANDALONE_APPLICATION=1)
gk_enable_warnings(sp_tests)

catch_discover_tests(sp_tests
    TEST_PREFIX "sp_"
    DISCOVERY_MODE PRE_TEST
    PROPERTIES TIMEOUT 900)

# Editor screenshots: build/tests/spotlight/sp_screenshots_artefacts/Release/sp_screenshots
juce_add_console_app(sp_screenshots PRODUCT_NAME "sp_screenshots")
target_sources(sp_screenshots PRIVATE SpScreenshots.cpp)
target_include_directories(sp_screenshots PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../common)
target_link_libraries(sp_screenshots PRIVATE SpotlightCode juce::juce_recommended_config_flags)
target_compile_definitions(sp_screenshots PRIVATE JUCE_STANDALONE_APPLICATION=1)
gk_enable_warnings(sp_screenshots)
