# Architecture

How ReceiveMIDI (built here as `receivemidispy`) is put together. `CLAUDE.md`
has the commands and the pitfalls. Read this before changing `Source/` or
`Tests/`.

## Overview

- `Main.cpp` is a bare `JUCEApplicationBase` that hands control to
  `ApplicationState`. Almost all the logic is in `ApplicationState.cpp`.
- **Command table**: the `ApplicationState` constructor fills `commands_` with
  every CLI command, as
  `{short name, long alias, CommandIndex, expected option count, descriptions}`.
  An option count of `-1` means the arguments are optional or variable. The
  same table drives parsing, the `--help` output (`printUsage`) and long-name
  matching (`ApplicationCommand::matchesName`). A new command needs:
  - an entry in the `CommandIndex` enum (`ApplicationCommand.h`);
  - an entry in the table;
  - handling in `executeCommand` and/or `ApplicationCommand::filter`;
  - an update to the command list in `README.md`, which mirrors `--help`.
- **Parsing** (`parseParameters`): tokens accumulate into `currentCommand_`
  until its option count is used up. Variable-argument commands are closed by
  the next command name (`handleVarArgCommand`). A bare token that is not a
  command is tried as a command file. `dec`/`hex` take effect immediately.
  With `--`, lines from stdin are parsed the same way, and `file` loads
  commands from a file.
- **Settings vs filters** (`executeCommand`): settings such as `dev`, `virt`,
  `pass`, `ch`, `ts`, `nn`, `asc`, `col`, `omc`, `js`, `syf`, `mpp` and `spy` change
  state directly. Every message-type command is appended to `filterCommands_`.
- **Receive path** (`processMessage`):
  - It is entered with `receiveLock_` held, from `handleIncomingMidiMessage`
    (the MIDI input) or `spiedMessage` (the spy). These two run on different
    threads.
  - The RPN/NRPN detector is fed first, because it is stateful and parses
    each message only once.
  - When filters exist, each `ApplicationCommand::filter` may set
    `DisplayState.filtered` and display flags (CC vs 14-bit CC vs NRPN/RPN).
    Messages that no filter matches are dropped.
  - Each remaining message goes to the pass-through output, then to the
    JavaScript engine, then to the output (`outputMessage`, or `dumpMessage`
    for `dump`), unless `quiet` is set.
  - `outputLinePrefix` prints the `ts` timestamp and, for spied messages,
    the `[port]` label.
  - With `col`/`colp`, `processMessage` picks the color of the message's
    source (`sourceKey_`: the MIDI input, or a spied port by identifier)
    before the script runs, since `MIDI.output()` prints too.
    `sourceColorCode` decides it on the source's first message and keeps it:
    the last `colp` whose name matches the port (`matchDeviceIndex`, over the
    port lists `inputPorts_`/`spyPorts_` saved under `receiveLock_` when
    connecting), or else the next `col auto` color. `outputLinePrefix` starts
    the color, and `processMessage` resets it once the message is handled.
    Colors only show when `colorTerminal_` is set, by `initialise` from
    `ansi::enabled()`.
  - `initialise` reads `~/.receivemidispy.cfg` (`loadConfigFile`) before the
    command line. It only accepts whole `col`/`colp` commands, one per line.
- **Device connection**: `dev` only records a name. A 200 ms `Timer`
  (`timerCallback`) connects to the port, and reconnects after a disconnect.
  Port matching (`displayNames`/`matchDeviceIndex`) tries the numbered display
  name first (`"Port (2)"`), then the exact name, then a case-insensitive
  substring.
- **JavaScript**: one JUCE `JavascriptEngine` holds the native objects `MIDI`
  (`ScriptMidiMessageClass`, which sees the current message and
  `DisplayState`), `OSC` (`ScriptOscClass`) and `Util` (`ScriptUtilClass`).
  Its global state persists across messages. The user documentation is
  `JAVASCRIPT.md`.
- **MPE Profile** (`MpeProfileNegotiation`, commands `mpp`/`mcr`/`mpb`/`mcp`/`m3d`):
  it creates virtual input and output ports and answers MIDI-CI profile
  negotiation as a responder. It depends on the `juce_midi_ci` patches (see
  `Patches/README.md`).
- `TerminalColor` handles colored terminal output. With the `bpm` option, the
  clock tempo shows on one line that updates in place on an interactive
  terminal, and as separate lines otherwise.

## Spy (macOS)

`spy (name)` and `spyl` show what other applications send to MIDI output
ports. They rely on the spying driver that MIDI Monitor installs, and on its
client (`ThirdParty/MIDISpy`, copied unmodified from krevis/MIDIApps, tag
`MIDIMonitor_1_5_4`; see its README). `TODO-spy-macos.md` tracks what still
has to be verified on a Mac.

