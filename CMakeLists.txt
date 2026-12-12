cmake_minimum_required(VERSION 3.22)

# Apple Silicon only, native build. Must be set before project().
set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "" FORCE)
set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "" FORCE)

project(DB01Companion VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

# JUCE location: pass -DJUCE_DIR=/path/to/JUCE to override.
set(JUCE_DIR "$ENV{HOME}/Developer/JUCE" CACHE PATH "Path to the JUCE framework")
if(NOT EXISTS "${JUCE_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "JUCE not found at ${JUCE_DIR}. Pass -DJUCE_DIR=<path>.")
endif()
add_subdirectory("${JUCE_DIR}" JUCE EXCLUDE_FROM_ALL)

# Release builds (scripts/build.sh) turn this off so building never touches ~/Library/Audio/Plug-Ins.
option(DB01_COPY_PLUGINS "Copy VST3/AU into ~/Library/Audio/Plug-Ins after building" ON)

# GUI-free modules shared by the plug-in and the tests.
set(CORE_SOURCES
    Source/Core/Pattern.cpp
    Source/Core/MidiBytes.cpp
    Source/Core/StateCodec.cpp
    Source/Core/PanelModel.cpp
    Source/Core/AppSettings.cpp
    Source/Core/Capabilities.cpp
    Source/Bridge/BridgeProtocol.cpp
    Source/Bridge/SeqProtocol.cpp
    Source/Engine/StepPlayer.cpp
    Source/Engine/PatternEditor.cpp
    Source/Engine/NoteLink.cpp
    Source/Routing/IdentityAssignment.cpp
    Source/Routing/ReturnMonitor.cpp
    Source/Routing/MidiLog.cpp)

set(APP_SOURCES
    Source/Routing/DirectMidiOutput.cpp
    Source/Plugin/Parameters.cpp
    Source/Plugin/PluginProcessor.cpp
    Source/Plugin/NoteLinkTimer.cpp
    Source/Engine/PanelControl.cpp
    Source/Bridge/SeqSession.cpp
    Source/Gui/DbFont.cpp
    Source/Gui/Draw.cpp
    Source/Gui/MenuBarItem.cpp
    Source/Gui/PanelKeys.cpp
    Source/Gui/PanelView.cpp
    Source/Gui/FullSizeView.cpp
    Source/Gui/PerfView.cpp
    Source/Gui/MonitorView.cpp
    Source/Gui/PluginEditor.cpp)

set(COMMON_DEFINITIONS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_REPORT_APP_USAGE=0)

# Instrument (not MIDI effect): Live hosts VST3 instruments and routes their MIDI out. Same vendor and category as
# the SYNTRX II Companion, so the machines sit together in the host's browser.
juce_add_plugin(DB01Companion
    PRODUCT_NAME "DB-01 Companion"
    COMPANY_NAME "Dorcula"
    BUNDLE_ID "com.dorcula.db01companion"
    PLUGIN_MANUFACTURER_CODE Dorc
    PLUGIN_CODE Db01
    ICON_BIG Resources/app_icon.png
    FORMATS VST3 AU Standalone
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    VST3_CATEGORIES Instrument Tools
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    COPY_PLUGIN_AFTER_BUILD ${DB01_COPY_PLUGINS}   # -> ~/Library/Audio/Plug-Ins/VST3 and /Components
    VST3_AUTO_MANIFEST TRUE)

target_sources(DB01Companion PRIVATE ${CORE_SOURCES} ${APP_SOURCES})
target_include_directories(DB01Companion PRIVATE Source)
target_compile_definitions(DB01Companion PUBLIC ${COMMON_DEFINITIONS})
target_link_libraries(DB01Companion
    PRIVATE
        juce::juce_audio_utils
        juce::juce_osc
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
target_compile_options(DB01Companion PRIVATE -Werror $<$<CONFIG:Release>:-O3 -mcpu=apple-m1>)

# Unit tests: console app over the GUI-free modules.
juce_add_console_app(DB01Tests PRODUCT_NAME "DB01Tests")
target_sources(DB01Tests PRIVATE
    ${CORE_SOURCES}
    tests/TestMain.cpp
    tests/PatternTests.cpp
    tests/MidiBytesTests.cpp
    tests/StateCodecTests.cpp
    tests/StepPlayerTests.cpp
    tests/PanelModelTests.cpp
    tests/RoutingTests.cpp
    tests/SeqProtocolTests.cpp
    tests/NoteLinkTests.cpp
    tests/AppSettingsTests.cpp
    tests/CapabilitiesTests.cpp)
target_include_directories(DB01Tests PRIVATE Source)
target_compile_definitions(DB01Tests PRIVATE ${COMMON_DEFINITIONS} JUCE_UNIT_TESTS=1)
target_link_libraries(DB01Tests
    PRIVATE
        juce::juce_audio_devices
        juce::juce_events
        juce::juce_osc
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
target_compile_options(DB01Tests PRIVATE -Werror)

# Offscreen panel renderer for visual review (tools/PanelSnapshot.cpp).
juce_add_console_app(PanelSnapshot PRODUCT_NAME "PanelSnapshot")
target_sources(PanelSnapshot PRIVATE tools/PanelSnapshot.cpp ${CORE_SOURCES} ${APP_SOURCES})
target_include_directories(PanelSnapshot PRIVATE Source)
target_compile_definitions(PanelSnapshot PRIVATE ${COMMON_DEFINITIONS} JucePlugin_Name="DB-01 Companion")
target_compile_options(PanelSnapshot PRIVATE -Werror)
target_link_libraries(PanelSnapshot
    PRIVATE
        juce::juce_audio_utils
        juce::juce_osc
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

# Editor check: the real editor on a real window, keys delivered through the peer (tests/EditorCheck.cpp).
juce_add_console_app(EditorCheck PRODUCT_NAME "EditorCheck")
target_sources(EditorCheck PRIVATE tests/EditorCheck.cpp ${CORE_SOURCES} ${APP_SOURCES})
target_include_directories(EditorCheck PRIVATE Source)
# JUCE_MODAL_LOOPS_PERMITTED: the check pumps the message loop itself (runDispatchLoopUntil) between key presses
target_compile_definitions(EditorCheck PRIVATE ${COMMON_DEFINITIONS} JucePlugin_Name="DB-01 Companion" JUCE_MODAL_LOOPS_PERMITTED=1)
target_compile_options(EditorCheck PRIVATE -Werror)
target_link_libraries(EditorCheck
    PRIVATE
        juce::juce_audio_utils
        juce::juce_osc
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

# Integration check: the real processor without a host (host MIDI output, so nothing reaches CoreMIDI).
juce_add_console_app(ProcessorCheck PRODUCT_NAME "ProcessorCheck")
target_sources(ProcessorCheck PRIVATE tests/ProcessorCheck.cpp ${CORE_SOURCES} ${APP_SOURCES})
target_include_directories(ProcessorCheck PRIVATE Source)
target_compile_definitions(ProcessorCheck PRIVATE ${COMMON_DEFINITIONS} JucePlugin_Name="DB-01 Companion")
target_compile_options(ProcessorCheck PRIVATE -Werror)
target_link_libraries(ProcessorCheck
    PRIVATE
        juce::juce_audio_utils
        juce::juce_osc
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
