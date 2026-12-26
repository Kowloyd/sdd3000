add_executable(DspTests DspTests.cpp HardwareTests.cpp RegenerationTests.cpp ModulationTests.cpp OutputTests.cpp AllocationCounter.cpp)
target_link_libraries(DspTests PRIVATE rackdelay_dsp rackdelay_warnings)
add_test(NAME dsp COMMAND DspTests)

add_executable(OfflineRender ../tools/OfflineRender.cpp)
target_link_libraries(OfflineRender PRIVATE rackdelay_dsp rackdelay_warnings)

if(RACKDELAY_BUILD_PLUGIN)
    # The plug-in's own classes, without a host around them.
    juce_add_console_app(PresetTests)
    target_sources(PresetTests PRIVATE PresetTests.cpp PanelTests.cpp
        ../plugin/Parameters.cpp ../plugin/PluginEditor.cpp ../plugin/PluginProcessor.cpp
        ../plugin/PresetManager.cpp
        ../plugin/gui/Controls.cpp ../plugin/gui/Displays.cpp ../plugin/gui/FrontPanel.cpp
        ../plugin/gui/PresetBar.cpp ../plugin/gui/Theme.cpp)
    target_include_directories(PresetTests PRIVATE ../plugin)
    target_compile_definitions(PresetTests PRIVATE
        FACTORY_JSON="${PROJECT_SOURCE_DIR}/presets/factory.json" JucePlugin_Name="RackDelay test" JucePlugin_Manufacturer="Independent" JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(PresetTests PRIVATE rackdelay_dsp RackDelayPresetData RackDelayFontData
        juce::juce_audio_utils juce::juce_recommended_config_flags)
    add_test(NAME presets COMMAND PresetTests)

    juce_add_console_app(PluginHostTest)
    target_sources(PluginHostTest PRIVATE PluginHostTest.cpp)
    target_compile_definitions(PluginHostTest PRIVATE
        JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(PluginHostTest PRIVATE
        juce::juce_audio_processors juce::juce_recommended_config_flags)
    add_dependencies(PluginHostTest RackDelayPlugin_VST3)
    add_test(NAME vst3_host
        COMMAND PluginHostTest "$<TARGET_GENEX_EVAL:RackDelayPlugin_VST3,$<TARGET_PROPERTY:RackDelayPlugin_VST3,JUCE_PLUGIN_ARTEFACT_FILE>>")
endif()
