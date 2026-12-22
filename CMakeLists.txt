# Builds receivemidispy and its unit tests on macOS with the Command Line Tools
# or CLion, without Xcode. It compiles the same files, with the same
# preprocessor definitions and frameworks, as the Xcode projects that Projucer
# generates, but Projucer doesn't know about it: a source file that is added or
# renamed must also be listed here. Scripts/build-macos-clt.sh drives it.
#
# The JUCE modules are the patched ones under JuceLibraryCode/modules, not the
# JUCE CMake API, which would use an unpatched JUCE.

cmake_minimum_required(VERSION 3.22)

set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Minimum macOS version")

project(receivemidispy LANGUAGES C CXX OBJC OBJCXX)

if(NOT APPLE)
    message(FATAL_ERROR "This CMake build is for macOS only. On Linux, use Builds/LinuxMakefile.")
endif()

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OBJCXX_STANDARD 17)
set(CMAKE_OBJCXX_STANDARD_REQUIRED ON)

# the version of the project, as Projucer puts it in JUCE_APP_VERSION
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/receivemidi.jucer" JUCER)
if(NOT JUCER MATCHES "<JUCERPROJECT[^>]* version=\"([0-9]+)\\.([0-9]+)\\.([0-9]+)\"")
    message(FATAL_ERROR "Couldn't read the version in receivemidi.jucer")
endif()
set(APP_VERSION "${CMAKE_MATCH_1}.${CMAKE_MATCH_2}.${CMAKE_MATCH_3}")
math(EXPR APP_VERSION_HEX "(${CMAKE_MATCH_1} << 16) | (${CMAKE_MATCH_2} << 8) | ${CMAKE_MATCH_3}"
     OUTPUT_FORMAT HEXADECIMAL)

set(APP_SOURCES
    Source/ApplicationCommand.cpp
    Source/ApplicationState.cpp
    Source/MidiSpy.cpp
    Source/MidiSpy_mac.mm
    Source/MidiSpyClient_mac.m
    Source/MpeProfileNegotation.cpp
    Source/ScriptMidiMessageClass.cpp
    Source/ScriptOscClass.cpp
    Source/ScriptUtilClass.cpp
    Source/TerminalColor.cpp
)

set(JUCE_WRAPPERS
    include_juce_audio_basics.mm
    include_juce_audio_devices.mm
    include_juce_core.mm
    include_juce_core_CompilationTime.cpp
    include_juce_core_zlib.c
    include_juce_data_structures.mm
    include_juce_events.mm
    include_juce_javascript.cpp
    include_juce_midi_ci.cpp
    include_juce_osc.cpp
)

# one target; libraryCode is the JuceLibraryCode folder of its .jucer
function(add_receivemidi_executable target libraryCode)
    list(TRANSFORM JUCE_WRAPPERS PREPEND "${libraryCode}/" OUTPUT_VARIABLE wrappers)
    add_executable(${target} ${APP_SOURCES} ${ARGN} ${wrappers})
    target_include_directories(${target} PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/${libraryCode}"
        "${CMAKE_CURRENT_SOURCE_DIR}/JuceLibraryCode/modules"
    )
    # the definitions of the Xcode projects, Debug or Release
    target_compile_definitions(${target} PRIVATE
        $<IF:$<CONFIG:Debug>,DEBUG=1;_DEBUG=1,NDEBUG=1;_NDEBUG=1>
        JUCER_XCODE_MAC_F6D2F4CF=1
        JUCE_APP_VERSION=${APP_VERSION}
        JUCE_APP_VERSION_HEX=${APP_VERSION_HEX}
        JucePlugin_Build_VST=0
        JucePlugin_Build_VST3=0
        JucePlugin_Build_AU=0
        JucePlugin_Build_AUv3=0
        JucePlugin_Build_AAX=0
        JucePlugin_Build_Standalone=0
        JucePlugin_Build_Unity=0
        JucePlugin_Build_LV2=0
    )
    target_compile_options(${target} PRIVATE -Wall)
    target_link_libraries(${target} PRIVATE
        "-framework Accelerate"
        "-framework AudioToolbox"
        "-framework Cocoa"
        "-framework CoreAudio"
        "-framework CoreMIDI"
        "-framework Foundation"
        "-framework IOKit"
        "-framework Security"
    )
endfunction()

add_receivemidi_executable(receivemidispy JuceLibraryCode
    Source/Main.cpp
)

add_receivemidi_executable(ReceiveMIDITests Tests/JuceLibraryCode
    Tests/TestRunner.cpp
    Tests/ParsingTests.cpp
    Tests/ReceiveTests.cpp
    Tests/SpyTests.cpp
)

enable_testing()
add_test(NAME ReceiveMIDITests COMMAND ReceiveMIDITests)
