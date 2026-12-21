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

#include "JuceHeader.h"

// Spies on what other applications send to MIDI output ports (CoreMIDI
// destinations). CoreMIDI doesn't let a client read what other clients send,
// so this goes through the spying driver that MIDI Monitor installs
// (~/Library/Audio/MIDI Drivers/MIDI Monitor.plugin), with the MIDISpy client
// in ThirdParty/MIDISpy. Only macOS has it: elsewhere isSupported() is false
// and create() fails.
class MidiSpy
{
public:
    struct Listener
    {
        virtual ~Listener() = default;

        // called on the spy's own thread, once for each complete message that
        // was sent to the destination
        virtual void spiedMessage(const MidiDeviceInfo& destination, const MidiMessage& msg) = 0;
    };

    static bool isSupported();

    // the ports that can be spied on: the MIDI output ports, as MidiOutput
    // lists them, so the names are the ones SendMIDI shows
    static Array<MidiDeviceInfo> availableDestinations();

    // contacts the spying driver; returns nullptr, with the reason in error,
    // when that isn't possible
    static std::unique_ptr<MidiSpy> create(Listener& listener, String& error);

    virtual ~MidiSpy() = default;

    // starts spying on a destination; false when it can't be found
    virtual bool connect(const MidiDeviceInfo& destination) = 0;
    virtual void disconnect(const MidiDeviceInfo& destination) = 0;
    virtual Array<MidiDeviceInfo> connectedDestinations() const = 0;
};

// Turns the bytes spied on one destination into complete messages. A packet can
// hold several messages, use running status, or carry a piece of a SysEx
// message, and real-time messages can sit in the middle of a SysEx message.
// JUCE's MidiDataConcatenator, which its own MIDI inputs use, handles all of
// that. Each destination needs a stream of its own, so the running status and
// the SysEx of one destination never mix with those of another.
class MidiSpyStream
{
public:
    MidiSpyStream(const MidiDeviceInfo& destination, MidiSpy::Listener& listener);

    // time is in seconds, on the Time::getMillisecondCounterHiRes() clock
    void push(const void* data, int size, double time);

    const MidiDeviceInfo& getDestination() const { return destination_; }

private:
    struct Dispatcher;

    MidiDeviceInfo destination_;
    MidiSpy::Listener& listener_;
    MidiDataConcatenator concatenator_;

    JUCE_DECLARE_NON_COPYABLE(MidiSpyStream)
};
