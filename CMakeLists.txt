cmake_minimum_required(VERSION 3.22)

project(SNARE_DEBLEEDER VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
if(NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)  # Universal: Apple Silicon + Intel
endif()
# Windows: link the C++ runtime statically, so the plugin runs without the VC++ redistributable installed
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
# CI turns this off (copying into system plugin folders needs admin rights on Windows)
option(DEBLEEDER_COPY_PLUGIN "Copy the built plugin into the system plugin folders" ON)

add_subdirectory(JUCE)

# ---- formats. AAX is added when the Avid AAX SDK is found (shared with the SCUMVERB project by default).
#      Note: Pro Tools only loads AAX plugins that are PACE-signed; unsigned builds run in Pro Tools Developer only.
set(DEBLEEDER_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND DEBLEEDER_FORMATS AU)
endif()
set(AAX_SDK_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../Drum Reverb Plugin/SDKs/aax-sdk" CACHE PATH "Path to the Avid AAX SDK")
if(EXISTS "${AAX_SDK_PATH}/Interfaces")
    juce_set_aax_sdk_path("${AAX_SDK_PATH}")
    list(APPEND DEBLEEDER_FORMATS AAX)
    message(STATUS "AAX SDK found - building AAX")
else()
    message(STATUS "AAX SDK not found at ${AAX_SDK_PATH} - skipping AAX")
endif()

juce_add_plugin(SnareDebleeder
    PRODUCT_NAME "Snare Debleeder"
    COMPANY_NAME "Scumlight Studio"
    COMPANY_WEBSITE ""
    BUNDLE_ID "com.scumlightstudio.snaredebleeder"
    PLUGIN_MANUFACTURER_CODE Scml
    PLUGIN_CODE Sdbl
    DESCRIPTION "One-knob cymbal bleed reduction for snare mics"
    FORMATS ${DEBLEEDER_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD ${DEBLEEDER_COPY_PLUGIN}
    VST3_CATEGORIES Fx Dynamics
    AU_MAIN_TYPE kAudioUnitType_Effect
    AAX_CATEGORY AAX_ePlugInCategory_Dynamics)

juce_add_binary_data(DebleederAssets SOURCES Assets/logo.png)

target_sources(SnareDebleeder PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)
target_include_directories(SnareDebleeder PRIVATE Source)
target_compile_definitions(SnareDebleeder PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(SnareDebleeder
    PRIVATE
        DebleederAssets
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags)

# ---- offline renderer: runs the DSP over a WAV (latency removed) for comparison with the reference model
juce_add_console_app(RenderTool PRODUCT_NAME "RenderTool")
target_sources(RenderTool PRIVATE Tests/RenderTool.cpp)
target_include_directories(RenderTool PRIVATE Source)
target_compile_definitions(RenderTool PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
if(APPLE)
    set_target_properties(RenderTool PROPERTIES OSX_ARCHITECTURES arm64)
endif()
target_link_libraries(RenderTool PRIVATE juce::juce_audio_formats juce::juce_recommended_config_flags)

# ---- host test: loads the built VST3 like a DAW, checks latency/bypass/state, screenshots the editor
juce_add_console_app(HostTest PRODUCT_NAME "HostTest")
target_sources(HostTest PRIVATE Tests/HostTest.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(HostTest PRIVATE Source)
target_compile_definitions(HostTest PRIVATE
    JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
    JucePlugin_Name="Snare Debleeder" JucePlugin_VersionString="${PROJECT_VERSION}")
if(APPLE)
    set_target_properties(HostTest PROPERTIES OSX_ARCHITECTURES arm64)
endif()
target_link_libraries(HostTest PRIVATE DebleederAssets juce::juce_audio_utils juce::juce_recommended_config_flags)
