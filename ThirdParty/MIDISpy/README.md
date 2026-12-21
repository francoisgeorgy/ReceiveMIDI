# MIDISpy client

These files are the client side of MIDISpy, the CoreMIDI spying driver of
MIDI Monitor by Kurt Revis. They are copied unmodified from
https://github.com/krevis/MIDIApps, tag `MIDIMonitor_1_5_4` (commit `0982b7e`),
and are covered by the BSD license in `LICENSE`.

| File | Origin in MIDIApps |
|---|---|
| `MIDISpyClient.c` | `Frameworks/SnoizeMIDISpy/Framework/MIDISpyClient.c` |
| `MIDISpyClient.h` | `Frameworks/SnoizeMIDISpy/Framework/MIDISpyClient.h` |
| `MIDISpyShared.h` | `Frameworks/SnoizeMIDISpy/MIDISpyShared.h` |
| `LICENSE` | `LICENSE` |

ReceiveMIDI uses them only on macOS, for its `spy` command. They talk through
a `CFMessagePort` named "Spying MIDI Driver" to the driver that MIDI Monitor
installs as `~/Library/Audio/MIDI Drivers/MIDI Monitor.plugin`, so ReceiveMIDI
doesn't ship a driver of its own. The client and the driver share the message
IDs of `MIDISpyShared.h`: keep these files at the tag of the MIDI Monitor
release that installed the driver.

`MIDISpyClient.c` is compiled only by the Xcode projects, through
`Source/MidiSpyClient_mac.m`, which includes it. The Linux and Windows builds
never see it.
