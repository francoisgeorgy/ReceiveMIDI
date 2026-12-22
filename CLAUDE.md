# CLAUDE.md

This is a **permanent fork** of gbevin/ReceiveMIDI: nothing is proposed upstream, because the maintainer doesn't want a macOS-only feature (the `spy` command).

**Before changing `Source/` or `Tests/`, read `docs/ARCHITECTURE.md`.** What remains to do for the spy on macOS is in `TODO-spy-macos.md`.

## Tests

```
make -C Tests/Builds/LinuxMakefile CONFIG=Release -j"$(nproc)"
./Tests/Builds/LinuxMakefile/build/ReceiveMIDITests               # all unit tests; exit code 1 on failure
./Tests/Builds/LinuxMakefile/build/ReceiveMIDITests Spy           # one category: Parsing, Receive or Spy
```

## Pitfalls

- `JuceLibraryCode/modules` is JUCE 9.0.6 **with local patches** (`Patches/README.md`). `Projucer --resave` silently overwrites them. After any resave, run `git checkout -- JuceLibraryCode/modules JuceLibraryCode/AppConfig.h`. Only use Projucer 9.0.6.
- A new or renamed source file must be listed in **both** `receivemidi.jucer` and `Tests/ReceiveMIDITests.jucer`, and in their generated projects for every platform, and in `CMakeLists.txt`.
- On the Mac there is no Xcode, only the Command Line Tools. `CMakeLists.txt` (macOS only) builds without the Xcode projects, from CLion or through `Scripts/build-macos-clt.sh [main|tests]` (`tests` also runs them). The installed binary is `~/.local/bin/receivemidispy`.
- GitHub Actions are disabled on the fork (`origin`), so pushing runs no CI.
- Projucer can't be built on the Linux machine. There, generated files are edited by hand, following `docs/ARCHITECTURE.md`, and regenerated on the Mac.
