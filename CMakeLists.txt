cmake_minimum_required(VERSION 3.22)

# Link the C++ runtime statically on Windows so the plugin runs without the Visual C++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
# macOS: one binary for Apple silicon and Intel.
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")

project(PingPongDelay VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(PPD_BUILD_TESTS "Build the standalone DSP tests" OFF)
option(PPD_BUILD_TOOLS "Build the UI snapshot tool (renders the editor to a PNG)" OFF)
set(JUCE_PATH "" CACHE PATH "Path to an existing JUCE checkout. Leave empty to download JUCE 8.0.6.")

# ---------------------------------------------------------------- JUCE
if(JUCE_PATH)
    add_subdirectory("${JUCE_PATH}" juce EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.6
        GIT_SHALLOW    ON)
    FetchContent_MakeAvailable(JUCE)
endif()

# ---------------------------------------------------------------- Plugin
set(PPD_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND PPD_FORMATS AU)
endif()

juce_add_plugin(PingPongDelay
    COMPANY_NAME                "Ping-Pong Audio"
    PLUGIN_MANUFACTURER_CODE    Ppau
    PLUGIN_CODE                 Ppd1
    FORMATS                     ${PPD_FORMATS}
    PRODUCT_NAME                "Ping-Pong Delay"
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    VST3_CATEGORIES             Fx Delay
    AU_MAIN_TYPE                kAudioUnitType_Effect
    BUNDLE_ID                   com.pingpongaudio.pingpongdelay)

# The Manrope typeface (SIL Open Font License), compiled into the plugin.
juce_add_binary_data(PPDAssets SOURCES
    Assets/Fonts/Manrope-ExtraLight.ttf
    Assets/Fonts/Manrope-Light.ttf
    Assets/Fonts/Manrope-Regular.ttf
    Assets/Fonts/Manrope-Medium.ttf
    Assets/Fonts/Manrope-SemiBold.ttf)

set(PPD_SOURCES
    Source/PingPongEngine.h
    Source/PluginProcessor.h
    Source/PluginProcessor.cpp
    Source/PluginEditor.h
    Source/PluginEditor.cpp
    Source/StageComponent.h
    Source/StageComponent.cpp
    Source/PremiumLookAndFeel.h
    Source/Widgets.h
    Source/UiCommon.h)

target_sources(PingPongDelay PRIVATE ${PPD_SOURCES})

target_compile_definitions(PingPongDelay PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_MODAL_LOOPS_PERMITTED=0)

target_include_directories(PingPongDelay PRIVATE Source)

target_link_libraries(PingPongDelay
    PRIVATE
        PPDAssets
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------- Optional: DSP tests
if(PPD_BUILD_TESTS)
    enable_testing()
    add_executable(engine_test tests/engine_test.cpp)
    target_include_directories(engine_test PRIVATE Source)
    add_test(NAME engine_test COMMAND engine_test)
endif()

# ---------------------------------------------------------------- Optional: UI snapshot tool
if(PPD_BUILD_TOOLS)
    juce_add_console_app(PingPongSnapshot PRODUCT_NAME "PingPongSnapshot")
    target_sources(PingPongSnapshot PRIVATE
        tests/snapshot_main.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/StageComponent.cpp)
    target_include_directories(PingPongSnapshot PRIVATE Source)
    target_compile_definitions(PingPongSnapshot PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JUCE_MODAL_LOOPS_PERMITTED=1
        JucePlugin_Name="Ping-Pong Delay")
    target_link_libraries(PingPongSnapshot
        PRIVATE PPDAssets juce::juce_audio_utils
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()
