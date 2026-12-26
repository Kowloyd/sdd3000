set(formats VST3 Standalone)
if(APPLE)
    list(APPEND formats AU)
endif()

juce_add_plugin(RackDelayPlugin
    PRODUCT_NAME "${PRODUCT_TITLE}"
    COMPANY_NAME "Independent"
    BUNDLE_ID "com.independent.rackdelay64"
    PLUGIN_MANUFACTURER_CODE Indp
    PLUGIN_CODE Rd64
    FORMATS ${formats}
    VST3_CATEGORIES Fx Delay
    AU_MAIN_TYPE kAudioUnitType_Effect
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "Audio input is processed by the delay."
    COPY_PLUGIN_AFTER_BUILD ${RACKDELAY_INSTALL_PLUGIN})

juce_add_binary_data(RackDelayPresetData
    HEADER_NAME RackDelayPresets.h
    NAMESPACE RackDelayPresets
    SOURCES ../presets/factory.json)

juce_add_binary_data(RackDelayFontData
    HEADER_NAME RackDelayFonts.h
    NAMESPACE RackDelayFonts
    SOURCES ../assets/fonts/Barlow-Medium.ttf ../assets/fonts/Barlow-Bold.ttf)

target_sources(RackDelayPlugin PRIVATE
    Parameters.cpp
    PluginEditor.cpp
    PluginProcessor.cpp
    PresetManager.cpp
    gui/Controls.cpp
    gui/Displays.cpp
    gui/FrontPanel.cpp
    gui/PresetBar.cpp
    gui/Theme.cpp)

target_compile_definitions(RackDelayPlugin PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(RackDelayPlugin
    PRIVATE rackdelay_dsp RackDelayPresetData RackDelayFontData juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)
