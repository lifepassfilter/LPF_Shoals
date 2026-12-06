cmake_minimum_required(VERSION 3.22)
project(LPF_GRMotion VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")

# JUCE: either point JUCE_DIR at a local checkout, or let CMake download it.
if(DEFINED JUCE_DIR AND EXISTS "${JUCE_DIR}/CMakeLists.txt")
    add_subdirectory(${JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(GRM_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND GRM_FORMATS AU)
endif()

juce_add_binary_data(GRMotionAssets SOURCES
    fonts/AtkinsonHyperlegible-Regular.ttf
    fonts/AtkinsonHyperlegible-Bold.ttf
    fonts/OpenDyslexic-Regular.otf
    fonts/OpenDyslexic-Bold.otf
    fonts/Rajdhani-Bold.ttf)

juce_add_plugin(LPF_GRMotion
    COMPANY_NAME "Life Pass Filter"
    COMPANY_WEBSITE "https://lifepassfilter.com"
    BUNDLE_ID "com.lifepassfilter.grmotion"
    PLUGIN_MANUFACTURER_CODE Lpfx
    PLUGIN_CODE Grm1
    PRODUCT_NAME "GR Motion"
    FORMATS ${GRM_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth)

target_sources(LPF_GRMotion PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Spatial.cpp)
target_include_directories(LPF_GRMotion PRIVATE Source)
target_compile_definitions(LPF_GRMotion PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(LPF_GRMotion
    PRIVATE GRMotionAssets juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags
           juce::juce_recommended_lto_flags
           juce::juce_recommended_warning_flags)

# Offline render test (no GUI): renders every output format through the processor.
option(GRM_BUILD_TESTS "Build offline render test" OFF)
if(GRM_BUILD_TESTS)
    juce_add_console_app(GRMotionRenderTest PRODUCT_NAME "GRMotionRenderTest")
    target_sources(GRMotionRenderTest PRIVATE Tests/RenderTest.cpp Source/PluginProcessor.cpp Source/Spatial.cpp)
    target_include_directories(GRMotionRenderTest PRIVATE Source)
    target_compile_definitions(GRMotionRenderTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 GRM_NO_EDITOR=1
        JucePlugin_Name="GR Motion" JUCE_STANDALONE_APPLICATION=1)
    target_link_libraries(GRMotionRenderTest PRIVATE juce::juce_audio_processors juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
    enable_testing()
    add_test(NAME render_formats_and_determinism COMMAND GRMotionRenderTest WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
endif()

# Editor snapshots (developer tool): renders every page to PNG.
option(GRM_BUILD_SNAPSHOT "Build the editor snapshot tool" OFF)
if(GRM_BUILD_SNAPSHOT)
    juce_add_console_app(GRMotionSnapshot PRODUCT_NAME "GRMotionSnapshot")
    target_sources(GRMotionSnapshot PRIVATE Tests/Snapshot.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/Spatial.cpp)
    target_include_directories(GRMotionSnapshot PRIVATE Source)
    target_compile_definitions(GRMotionSnapshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1
        JucePlugin_Name="GR Motion")
    target_link_libraries(GRMotionSnapshot PRIVATE GRMotionAssets juce::juce_audio_utils
        PUBLIC juce::juce_recommended_config_flags)
endif()
