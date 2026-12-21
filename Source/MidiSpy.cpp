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

#include "MidiSpy.h"

// the part of the spy that is the same on every platform; the macOS spy itself
// is in MidiSpy_mac.mm

Array<MidiDeviceInfo> MidiSpy::availableDestinations()
{
    return MidiOutput::getAvailableDevices();
}

#if ! JUCE_MAC

bool MidiSpy::isSupported()
{
    return false;
}

std::unique_ptr<MidiSpy> MidiSpy::create(Listener&, String& error)
{
    error = "Spying on MIDI output ports is only supported on macOS";
    return nullptr;
}

#endif

// MidiDataConcatenator hands the messages it completes to a callback object
// with the same methods as a MidiInputCallback
struct MidiSpyStream::Dispatcher
{
    MidiSpyStream& stream;

    void handleIncomingMidiMessage(void*, const MidiMessage& msg)
    {
        stream.listener_.spiedMessage(stream.destination_, msg);
    }

    // a SysEx message that another status byte cut short: a MIDI input drops
    // it, and so does the spy
    void handlePartialSysexMessage(void*, const uint8*, int, double)
    {
    }
};

MidiSpyStream::MidiSpyStream(const MidiDeviceInfo& destination, MidiSpy::Listener& listener)
    : destination_(destination), listener_(listener), concatenator_(256)
{
}

void MidiSpyStream::push(const void* data, int size, double time)
{
    Dispatcher dispatcher { *this };
    concatenator_.pushMidiData(data, size, time, (void*)nullptr, dispatcher);
}
