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

#include "JuceHeader.h"

#include <vector>

#include "../Source/ApplicationState.h"
#include "../Source/MidiSpy.h"

// Covers the parts of the spy that don't need the spying driver: turning the
// spied bytes into messages, choosing the ports to spy on, and how spied
// messages are shown. The driver itself only exists on macOS and is tested by
// hand there.
class SpyTests : public UnitTest
{
public:
    SpyTests() : UnitTest("Spy", "Spy") {}

    struct Collector : public MidiSpy::Listener
    {
        void spiedMessage(const MidiDeviceInfo& destination, const MidiMessage& msg) override
        {
            destinations.push_back(destination);
            messages.push_back(msg);
        }

        std::vector<MidiDeviceInfo> destinations;
        std::vector<MidiMessage> messages;
    };

    static String bytes(const MidiMessage& msg)
    {
        return String::toHexString(msg.getRawData(), msg.getRawDataSize());
    }

    static String norm(const String& s)
    {
        String t = s.trim();
        while (t.contains("  ")) t = t.replace("  ", " ");
        return t;
    }

    void runTest() override
    {
        const MidiDeviceInfo iac { "IAC Driver Bus 1", "1001" };
        const MidiDeviceInfo synth1 { "Synth", "2001" };
        const MidiDeviceInfo synth2 { "Synth", "3001" };

        beginTest("A packet with several messages and running status gives each message");
        {
            Collector collector;
            MidiSpyStream stream(iac, collector);
            const uint8 packet[] = { 0x90, 0x3c, 0x64, 0x3e, 0x64, 0x40, 0x64, 0xb0, 0x07, 0x50, 0xc0, 0x05 };
            stream.push(packet, (int)sizeof(packet), 1.0);

            expectEquals((int)collector.messages.size(), 5);
            expectEquals(bytes(collector.messages[0]), String("90 3c 64"));
            expectEquals(bytes(collector.messages[1]), String("90 3e 64"));
            expectEquals(bytes(collector.messages[2]), String("90 40 64"));
            expectEquals(bytes(collector.messages[3]), String("b0 07 50"));
            expectEquals(bytes(collector.messages[4]), String("c0 05"));
            expectEquals(collector.destinations[0].identifier, iac.identifier);
        }

        beginTest("A message split across packets is put back together");
        {
            Collector collector;
            MidiSpyStream stream(iac, collector);
            const uint8 first[] = { 0x90, 0x3c };
            const uint8 second[] = { 0x64 };
            stream.push(first, (int)sizeof(first), 1.0);
            expect(collector.messages.empty());
            stream.push(second, (int)sizeof(second), 1.0);
            expectEquals((int)collector.messages.size(), 1);
            expectEquals(bytes(collector.messages[0]), String("90 3c 64"));
        }

        beginTest("SysEx spread over packets arrives whole, real-time messages in it pass first");
        {
            Collector collector;
            MidiSpyStream stream(iac, collector);
            const uint8 first[] = { 0xf0, 0x7d, 0x01, 0x02 };
            const uint8 second[] = { 0x03, 0xf8, 0x04 };
            const uint8 third[] = { 0x05, 0xf7 };
            stream.push(first, (int)sizeof(first), 1.0);
            stream.push(second, (int)sizeof(second), 1.0);
            expectEquals((int)collector.messages.size(), 1);
            expect(collector.messages[0].isMidiClock());
            stream.push(third, (int)sizeof(third), 1.0);
            expectEquals((int)collector.messages.size(), 2);
            expect(collector.messages[1].isSysEx());
            expectEquals(bytes(collector.messages[1]), String("f0 7d 01 02 03 04 05 f7"));
        }

        beginTest("Data bytes without a status byte are ignored");
        {
            Collector collector;
            MidiSpyStream stream(iac, collector);
            const uint8 packet[] = { 0x3c, 0x64, 0x90, 0x3c, 0x64 };
            stream.push(packet, (int)sizeof(packet), 1.0);
            expectEquals((int)collector.messages.size(), 1);
            expectEquals(bytes(collector.messages[0]), String("90 3c 64"));
        }

        beginTest("A SysEx message cut short by a status byte is dropped");
        {
            Collector collector;
            MidiSpyStream stream(iac, collector);
            const uint8 packet[] = { 0xf0, 0x7d, 0x01, 0x90, 0x3c, 0x64 };
            stream.push(packet, (int)sizeof(packet), 1.0);
            expectEquals((int)collector.messages.size(), 1);
            expectEquals(bytes(collector.messages[0]), String("90 3c 64"));
        }

        beginTest("Each destination has a stream of its own");
        {
            Collector collector;
            MidiSpyStream a(synth1, collector);
            MidiSpyStream b(synth2, collector);
            const uint8 start[] = { 0x90, 0x3c };
            const uint8 end[] = { 0x64 };
            a.push(start, (int)sizeof(start), 1.0);
            // the end of A's message sent to B is a stray data byte there
            b.push(end, (int)sizeof(end), 1.0);
            expect(collector.messages.empty());
            a.push(end, (int)sizeof(end), 1.0);
            expectEquals((int)collector.messages.size(), 1);
            expectEquals(collector.destinations[0].identifier, synth1.identifier);
        }

        const Array<MidiDeviceInfo> ports { iac, synth1, synth2 };
        auto identifiers = [](const Array<MidiDeviceInfo>& devices)
        {
            StringArray result;
            for (auto&& device : devices) result.add(device.identifier);
            return result.joinIntoString(" ");
        };

        beginTest("The port to spy on is matched like the other port names");
        {
            expectEquals(identifiers(ApplicationState::spyTargets(ports, "IAC Driver Bus 1", {})), String("1001"));
            expectEquals(identifiers(ApplicationState::spyTargets(ports, "iac", {})), String("1001"));
            expectEquals(identifiers(ApplicationState::spyTargets(ports, "Synth", {})), String("2001"));
            expectEquals(identifiers(ApplicationState::spyTargets(ports, "Synth (2)", {})), String("3001"));
            expectEquals(identifiers(ApplicationState::spyTargets(ports, "Nothing", {})), String());
        }

        beginTest("Without a name, all the ports are spied on, except the pass-through port");
        {
            expectEquals(identifiers(ApplicationState::spyTargets(ports, {}, {})), String("1001 2001 3001"));
            expectEquals(identifiers(ApplicationState::spyTargets(ports, {}, "2001")), String("1001 3001"));
            expectEquals(identifiers(ApplicationState::spyTargets(ports, "Synth", "2001")), String());
        }

        beginTest("Spying on all ports labels each message with its port");
        {
            ApplicationState s;
            s.configureLine("spy");
            expectEquals(norm(s.receiveSpied(iac, MidiMessage::noteOn(1, 60, (uint8)100))),
                         String("[IAC Driver Bus 1] channel 1 note-on C3 100"));
        }

        beginTest("Spying on one port shows its messages like received ones");
        {
            ApplicationState s;
            s.configureLine("spy iac");
            expectEquals(norm(s.receiveSpied(iac, MidiMessage::noteOn(1, 60, (uint8)100))),
                         String("channel 1 note-on C3 100"));
        }

        beginTest("A command after spy isn't taken for a port name");
        {
            ApplicationState s;
            s.configureLine("spy on");
            expectEquals(norm(s.receiveSpied(iac, MidiMessage::noteOn(1, 60, (uint8)100))),
                         String("[IAC Driver Bus 1] channel 1 note-on C3 100"));
            expect(s.receiveSpied(iac, MidiMessage::controllerEvent(1, 7, 80)).isEmpty());
        }

        beginTest("The label follows the timestamp");
        {
            ApplicationState s;
            s.configureLine("spy ts");
            auto line = norm(s.receiveSpied(iac, MidiMessage::noteOn(1, 60, (uint8)100)));
            expect(line.endsWith("[IAC Driver Bus 1] channel 1 note-on C3 100"), line);
            expect(line.indexOf("[") > 0, line);
        }

        beginTest("Messages from the MIDI input carry no label");
        {
            ApplicationState s;
            s.configureLine("spy");
            expectEquals(norm(s.receive(MidiMessage::noteOn(1, 60, (uint8)100))),
                         String("channel 1 note-on C3 100"));
        }

        beginTest("With an input and the spy on, arrows tell the two directions apart");
        {
            ApplicationState s;
            s.simulateInputPort();
            s.configureLine("spy iac");
            expectEquals(norm(s.receive(MidiMessage::noteOn(1, 60, (uint8)100), "LEHLE MONO VOLUME S ")),
                         String("<- [LEHLE MONO VOLUME S] channel 1 note-on C3 100"));
            expectEquals(norm(s.receiveSpied(iac, MidiMessage::noteOn(1, 62, (uint8)100))),
                         String("-> [IAC Driver Bus 1] channel 1 note-on D3 100"));
        }

        beginTest("With an input and the spy on all ports, spied messages carry an arrow too");
        {
            ApplicationState s;
            s.simulateInputPort();
            s.configureLine("spy");
            expectEquals(norm(s.receiveSpied(iac, MidiMessage::noteOn(1, 60, (uint8)100))),
                         String("-> [IAC Driver Bus 1] channel 1 note-on C3 100"));
        }

        beginTest("An input without the spy shows its messages without a label");
        {
            ApplicationState s;
            s.simulateInputPort();
            expectEquals(norm(s.receive(MidiMessage::noteOn(1, 60, (uint8)100), "Synth")),
                         String("channel 1 note-on C3 100"));
        }

        beginTest("nl removes the labels");
        {
            ApplicationState both;
            both.simulateInputPort();
            both.configureLine("spy iac nl");
            expectEquals(norm(both.receive(MidiMessage::noteOn(1, 60, (uint8)100), "Synth")),
                         String("channel 1 note-on C3 100"));
            expectEquals(norm(both.receiveSpied(iac, MidiMessage::noteOn(1, 60, (uint8)100))),
                         String("channel 1 note-on C3 100"));

            ApplicationState all;
            all.configureLine("no-label spy");
            expectEquals(norm(all.receiveSpied(iac, MidiMessage::noteOn(1, 60, (uint8)100))),
                         String("channel 1 note-on C3 100"));
        }

        const String reset("\x1b[0m");

        beginTest("Messages have no color by default, nor off a color terminal");
        {
            ApplicationState plain;
            plain.setColorTerminal(true);
            plain.configureLine("spy");
            expect(!plain.receiveSpied(iac, MidiMessage::noteOn(1, 60, (uint8)100)).containsChar('\x1b'));

            ApplicationState piped;
            piped.configureLine("spy col auto");
            expect(!piped.receiveSpied(iac, MidiMessage::noteOn(1, 60, (uint8)100)).containsChar('\x1b'));
        }

        beginTest("Color auto gives each port and the MIDI input a color of its own");
        {
            ApplicationState s;
            s.setColorTerminal(true);
            s.configureLine("spy color auto ts");
            auto first = s.receiveSpied(iac, MidiMessage::noteOn(1, 60, (uint8)100));
            auto second = s.receiveSpied(synth2, MidiMessage::noteOn(1, 60, (uint8)100));
            auto input = s.receive(MidiMessage::noteOn(1, 60, (uint8)100));
            auto again = s.receiveSpied(iac, MidiMessage::controllerEvent(1, 7, 80));

            // the color starts the line, before the timestamp, and is reset
            // after it
            expect(first.startsWith("\x1b[36m") && first.endsWith("\n" + reset), first);
            expect(first.contains("[IAC Driver Bus 1]"), first);
            expect(second.startsWith("\x1b[33m") && second.endsWith(reset), second);
            expect(input.startsWith("\x1b[35m") && input.endsWith(reset), input);
            expect(again.startsWith("\x1b[36m") && again.endsWith(reset), again);
        }

        beginTest("A filtered-out message prints no color codes");
        {
            ApplicationState s;
            s.setColorTerminal(true);
            s.configureLine("spy col auto cc");
            expect(s.receiveSpied(iac, MidiMessage::noteOn(1, 60, (uint8)100)).isEmpty());
        }

        beginTest("Color none turns the colors back off, an unknown mode changes nothing");
        {
            ApplicationState s;
            s.setColorTerminal(true);
            s.configureLine("spy col auto col none col rainbow");
            expect(!s.receiveSpied(iac, MidiMessage::noteOn(1, 60, (uint8)100)).containsChar('\x1b'));
        }

        beginTest("Colp gives a port its color, and only that port without col auto");
        {
            ApplicationState s;
            s.setColorTerminal(true);
            s.configureLine("spy colp iac green");
            auto named = s.receiveSpied(iac, MidiMessage::noteOn(1, 60, (uint8)100));
            expect(named.startsWith("\x1b[32m") && named.endsWith(reset), named);
            expect(!s.receiveSpied(synth1, MidiMessage::noteOn(1, 60, (uint8)100)).containsChar('\x1b'));
        }

        beginTest("With col auto, the ports without a colp take the colors in turn");
        {
            ApplicationState s;
            s.setColorTerminal(true);
            s.configureLine("spy col auto colp synth bright-red colp iac none");
            // gray is bright black
            s.configureLine("colp \"IAC Driver Bus 2\" gray");
            const MidiDeviceInfo iac2 { "IAC Driver Bus 2", "1002" };
            const MidiDeviceInfo other { "Other", "4001" };
            expect(s.receiveSpied(synth1, MidiMessage::noteOn(1, 60, (uint8)100)).startsWith("\x1b[91m"));
            expect(s.receiveSpied(synth2, MidiMessage::noteOn(1, 60, (uint8)100)).startsWith("\x1b[91m"));
            expect(!s.receiveSpied(iac, MidiMessage::noteOn(1, 60, (uint8)100)).containsChar('\x1b'));
            expect(s.receiveSpied(iac2, MidiMessage::noteOn(1, 60, (uint8)100)).startsWith("\x1b[90m"));
            // the first color in turn, since the named ports didn't use any
            expect(s.receiveSpied(other, MidiMessage::noteOn(1, 60, (uint8)100)).startsWith("\x1b[36m"));
        }

        beginTest("A later colp wins, col none drops the colors given before it");
        {
            ApplicationState later;
            later.setColorTerminal(true);
            later.configureLine("spy colp iac green colp iac blue");
            expect(later.receiveSpied(iac, MidiMessage::noteOn(1, 60, (uint8)100)).startsWith("\x1b[34m"));

            ApplicationState cleared;
            cleared.setColorTerminal(true);
            cleared.configureLine("spy colp iac green col none colp synth red");
            expect(!cleared.receiveSpied(iac, MidiMessage::noteOn(1, 60, (uint8)100)).containsChar('\x1b'));
            expect(cleared.receiveSpied(synth1, MidiMessage::noteOn(1, 60, (uint8)100)).startsWith("\x1b[31m"));
        }

        beginTest("An unknown color is refused");
        {
            ApplicationState s;
            s.setColorTerminal(true);
            s.configureLine("spy colp iac rainbow");
            expect(!s.receiveSpied(iac, MidiMessage::noteOn(1, 60, (uint8)100)).containsChar('\x1b'));
        }

        beginTest("The configuration file sets colors, other lines are skipped, the command line wins");
        {
            TemporaryFile temp(".cfg");
            const File config = temp.getFile();
            config.replaceWithText("# my colors\n"
                                   "col auto\n"
                                   "  colp \"IAC Driver Bus 1\" yellow\n"
                                   "\n"
                                   "on\n"
                                   "colp synth\n");

            ApplicationState s;
            s.setColorTerminal(true);
            s.loadConfigFile(config);
            s.configureLine("spy");
            expect(s.receiveSpied(iac, MidiMessage::noteOn(1, 60, (uint8)100)).startsWith("\x1b[33m"));
            // the on line didn't set up a filter
            expect(s.receiveSpied(iac, MidiMessage::controllerEvent(1, 7, 80)).isNotEmpty());
            // col auto applies, and the colp line without a color was skipped
            expect(s.receiveSpied(synth1, MidiMessage::noteOn(1, 60, (uint8)100)).startsWith("\x1b[36m"));

            ApplicationState overridden;
            overridden.setColorTerminal(true);
            overridden.loadConfigFile(config);
            overridden.configureLine("spy colp iac blue");
            expect(overridden.receiveSpied(iac, MidiMessage::noteOn(1, 60, (uint8)100)).startsWith("\x1b[34m"));

            ApplicationState off;
            off.setColorTerminal(true);
            off.loadConfigFile(config);
            off.configureLine("spy col none");
            expect(!off.receiveSpied(iac, MidiMessage::noteOn(1, 60, (uint8)100)).containsChar('\x1b'));
        }

        beginTest("Both directions of a device can have colors of their own");
        {
            ApplicationState s;
            s.setColorTerminal(true);
            s.simulateInputPort();
            s.configureLine("spy iac colp synth red colp iac green");
            auto in = s.receive(MidiMessage::noteOn(1, 60, (uint8)100), "Synth");
            auto out = s.receiveSpied(iac, MidiMessage::noteOn(1, 60, (uint8)100));
            expect(in.startsWith("\x1b[31m<- [Synth]"), in);
            expect(out.startsWith("\x1b[32m-> [IAC Driver Bus 1]"), out);
        }

        beginTest("Where the spy isn't supported, creating one fails with a reason");
        {
            // the list itself can only be checked on macOS
#if JUCE_MAC
            expect(MidiSpy::isSupported());
#else
            expect(!MidiSpy::isSupported());
#endif
            if (!MidiSpy::isSupported())
            {
                Collector collector;
                String error;
                expect(MidiSpy::create(collector, error) == nullptr);
                expect(error.contains("only supported on macOS"), error);
            }
        }
    }
};

static SpyTests spyTests;
