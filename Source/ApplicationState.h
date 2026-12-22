/*
 * This file is part of ReceiveMIDI.
 * Copyright (c) 2017-2024 Uwyn LLC.  https://www.uwyn.com
 *
 * ReceiveMIDI is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * ReceiveMIDI is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#pragma once

#include <deque>
#include <functional>
#include <map>
#include <vector>

#include "JuceHeader.h"

#include "ApplicationCommand.h"
#include "MidiSpy.h"
#include "MpeProfileNegotiation.h"
#include "ScriptMidiMessageClass.h"

class ApplicationState : public MidiInputCallback, public Timer, public MidiSpy::Listener
{
public:
    // the name of this build, distinct from the official receivemidi so both
    // can be installed side by side; the project and its files keep the
    // official name
    static constexpr const char* APPLICATION_NAME = "receivemidispy";

    ApplicationState();
    void initialise(JUCEApplicationBase& app);
    void shutdown();
    
    static std::unique_ptr<MidiOutput> openOutputDevice(const String& name);

    // the names to show for these MIDI devices: ports that share the same
    // name get a number appended, like "sooperlooper (2)", so each of them
    // can be told apart and selected
    static StringArray displayNames(const Array<MidiDeviceInfo>& devices);

    // finds the device a name refers to: first as one of the display names
    // above, then as an exact port name, then as a piece of a port name,
    // ignoring case; returns -1 when nothing matches
    static int matchDeviceIndex(const Array<MidiDeviceInfo>& devices, const String& name);

    // the MIDI output ports to spy on: the one the name refers to (matched like
    // above), or all of them when the name is empty; never the excluded one,
    // which is the pass-through port, since spying on it would feed every
    // message back to it
    static Array<MidiDeviceInfo> spyTargets(const Array<MidiDeviceInfo>& available,
                                            const String& name,
                                            const String& excludedIdentifier);

    uint8 asNoteNumber(String value) const;
    uint8 asDecOrHex7BitValue(String value) const;
    uint16 asDecOrHex14BitValue(String value) const;
    
    void outputMessage(const MidiMessage& msg, DisplayState& display) const;

    // Test seam: configure the receiver from command-line arguments (filters and
    // settings only - not device, virtual or file tokens, which open ports or
    // read files), then feed one MIDI message and return the text it prints
    // (empty when the message is filtered out). No MIDI port is opened.
    void configure(const StringArray& params);
    void configureLine(const String& line);
    // behaves as if dev or virt had set up a MIDI input port, without opening one
    void simulateInputPort() { inputConfigured_ = true; }
    // inputName is the name of the MIDI input port the message comes from
    String receive(const MidiMessage& msg, const String& inputName = {});
    // the same for a message spied on the given MIDI output port
    String receiveSpied(const MidiDeviceInfo& destination, const MidiMessage& msg);
    // whether standard output counts as a terminal that shows colors:
    // initialise() asks the terminal, and tests set it, since a capture isn't
    // a terminal
    void setColorTerminal(bool colorTerminal);

    // the configuration file read at startup, before the command line:
    // ~/.receivemidispy.cfg
    static File defaultConfigFile();
    // reads the color commands of a configuration file, one per line; other
    // lines are reported and skipped
    void loadConfigFile(const File& file);

    // receives what is spied on MIDI output ports, on the spy's thread
    void spiedMessage(const MidiDeviceInfo& destination, const MidiMessage& msg) override;

    MidiRPNDetector rpnDetector_;
    MidiRPNMessage rpnMsg_;
    bool rpnComplete_ { false };
    
    int lastCC_[16][128];

private:
    bool isMidiInDeviceAvailable(const String& identifier);
    void timerCallback() override;
    
    ApplicationCommand* findApplicationCommand(const String& param);
    StringArray parseLineAsParameters(const String& line);
    void executeCurrentCommand();
    void handleVarArgCommand();
    void openInputDevice(const String& name);
    void parseParameters(StringArray& parameters);
    void parseFile(File file);
    void handleIncomingMidiMessage(MidiInput*, const MidiMessage& msg) override;
    void receiveFromInput(const String& inputName, const MidiMessage& msg);
    void processMessage(const MidiMessage& msg);
    String captureOutput(const std::function<void()>& receiveMessage);
    bool startSpying();
    void refreshSpyConnections(bool report);
    void dumpMessage(const MidiMessage& msg) const;
    void outputLinePrefix() const;
    String sourceColorCode();
    double measureClockBpm(double now) const;
    bool updateShownClockBpm(double bpm, double now) const;
    void outputClockTempo(double now) const;
    String output7BitAsHex(int v) const;
    String output7Bit(int v) const;
    String output14BitAsHex(int v) const;
    String output14Bit(int v) const;
    String outputNote(const MidiMessage& msg) const;
    String outputChannel(const MidiMessage& msg) const;
    String outputAscii(const MidiMessage& msg) const;
    bool tryToConnectMidiInput();
    void executeCommand(ApplicationCommand& cmd);
    
    int asDecOrHexIntValue(String value) const;
    static uint8 limit7Bit(int value);
    static uint16 limit14Bit(int value);
    void printVersion();
    void printUsage();

    Array<ApplicationCommand> commands_;
    Array<ApplicationCommand> filterCommands_;
    ApplicationCommand currentCommand_;
    JavascriptEngine scriptEngine_;
    String scriptCode_;
    ScriptMidiMessageClass* scriptMidiMessage_;
    
    bool timestampOutput_;
    bool noteNumbersOutput_;
    bool asciiOutput_;
    int octaveMiddleC_;
    bool useHexadecimalsByDefault_;
    bool quiet_;
    bool rawdump_;

    // tempo readout for the bpm option: a single line updated in place on an
    // interactive terminal, separate lines otherwise; mutable because the
    // const output path keeps the measurement up to date
    bool bpmDisplay_;
    bool bpmInteractive_;
    mutable std::deque<double> clockTimes_;
    mutable double lastBpmTime_;
    mutable double lastPrintedBpm_;
    mutable double avgBpm_;
    mutable double lastAvgTime_;
    mutable double clockJumpTime_;
    mutable double crossingSince_;
    mutable bool bpmLineActive_;
    
    String midiInName_;
    std::unique_ptr<MidiInput> midiIn_;
    String fullMidiInName_;
    String fullMidiInIdentifier_;
    
    std::unique_ptr<MidiOutput> midiPass_;
    
    std::unique_ptr<MpeProfileNegotiation> mpeProfile_;

    std::unique_ptr<FileOutputStream> sysexOutput_;

    // a MIDI input and the spy deliver messages on different threads, and
    // receiving changes shared state (the RPN detector, the last CC values,
    // the script engine, the tempo readout), so one message is handled at a
    // time
    CriticalSection receiveLock_;
    // what to print before the message being handled to tell where it comes
    // from, like "[port]", "-> [port]" or "<- [port]"; empty when there is
    // nothing to tell apart
    String sourceLabel_;

    // the color commands: the messages of each source (the MIDI input, each
    // spied port) get a color of their own, but only on a terminal that shows
    // colors. A port named by colp gets that color; with col auto, the others
    // get the next one in turn when they first send something
    struct PortColor
    {
        String port;
        // the escape code, empty for none
        String code;
    };
    bool colorPerSource_ { false };
    bool colorTerminal_ { false };
    std::vector<PortColor> portColors_;
    int autoColors_ { 0 };
    // identifies the source of the message being handled, and its port
    String sourceKey_;
    MidiDeviceInfo sourcePort_;
    // the escape code each source got, decided by its first message
    std::map<String, String> sourceColors_;
    // the ports as they were last listed, so a colp name is matched like the
    // other port names, without listing them again on the receiving threads
    Array<MidiDeviceInfo> inputPorts_;
    MidiDeviceInfo inputPort_;
    Array<MidiDeviceInfo> spyPorts_;
    // the escape code that starts the color of the message being handled,
    // empty for no color, and whether a line printed it and needs a reset
    String sourceColor_;
    mutable bool colorOpen_ { false };

    // an input port is set up (dev or virt), so spied messages need a label
    bool inputConfigured_ { false };
    // the nl option: never print a source label
    bool labelsDisabled_ { false };
    bool spyRequested_ { false };
    // the port to spy on, or empty to spy on all of them
    String spyName_;
    bool spyWaitingReported_ { false };
    StringArray spyUnreachable_;
    // last, so it is destroyed first and no spied message arrives while the
    // rest is being torn down
    std::unique_ptr<MidiSpy> spy_;
};
