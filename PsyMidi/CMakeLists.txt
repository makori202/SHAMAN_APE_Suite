juce_add_plugin(PsyMidi
    COMPANY_NAME "SHAMAN APE"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE ShAp
    PLUGIN_CODE PsMd
    FORMATS VST3
    VST3_CATEGORIES Instrument
    PRODUCT_NAME "PsyMidi"
)

juce_add_binary_data(PsyMidiAssets SOURCES
    Resources/emblem.png
    Resources/logo.png
)

target_sources(PsyMidi PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
)

target_compile_definitions(PsyMidi PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(PsyMidi PRIVATE
    PsyMidiAssets
    juce::juce_audio_utils
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)
