# hu_render — HANDS UP demo renders (one WAV per roll setting) for listening
juce_add_console_app(hu_render PRODUCT_NAME "hu_render")
target_sources(hu_render PRIVATE Main.cpp)
target_link_libraries(hu_render PRIVATE
    HandsUpCode
    juce::juce_recommended_config_flags)
target_compile_definitions(hu_render PRIVATE JUCE_STANDALONE_APPLICATION=1)
gk_enable_warnings(hu_render)
