# Outils de verification (option HUSH_TOOLS) : rendu de l'interface en PNG et test du debruiteur.
juce_add_console_app(HushTool PRODUCT_NAME "HushTool")
target_sources(HushTool PRIVATE
    render.cpp
    ${CMAKE_SOURCE_DIR}/PluginProcessor.cpp
    ${CMAKE_SOURCE_DIR}/PluginEditor.cpp
    ${CMAKE_SOURCE_DIR}/NineHandsWindow.cpp)
target_include_directories(HushTool PRIVATE ${CMAKE_SOURCE_DIR})
target_compile_definitions(HushTool PRIVATE
    JucePlugin_Name="Hush" JucePlugin_VersionString="${PROJECT_VERSION}"
    JUCE_MODAL_LOOPS_PERMITTED=1
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
    JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_USE_XSHM=0
    JUCE_ALSA=0 JUCE_JACK=0)
target_link_libraries(HushTool PRIVATE HushData juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
