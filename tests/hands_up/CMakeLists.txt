# HANDS UP test suite (Catch2 v3): ctest --test-dir build -R hu_
juce_add_console_app(hu_tests PRODUCT_NAME "hu_tests")
target_sources(hu_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../TestMain.cpp
    HuTests.cpp)
target_include_directories(hu_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/../common)
target_link_libraries(hu_tests PRIVATE
    HandsUpCode
    Catch2::Catch2
    juce::juce_recommended_config_flags)
target_compile_definitions(hu_tests PRIVATE JUCE_STANDALONE_APPLICATION=1)
gk_enable_warnings(hu_tests)

catch_discover_tests(hu_tests
    TEST_PREFIX "hu_"
    DISCOVERY_MODE PRE_TEST
    PROPERTIES TIMEOUT 900)

# Editor screenshots: build/tests/hands_up/hu_screenshots_artefacts/Release/hu_screenshots <dir>
juce_add_console_app(hu_screenshots PRODUCT_NAME "hu_screenshots")
target_sources(hu_screenshots PRIVATE HuScreenshots.cpp)
target_include_directories(hu_screenshots PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../common)
target_link_libraries(hu_screenshots PRIVATE HandsUpCode juce::juce_recommended_config_flags)
target_compile_definitions(hu_screenshots PRIVATE JUCE_STANDALONE_APPLICATION=1)
