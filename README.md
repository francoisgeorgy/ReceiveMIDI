# ReceiveMIDI

[![License: GPL v3](https://img.shields.io/badge/license-GPLv3-blue.svg)](COPYING.md)
[![Release](https://img.shields.io/github/v/release/gbevin/ReceiveMIDI?sort=semver)](https://github.com/gbevin/ReceiveMIDI/releases/latest)
[![CI](https://github.com/gbevin/ReceiveMIDI/actions/workflows/ci.yml/badge.svg)](https://github.com/gbevin/ReceiveMIDI/actions/workflows/ci.yml)

ReceiveMIDI is a multi-platform command-line tool makes it very easy to quickly receive and monitor MIDI messages from MIDI devices on your computer.

All the heavy lifting is done by the wonderful JUCE library.

The project website is https://github.com/gbevin/ReceiveMIDI

> **About this fork:** it builds `receivemidispy`, so it can be installed next to the official `receivemidi`. It accepts the same commands, plus "spy" and "spyl" on macOS (see "Spying on MIDI output ports" below) and "col" and "colp" (see "Colors per port"), and its default virtual port is named "ReceiveMIDISpy". In the examples, replace `receivemidi` with `receivemidispy` to use this build. The fork lives at https://github.com/francoisgeorgy/ReceiveMIDI.

## Purpose
This tool is mainly intended for quickly monitoring the messages that are sent to your computer from a particular MIDI device. By providing filter commands, it's possible to only focus on particular MIDI messages.

Here's a tutorial video about both SendMIDI and ReceiveMIDI, including some tips and tricks of how to use the command-line on macOS:

<a href="https://www.youtube.com/watch?v=_o1kg0IbetY" target="_blank"><img src="https://i.ytimg.com/vi/_o1kg0IbetY/maxresdefault.jpg" alt="Tutorial Video" width="640" border="2" /></a>

## ShowMIDI

If you're looking for a beautiful GUI to effortlessly visualize MIDI activity without having to wade through log files, please take a look at my other tool ShowMIDI:
https://github.com/gbevin/ShowMIDI

<p><a href="https://github.com/gbevin/ShowMIDI"><img src="https://raw.githubusercontent.com/gbevin/ShowMIDI/main/Design/showmidi-0.5.0.png" width="480" border="0"/></a></p>

## Download

You can download pre-built ReceiveMIDI binaries from the release section:
https://github.com/gbevin/ReceiveMIDI/releases

Since ReceiveMIDI is free and open-source, you can also easily build it yourself. Just take a look into the Builds directory when you download the sources.

If you're using the macOS Homebrew package manager, you can install ReceiveMIDI with:
```
brew install gbevin/tools/receivemidi
```

## Usage
To use it, simply type "receivemidi" or "receivemidi.exe" on the command line and follow it with a series of commands that you want to execute. These commands have purposefully been chosen to be concise and easy to remember, so that it's extremely fast and intuitive to quickly receive or monitor MIDI messages.

These are all the supported commands:
```
  dev   name     Set the name of the MIDI input port
  virt  (name)   Use virtual MIDI port with optional name (Linux/macOS)
  pass  name     Set name of MIDI output port for MIDI pass-through
  list           Lists the MIDI input ports
  spy   (name)   Spy on what applications send to this MIDI output port, or to
                 all of them (macOS)
  spyl           Lists the MIDI output ports that can be spied on (macOS)
  file  path     Loads commands from the specified program file
  dec            Interpret the next numbers as decimals by default
  hex            Interpret the next numbers as hexadecimals by default
  ch    number   Set MIDI channel for the commands (0-16), defaults to 0
  ts             Output a timestamp for each received MIDI message
  nl             Don't show the port a message comes from when spying
  nn             Output notes as numbers instead of names
  asc            Show the data bytes as ASCII at the end of each message
  bpm            Show tempo of incoming MIDI clock instead of the ticks
  col   mode     Color the messages of each port: auto or none, defaults to none
                 (terminal only)
  colp  name     Show the messages of this port in this color (red, bright-red,
        color    gray, none...)
  omc   number   Set octave for middle C, defaults to 3
  voice          Show all Channel Voice messages
  note           Show all Note messages
  on    (note)   Show Note On, optionally for note (0-127)
  off   (note)   Show Note Off, optionally for note (0-127)
  pp    (note)   Show Poly Pressure, optionally for note (0-127)
  cc    (number) Show Control Change, optionally for controller (0-127)
  cc14  (number) Show 14-bit CC, optionally for controller (0-31)
  nrpn  (number) Show NRPN, optionally for parameter (0-16383)
  nrpnf (number) Show full NRPN (MSB+LSB), optionally for parameter (0-16383)
  rpn   (number) Show RPN, optionally for parameter (0-16383)
  rpnf  (number) Show full RPN (MSB+LSB), optionally for parameter (0-16383)
  pc    (number) Show Program Change, optionally for program (0-127)
  cp             Show Channel Pressure
  pb             Show Pitch Bend
  sr             Show all System Real-Time messages
  clock          Show Timing Clock
  start          Show Start
  stop           Show Stop
  cont           Show Continue
  as             Show Active Sensing
  rst            Show Reset
  sc             Show all System Common messages
  syx            Show System Exclusive
  syf   path     Store SysEx into a .syx file
  tc             Show MIDI Time Code Quarter Frame
  spp            Show Song Position Pointer
  ss             Show Song Select
  tun            Show Tune Request
  q              Don't show the received messages on standard output
  dump           Dump the received messages 1:1 on standard output
  js    code     Execute this script for each received MIDI message
  jsf   path     Execute the script in this file for each message
  mpp   name     Configure responder MPE Profile creating virtual MIDI input and
        manager  output ports with the provided name, available manager channel
        members  (1-15 or 0 for any) and desired member channel count (1-15, or
                 0 for any) (Linux/macOS)
  mcr   flag     Sets MPE Profile channel response feature (0-1)
  mpb   flag     Sets MPE Profile pitch bend feature (0-1)
  mcp   flag     Sets MPE Profile channel pressure feature (0-2)
  m3d   flag     Sets MPE Profile 3rd dimension feature (0-2)

Options:
  -h  or  --help Print Help (this message) and exit
  --version      Print version information and exit
  --             Read commands from standard input until it's closed
```

Alternatively, you can use the following long versions of the commands:
```
  device virtual pass-through spy-list decimal hexadecimal channel timestamp
  no-label note-numbers ascii beats-per-minute color color-port octave-middle-c
  note-on note-off poly-pressure control-change control-change-14 nrpn-full
  rpn-full program-change channel-pressure pitch-bend system-realtime continue
  active-sensing reset system-common system-exclusive system-exclusive-file
  time-code song-position song-select tune-request quiet javascript
  javascript-file mpe-profile mpe-channel-reponse mpe-pitch-bend
  mpe-channel-pressure mpe-3rd-dimension
```

By default, numbers are interpreted in the decimal system, this can be changed to hexadecimal by sending the "hex" command.
Additionally, by suffixing a number with "M" or "H", it will be interpreted as a decimal or hexadecimal respectively.

The MIDI device name doesn't have to be an exact match.
If ReceiveMIDI can't find the exact name that was specified, it will pick the first MIDI output port that contains the provided text, irrespective of case. Ports that share the same name are listed with a number, like "Port (2)", and that numbered name can be used to select that specific port.

Where notes can be provided as arguments, they can also be written as note names, by default from C-2 to G8 which corresponds to note numbers 0 to 127. By setting the octave for middle C, the note name range can be changed. Sharps can be added by using the "#" symbol after the note letter, and flats by using the letter "b".

For details on how to use the "javascript" and "javascript-file" commands, please refer to the JAVASCRIPT.md documentation file.

## Showing the data as ASCII

The "asc" option adds the data bytes of each message as text between bars, like the right column of a hex dump, with a dot for the bytes that aren't printable. The rest of the line doesn't change:

```
system-exclusive hex 7D 48 65 6C 6C 6F 00 dec  |}Hello.|
```

The status byte is left out, as are the F0 and F7 around a SysEx message. Messages without data, such as the clock, don't change. This text isn't part of the SendMIDI format, so the output can't be played back with SendMIDI when "asc" is on.

## Spying on MIDI output ports (macOS)

The "spy" command shows what other applications send to a MIDI output port, without changing anything in those applications. With a name, it spies on that port, matched like the other port names. Without a name, it spies on all MIDI output ports, including the ones that appear later, and puts the name of the port in brackets before each message. The "spyl" command lists the ports that can be spied on: the MIDI output ports, with the same names as in `sendmidi list`.

CoreMIDI doesn't let an application read what other applications send, so this relies on the spying driver of [MIDI Monitor](https://www.snoize.com/MIDIMonitor/). Launch MIDI Monitor once and it installs the driver as `~/Library/Audio/MIDI Drivers/MIDI Monitor.plugin`. Without that driver, "spy" exits with an error.

Spied messages go through the same filters, options and scripts as received messages. When "spy" is combined with "dev" or "virt", every message carries the name of its port in brackets, after an arrow that gives its direction: "->" for what is sent to a spied port, "<-" for what comes in from the input port. The "nl" option removes these labels, and the names in brackets that "spy" without a name shows. Spying on the pass-through port is refused, since every message would be sent to it again without end, and spying on all ports leaves it out. A "ts" timestamp is the time a message was spied on, not the time its sender scheduled it for. A message sent for later, for example with a timestamp in WebMIDI's `send()`, shows up only when it actually goes out to the port: the spy doesn't see what is still waiting in a sender's queue.

The labels aren't part of the SendMIDI format, so only the output of "spy" with a port name and without "dev" or "virt", or with "nl", can be played back with SendMIDI.

## Colors per port

The messages of each port, spied or the MIDI input, can be shown in a color of their own:

- "colp name color" shows the messages of that port in that color. The name is matched like the other port names. The colors are black, red, green, yellow, blue, magenta, cyan and white, their bright versions (bright-red...), gray, and none, which leaves the port without color.
- "col auto" gives the other ports a color each, in turn, the first time they send something. A port keeps its color.
- "col none", the default, shows no color, and drops the colors given by "colp" before it.

When several "colp" name the same port, the last one wins. The colors are only shown on a terminal: piped or redirected output stays plain, as do terminals with `TERM=dumb` or when `NO_COLOR` is set (`CLICOLOR_FORCE` forces them on).

The colors can be kept in `.receivemidispy.cfg`, in your home folder, which is read at startup, before the command line. Each line holds one "col" or "colp" command with its options; other lines are reported and skipped, and lines starting with `#` are comments. The command line can then add or change colors, or turn them all off with "col none". For instance:

```
# ~/.receivemidispy.cfg
col auto
colp "IAC Driver Bus 1" green
colp "MIDI Clock" none
```

## Examples
  
Here are a few examples to get you started:

List all the available MIDI output ports on your system

```
receivemidi list
```

Receive all the MIDI messages coming from LinnStrument:

```
receivemidi dev "LinnStrument MIDI"
```

Receive only notes coming from LinnStrument:

```
receivemidi dev "LinnStrument MIDI" note
```

Receive all voice messages coming from LinnStrument, and also MIDI clock start and stop, all displayed with a timestamp:

```
receivemidi dev "LinnStrument MIDI" ts voice start stop
```

Receive all messages from LinnStrument and pipe them to the SendMIDI tool in order to forward them to Bidule:

```
receivemidi dev linnstrument | sendmidi dev "Bidule  1" --
```

Receive all messages from LinnStrument.
Through the JavaScript feature, each note on will execute the `test.sh` command with the note number as argument.

```
receivemidi dev linnstrument
  js "if (MIDI.isNoteOn()) Util.command('/path/to/test.sh ' + MIDI.noteNumber());"
```

Receive all messages from LinnStrument and don't print them out.
Through the JavaScript feature, each note on message will send an OSC message to 127.0.0.1:12800.

```
receivemidi dev linnstrument quiet
  javascript "if (MIDI.isNoteOn()) OSC.connect('127.0.0.1', 12800).send('/note-on', MIDI.noteNumber());"
```

On macOS, show with a timestamp the notes that any application sends to the IAC bus (this needs the driver of MIDI Monitor, see above):

```
receivemidispy spy "IAC Driver Bus 1" ts note
```

On macOS, show what applications send to all MIDI output ports, each message preceded by the name of its port:

```
receivemidispy spy
```

On macOS, show both what a device sends and what applications send to it, with arrows for the two directions:

```
receivemidispy dev "LEHLE" spy "LEHLE"
```

## Text File Format

The text file that can be read through the "file" command can contain a list of commands and options, just like when you would have written them manually on the console (without the "sendmidi" executable). You can insert new lines instead of spaces and any line that starts with a hash (#) character is a comment.

For instance, this is a text file for one of the examples above:
```
dev "LinnStrument MIDI"
# timestamp the output
ts
# show all voice messages
voice
# show MIDI clock start and stop
start stop
```

## Building on Linux

To build ReceiveMIDI on Linux you need a minimal set of packages installed beforehand, on Ubuntu this can be done with:

```
sudo apt install build-essential pkg-config libasound2-dev
```

After that, go to the `LinuxMakefile` directory

```
cd Builds/LinuxMakefile
```

and build the binary by typing `make`

```
make
```

The resulting binary will be in the `Builds/LinuxMakefile/build` directory and can be moved anywhere appropriate on your system, for instance into `/usr/local/bin`:

```
sudo mv build/receivemidispy /usr/local/bin
```

## SendMIDI compatibility

The output of the ReceiveMIDI tool is compatible with the SendMIDI tool, allowing you to store MIDI message sequences and play them back later. By using Unix-style pipes on the command-line, it's even possible to chain the receivemidi and sendmidi commands in order to forward MIDI messages.

Record a performance to a file with `ts` timestamps, then play it back with the original timing preserved (SendMIDI honors the timestamps in between the messages):

```
receivemidi dev "K-Board" ts > take.txt
sendmidi dev "Synth" file take.txt
```

Forward MIDI from one port to another live through a pipe (this also works with `ts` on, since SendMIDI subtracts the time already spent from every timestamp):

```
receivemidi dev "K-Board" | sendmidi dev "Synth" --
```

If you changed the octave for middle C or are outputting hexadecimal numbers instead of the default decimal numbers, make sure that you set up SendMIDI with the same parameters. Don't record while the `syf` or `mpp` modes are active, their status messages end up on standard output in between the MIDI messages and can't be played back.

SendMIDI can be downloaded from https://github.com/gbevin/SendMIDI

## RouteMIDI

If you want to route, filter, transform and convert MIDI messages between ports, take a look at RouteMIDI. It reads and writes the same text MIDI format as ReceiveMIDI, so it slots into the same command-line pipes.

RouteMIDI can be downloaded from https://github.com/gbevin/RouteMIDI
