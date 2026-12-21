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
