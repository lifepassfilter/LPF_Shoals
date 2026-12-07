cmake_minimum_required(VERSION 3.22)
project(LPF_Shoals VERSION 0.1.2)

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

set(SHOALS_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND SHOALS_FORMATS AU)
endif()

juce_add_binary_data(ShoalsAssets SOURCES
    fonts/AtkinsonHyperlegible-Regular.ttf
    fonts/AtkinsonHyperlegible-Bold.ttf
    fonts/OpenDyslexic-Regular.otf
    fonts/OpenDyslexic-Bold.otf
    fonts/Rajdhani-Bold.ttf)

juce_add_plugin(LPF_Shoals
    COMPANY_NAME "Life Pass Filter"
    COMPANY_WEBSITE "https://lifepassfilter.com"
    BUNDLE_ID "com.lifepassfilter.shoals"
    PLUGIN_MANUFACTURER_CODE Lpfx
    PLUGIN_CODE Shl1
    PRODUCT_NAME "Shoals"
    FORMATS ${SHOALS_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth)

target_sources(LPF_Shoals PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Spatial.cpp)
target_include_directories(LPF_Shoals PRIVATE Source)
target_compile_definitions(LPF_Shoals PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(LPF_Shoals
    PRIVATE ShoalsAssets juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags
           juce::juce_recommended_lto_flags
           juce::juce_recommended_warning_flags)

# Offline render test (no GUI): renders every output format through the processor.
option(SHOALS_BUILD_TESTS "Build offline render test" OFF)
if(SHOALS_BUILD_TESTS)
    juce_add_console_app(ShoalsRenderTest PRODUCT_NAME "ShoalsRenderTest")
    target_sources(ShoalsRenderTest PRIVATE Tests/RenderTest.cpp Source/PluginProcessor.cpp Source/Spatial.cpp)
    target_include_directories(ShoalsRenderTest PRIVATE Source)
    target_compile_definitions(ShoalsRenderTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 SHOALS_NO_EDITOR=1
        JucePlugin_Name="Shoals" JUCE_STANDALONE_APPLICATION=1)
    target_link_libraries(ShoalsRenderTest PRIVATE juce::juce_audio_processors juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
    enable_testing()
    add_test(NAME render_formats_and_determinism COMMAND ShoalsRenderTest WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
endif()

# Editor snapshots (developer tool): renders every page to PNG.
option(SHOALS_BUILD_SNAPSHOT "Build the editor snapshot tool" OFF)
if(SHOALS_BUILD_SNAPSHOT)
    juce_add_console_app(ShoalsSnapshot PRODUCT_NAME "ShoalsSnapshot")
    target_sources(ShoalsSnapshot PRIVATE Tests/Snapshot.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/Spatial.cpp)
    target_include_directories(ShoalsSnapshot PRIVATE Source)
    target_compile_definitions(ShoalsSnapshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1
        JucePlugin_Name="Shoals")
    target_link_libraries(ShoalsSnapshot PRIVATE ShoalsAssets juce::juce_audio_utils
        PUBLIC juce::juce_recommended_config_flags)
endif()