- `MidiSpy.h` defines the interface. `MidiSpy_mac.mm` implements it on macOS.
  `MidiSpy.cpp` holds the stub for the other platforms, plus `MidiSpyStream`,
  which turns spied bytes into messages with JUCE's `MidiDataConcatenator`
  (one stream per destination).
- The client's `.c` is compiled only through `Source/MidiSpyClient_mac.m`.
  Projucer's Linux and Windows exporters compile every `.c` file, but skip
  `.m`/`.mm` files.
- The spy starts once all the commands are parsed (`startSpying`), so it can
  refuse to spy on the pass-through port whatever the order of the commands.
  The timer then follows destinations that appear or disappear
  (`refreshSpyConnections`).
- Source labels (`outputLinePrefix`, built in `spiedMessage` and
  `receiveFromInput`): with an input (`dev`/`virt`) and the spy both set up,
  spied messages get `-> [port]` and input messages `<- [port]`. Spying on all
  ports without an input gives `[port]`. Otherwise there is no label, so the
  output stays in the SendMIDI format. `nl` turns all labels off. Tests stand
  in for an input with `simulateInputPort()`.

## Fork naming

The binary is `receivemidispy`, so it can be installed next to the official
`receivemidi`. What changed:
- the `targetName` of every exporter configuration in `receivemidi.jucer`;
- `ApplicationState::APPLICATION_NAME`, used by `--version`, `--help` and the
  MIDI client name;
- `DEFAULT_VIRTUAL_NAME`, now `"ReceiveMIDISpy"`.

The project name and its build files (`receivemidi.jucer`,
`receivemidi.xcodeproj`, `receivemidi.sln`) keep the official name.

## Tests

- **Unit tests** are JUCE `UnitTest` subclasses (`Tests/ParsingTests.cpp`,
  `Tests/ReceiveTests.cpp`, `Tests/SpyTests.cpp`). They register themselves
  through static instances and are run by `Tests/TestRunner.cpp`.
- They use the test seams on `ApplicationState`:
  - `configure`/`configureLine` apply filter and setting commands, but not
    `dev`/`virt`/`file`, and `spy` only records the request;
  - `receive(msg, inputName)` and `receiveSpied(destination, msg)` return the
    text that would be printed, without opening any port;
  - `setColorTerminal(true)` makes the output count as a color terminal, which
    a capture never is; `loadConfigFile(file)` reads a configuration file.
- The tests squeeze column padding to single spaces before comparing.
  `receive` returns a `String`, so the raw bytes of `dump` can't be checked
  through it.
- **End-to-end tests** run the real binary against a
  [SendMIDI](https://github.com/gbevin/SendMIDI) binary through MIDI ports:
  `Scripts/e2e-test.sh <receivemidispy> <sendmidi>` (set `E2E_TRACE=1` for
  `set -x`).
  - On macOS and Linux, each case creates a virtual port. On Linux, this
    needs the ALSA sequencer (`snd-seq`). CI runners lack it, so CI wraps the
    run in `Scripts/linux-guest-test.sh`, which boots an Ubuntu 24.04
    QEMU/KVM guest.
  - On Windows, `E2E_PORT` must name a loopMIDI port.
  - CI checks SendMIDI out into `e2e/sendmidi` (gitignored).

## Build files

- `JuceLibraryCode/modules` holds JUCE 9.0.6 with four local patches
  (`Patches/README.md`). Keep them identical to the copies in SendMIDI and
  RouteMIDI.
- The main `.jucer` takes its module paths from an external
  `../../JUCE/modules`, relative to the `.jucer` folder. The tests `.jucer`
  uses the vendored `../JuceLibraryCode/modules`. Installing Projucer:
  `INSTALL-PROJUCER-macos.md`.
- **Editing generated files by hand** (when Projucer isn't available): the
  Makefile object name is `<file name>_<hex of JUCE String::hashCode of the
  path relative to the Makefile>.o` (31-based hash, 32-bit wrap).
  - Makefile and MSVC exporters only compile `.cpp/.cc/.cxx/.c` files.
  - Xcode also compiles `.m/.mm` files.
  - `targetName` drives `JUCE_TARGET_*` (Make), `TargetName`/`.exe`/`.pdb`/`.bsc`
    (MSVC) and `PRODUCT_NAME` (Xcode).
- `CMakeLists.txt` is a macOS-only build that Projucer doesn't know about, for
  CLion and `Scripts/build-macos-clt.sh` without Xcode. It compiles the files
  of the Xcode projects with their definitions and frameworks, and the
  patched `JuceLibraryCode/modules`: not the JUCE CMake API, which would take
  an unpatched JUCE. It reads the version from `receivemidi.jucer`, but its
  file list is kept by hand.
- A version bump changes `version=` in both `.jucer` files, plus the
  generated files (Makefiles, xcodeproj, vcxproj, `resources.rc`, both
  `JuceHeader.h`). Commit `f0f6522` is an example.
- There is no linter or formatter config.
