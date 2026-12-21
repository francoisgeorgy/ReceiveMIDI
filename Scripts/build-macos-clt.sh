#!/bin/bash
#
# Builds receivemidispy, or its unit tests, on macOS with the Command Line
# Tools only (no Xcode), for local use. It compiles the same files, with the
# same preprocessor definitions and frameworks, as the Xcode projects that
# Projucer generates, but doesn't use those projects: a source file that is
# added or renamed must also be listed here.
#
# usage: Scripts/build-macos-clt.sh [main|tests]   (default: main)
#
# main  -> Builds/MacOSX/build/clt/receivemidispy
# tests -> Tests/Builds/MacOSX/build/clt/ReceiveMIDITests (also runs them)

set -euo pipefail

TARGET=${1:-main}
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

VERSION=$(sed -n '/<JUCERPROJECT/s/.*[[:space:]]version="\([0-9.]*\)".*/\1/p' receivemidi.jucer)
IFS=. read -r MAJOR MINOR PATCH <<< "$VERSION"
VERSION_HEX=$(printf '0x%x%02x%02x' "$MAJOR" "$MINOR" "$PATCH")

SRC="Source/ApplicationCommand.cpp Source/ApplicationState.cpp Source/MidiSpy.cpp
     Source/MidiSpy_mac.mm Source/MidiSpyClient_mac.m Source/MpeProfileNegotation.cpp
     Source/ScriptMidiMessageClass.cpp Source/ScriptOscClass.cpp Source/ScriptUtilClass.cpp
     Source/TerminalColor.cpp"
case "$TARGET" in
    main)
        JLC=JuceLibraryCode
        SRC="$SRC Source/Main.cpp"
        OUT=Builds/MacOSX/build/clt
        BIN=receivemidispy
        ;;
    tests)
        JLC=Tests/JuceLibraryCode
        SRC="$SRC Tests/TestRunner.cpp Tests/ParsingTests.cpp Tests/ReceiveTests.cpp Tests/SpyTests.cpp"
        OUT=Tests/Builds/MacOSX/build/clt
        BIN=ReceiveMIDITests
        ;;
    *)
        echo "usage: $0 [main|tests]" >&2
        exit 2
        ;;
esac
for m in audio_basics.mm audio_devices.mm core.mm core_CompilationTime.cpp core_zlib.c \
         data_structures.mm events.mm javascript.cpp midi_ci.cpp osc.cpp; do
    SRC="$SRC $JLC/include_juce_$m"
done

# the definitions of the Release configuration of the Xcode projects
DEFS="-DNDEBUG=1 -D_NDEBUG=1 -DJUCER_XCODE_MAC_F6D2F4CF=1
      -DJUCE_APP_VERSION=$VERSION -DJUCE_APP_VERSION_HEX=$VERSION_HEX
      -DJucePlugin_Build_VST=0 -DJucePlugin_Build_VST3=0 -DJucePlugin_Build_AU=0
      -DJucePlugin_Build_AUv3=0 -DJucePlugin_Build_AAX=0 -DJucePlugin_Build_Standalone=0
      -DJucePlugin_Build_Unity=0 -DJucePlugin_Build_LV2=0"
export CFLAGS="-O3 -mmacosx-version-min=12.0 -Wall $(echo $DEFS) -I$JLC -IJuceLibraryCode/modules"
export OBJ="$OUT/obj"

rm -rf "$OUT"
mkdir -p "$OBJ"

compile() {
    local f=$1
    local o="$OBJ/$(echo "$f" | tr / _).o"
    case "$f" in
        *.mm)  clang++ -std=c++17 -x objective-c++ $CFLAGS -c "$f" -o "$o" ;;
        *.m)   clang -x objective-c $CFLAGS -c "$f" -o "$o" ;;
        *.c)   clang $CFLAGS -c "$f" -o "$o" ;;
        *.cpp) clang++ -std=c++17 $CFLAGS -c "$f" -o "$o" ;;
    esac
}
export -f compile

echo "Compiling $BIN $VERSION..."
printf '%s\n' $SRC | xargs -P "$(sysctl -n hw.ncpu)" -I{} bash -c 'compile "$1"' _ {}

clang++ -o "$OUT/$BIN" "$OBJ"/*.o \
    -framework Accelerate -framework AudioToolbox -framework Cocoa -framework CoreAudio \
    -framework CoreMIDI -framework Foundation -framework IOKit -framework Security
echo "Built $OUT/$BIN"

if [ "$TARGET" = tests ]; then
    "$OUT/$BIN"
fi
