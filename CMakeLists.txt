cmake_minimum_required(VERSION 3.22)

# macOS: binario universal (Apple Silicon + Intel). Precisa vir ANTES do project().
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
# Windows: runtime estatico (o usuario nao precisa instalar o VC++ Redistributable)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(BBDDelay VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(BBD_BUILD_STANDALONE "Compilar tambem o app Standalone (para testar sem DAW)" OFF)
option(BBD_BUILD_TESTS      "Compilar os testes do motor DSP"                         OFF)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.8
    GIT_SHALLOW    ON)
FetchContent_MakeAvailable(JUCE)

set(BBD_FORMATS VST3)
if(BBD_BUILD_STANDALONE)
    list(APPEND BBD_FORMATS Standalone)
endif()

juce_add_plugin(BBDDelay
    COMPANY_NAME                "BBD Labs"
    PLUGIN_MANUFACTURER_CODE    Bbdl
    PLUGIN_CODE                 Bbd1
    FORMATS                     ${BBD_FORMATS}
    PRODUCT_NAME                "BBD Delay"
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    VST3_CATEGORIES             Fx Delay)

target_sources(BBDDelay PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h
    Source/BBDDelay.h)

target_compile_definitions(BBDDelay PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(BBDDelay
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(BBD_BUILD_TESTS)
    enable_testing()
    add_executable(bbd_dsp_test Tests/dsp_test.cpp)
    add_test(NAME dsp COMMAND bbd_dsp_test)
endif()
