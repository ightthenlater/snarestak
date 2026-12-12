cmake_minimum_required(VERSION 3.22)

project(ShellShok VERSION 0.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# shellShoK.vst is a macOS plugin (AU for Logic Pro, plus VST3 for other Mac DAWs).
# SSK_DEV_LINUX lets it compile on Linux for headless testing only.
option(SSK_DEV_LINUX "Allow a headless Linux build for running the tests" OFF)
if(NOT APPLE AND NOT SSK_DEV_LINUX)
    message(FATAL_ERROR "shellShoK builds on macOS. (For headless tests on Linux, pass -DSSK_DEV_LINUX=ON.)")
endif()

if(APPLE)
    # one universal binary for Apple Silicon and Intel Macs, macOS 11 Big Sur or later
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Build a universal binary")
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
endif()

# JUCE: use a local checkout if you have one (-DJUCE_DIR=/path/to/JUCE),
# otherwise it's downloaded automatically.
set(JUCE_DIR "" CACHE PATH "Path to a local JUCE checkout (optional)")
if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 9.0.4
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

if(APPLE)
    set(SSK_FORMATS AU VST3 Standalone)
else()
    set(SSK_FORMATS VST3) # dev/test build only
endif()

# On a Mac, `cmake --build` also installs the plugins into ~/Library/Audio/Plug-Ins
option(SSK_INSTALL_AFTER_BUILD "Copy the built plugins into ~/Library/Audio/Plug-Ins" ON)
if(APPLE AND SSK_INSTALL_AFTER_BUILD)
    set(SSK_COPY TRUE)
else()
    set(SSK_COPY FALSE)
endif()

juce_add_plugin(ShellShok
    PRODUCT_NAME "shellShoK"
    COMPANY_NAME "Later Works"
    COMPANY_WEBSITE "https://laterworks.net"
    BUNDLE_ID "net.laterworks.shellshok"
    PLUGIN_MANUFACTURER_CODE Ltwk
    PLUGIN_CODE Sshk
    DESCRIPTION "Drum trigger and sample layering for kick, snare and toms"
    FORMATS ${SSK_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD ${SSK_COPY}
    VST3_CATEGORIES Fx Drum
    AU_MAIN_TYPE kAudioUnitType_Effect)

target_sources(ShellShok PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/BuiltinSamples.cpp
    Source/Factory.cpp)

# UI fonts (SIL Open Font License, see Resources/Fonts/OFL-*.txt)
juce_add_binary_data(ShellShokFonts
    HEADER_NAME UIFonts.h
    NAMESPACE UIFonts
    SOURCES
        Resources/Fonts/ArchivoExpanded-Black.ttf
        Resources/Fonts/MartianMonoCond-Regular.ttf
        Resources/Fonts/MartianMonoCond-SemiBold.ttf
        Resources/Fonts/MartianMonoCond-ExtraBold.ttf
        Resources/Fonts/BigShouldersDisplay-Black.ttf
        Resources/Fonts/Playfair-Italic.ttf)
set_target_properties(ShellShokFonts PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_link_libraries(ShellShok PRIVATE ShellShokFonts)

# Factory one-shots: every WAV/AIFF in Samples/ is compiled into the plugin
# (kick.wav, kick_room.wav, snare.wav, snare_room.wav, racktom.wav, racktom_room.wav,
#  floortom.wav, floortom_room.wav). Missing ones fall back to synthesized sounds.
file(GLOB SSK_FACTORY_SAMPLES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/Samples/*.wav" "${CMAKE_CURRENT_SOURCE_DIR}/Samples/*.WAV"
    "${CMAKE_CURRENT_SOURCE_DIR}/Samples/*.aif" "${CMAKE_CURRENT_SOURCE_DIR}/Samples/*.aiff")
if(SSK_FACTORY_SAMPLES)
    list(LENGTH SSK_FACTORY_SAMPLES SSK_NUM_SAMPLES)
    message(STATUS "shellShoK: embedding ${SSK_NUM_SAMPLES} factory sample(s)")
    juce_add_binary_data(ShellShokSamples
        HEADER_NAME FactorySamples.h
        NAMESPACE FactorySamples
        SOURCES ${SSK_FACTORY_SAMPLES})
    set_target_properties(ShellShokSamples PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_link_libraries(ShellShok PRIVATE ShellShokSamples)
    target_compile_definitions(ShellShok PRIVATE SSK_HAS_FACTORY=1)
else()
    message(STATUS "shellShoK: no factory samples in Samples/ - using synthesized fallbacks")
endif()

target_compile_definitions(ShellShok PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_REPORT_APP_USAGE=0)

# headless Linux test builds don't need the optional X11/ALSA dev packages
if(SSK_DEV_LINUX AND NOT APPLE)
    target_compile_definitions(ShellShok PUBLIC
        JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_USE_XINPUT=0
        JUCE_ALSA=0 JUCE_JACK=0)
endif()

target_link_libraries(ShellShok
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_formats
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Detector unit test (no JUCE needed)
add_executable(detector_test tests/detector_test.cpp)
target_include_directories(detector_test PRIVATE Source)
enable_testing()
add_test(NAME detector_test COMMAND detector_test)

# Headless end-to-end test of the processor (links the plugin's shared code)
option(SSK_BUILD_HOST_TEST "Build the headless processor test" OFF)
if(SSK_BUILD_HOST_TEST)
    juce_add_console_app(ShellShokHostTest PRODUCT_NAME "ShellShokHostTest")
    target_sources(ShellShokHostTest PRIVATE tests/host_test.cpp)
    # reuse the plugin's compiled JUCE modules + settings instead of compiling them twice
    target_include_directories(ShellShokHostTest PRIVATE $<TARGET_PROPERTY:ShellShok,INCLUDE_DIRECTORIES>)
    target_compile_definitions(ShellShokHostTest PRIVATE $<TARGET_PROPERTY:ShellShok,COMPILE_DEFINITIONS>)
    target_link_libraries(ShellShokHostTest PRIVATE ShellShok juce::juce_recommended_config_flags)
    add_test(NAME host_test COMMAND ShellShokHostTest)
endif()
