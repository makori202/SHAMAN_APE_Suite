cmake_minimum_required(VERSION 3.22)
project(SHAMAN_APE_Suite VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
)
FetchContent_MakeAvailable(JUCE)

set(SA_SHARED_DIR ${CMAKE_CURRENT_SOURCE_DIR}/shared)

# Shared finishing steps for the plugins that use the common SHAMAN APE framework (shared/ folder).
function(sa_finish NAME)
    juce_add_binary_data(${NAME}Assets SOURCES
        ${SA_SHARED_DIR}/Resources/emblem.png
        ${SA_SHARED_DIR}/Resources/logo.png)
    target_sources(${NAME} PRIVATE ${ARGN})
    target_include_directories(${NAME} PRIVATE ${SA_SHARED_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/Source)
    target_compile_definitions(${NAME} PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0)
    target_link_libraries(${NAME}
        PRIVATE ${NAME}Assets juce::juce_audio_utils
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
endfunction()

# Windows, VST3 only. Order = build order.
foreach(plugin PsyLock PsyBass PsyMidi PsyGate PsyWide PsyClip PsyRiser PsyMorphFX PsyRamp PsyEcho PsyRoll)
    add_subdirectory(${plugin})
endforeach()
