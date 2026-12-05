juce_add_plugin(PsyLock
    COMPANY_NAME "SHAMAN APE"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE ShAp
    PLUGIN_CODE PsLk
    FORMATS VST3
    VST3_CATEGORIES Fx Dynamics
    PRODUCT_NAME "PsyLock"
)

juce_add_binary_data(PsyLockAssets SOURCES
    Resources/emblem.png
    Resources/logo.png
)

target_sources(PsyLock PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
)

target_compile_definitions(PsyLock PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(PsyLock PRIVATE
    PsyLockAssets
    juce::juce_audio_utils
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)
