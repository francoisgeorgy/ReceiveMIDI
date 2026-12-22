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

// The MIDISpy client's header comes before JuceHeader.h: the system headers it
// pulls in declare names, such as Nanoseconds, that the "using namespace juce"
// of JuceHeader.h would otherwise make ambiguous.
// AssertMacros.h, which it includes, would otherwise define macros like check()
// and verify() that clash with C++ code.
#ifndef __ASSERT_MACROS_DEFINE_VERSIONS_WITHOUT_UNDERSCORES
 #define __ASSERT_MACROS_DEFINE_VERSIONS_WITHOUT_UNDERSCORES 0
#endif
#include "../ThirdParty/MIDISpy/MIDISpyClient.h"

#include "MidiSpy.h"

#if JUCE_MAC

#include <Block.h>

#include <algorithm>
#include <memory>
#include <vector>

namespace
{
    String stringProperty(MIDIObjectRef object, CFStringRef property)
    {
        CFStringRef value = nullptr;
        if (MIDIObjectGetStringProperty(object, property, &value) != noErr || value == nullptr)
        {
            return {};
        }
        String result = String::fromCFString(value);
        CFRelease(value);
        return result;
    }

    // finds the CoreMIDI destination of a MIDI output port as MidiOutput lists
    // it. JUCE identifies an endpoint by its CoreMIDI unique ID, but when it
    // puts the name of the device in front of the name of the endpoint, it
    // puts the unique ID of the device in front of the endpoint's too
    // (getEndpointInfo in juce_CoreMidi_mac.mm), so any word of the identifier
    // can be the endpoint's
    MIDIEndpointRef findDestination(const MidiDeviceInfo& info)
    {
        StringArray ids;
        ids.addTokens(info.identifier, " ", "");

        const ItemCount count = MIDIGetNumberOfDestinations();
        for (ItemCount i = 0; i < count; ++i)
        {
            const MIDIEndpointRef endpoint = MIDIGetDestination(i);
            SInt32 uniqueID = 0;
            if (endpoint != 0
                && MIDIObjectGetIntegerProperty(endpoint, kMIDIPropertyUniqueID, &uniqueID) == noErr
                && ids.contains(String(uniqueID)))
            {
                return endpoint;
            }
        }

        // JUCE takes the unique ID of the entity when the endpoint has none,
        // which leaves only the name to go by
        for (ItemCount i = 0; i < count; ++i)
        {
            const MIDIEndpointRef endpoint = MIDIGetDestination(i);
            if (endpoint != 0
                && (stringProperty(endpoint, kMIDIPropertyDisplayName) == info.name
                    || stringProperty(endpoint, kMIDIPropertyName) == info.name))
            {
                return endpoint;
            }
        }

        return 0;
    }

    String describeError(OSStatus status)
    {
        switch (status)
        {
            case kMIDISpyDriverMissing:
                return "The MIDI spying driver isn't available. Launch MIDI Monitor once, so it installs "
                       "~/Library/Audio/MIDI Drivers/MIDI Monitor.plugin, then try again.";
            case kMIDISpyDriverCouldNotCommunicate:
                return "Couldn't communicate with the MIDI spying driver of MIDI Monitor. "
                       "Reinstall it by launching MIDI Monitor, then try again.";
            default:
                return "Couldn't start spying on MIDI output ports (error " + String((int)status) + ")";
        }
    }

    // a destination being spied on; its address is the refCon that the
    // MIDISpy client hands back with each packet list
    struct Connection
    {
        Connection(const MidiDeviceInfo& destination, MIDIEndpointRef e, MidiSpy::Listener& listener)
            : endpoint(e), stream(destination, listener)
        {
        }

        MIDIEndpointRef endpoint;
        MidiSpyStream stream;
    };

    // what the read block shares with the spy; the block keeps it alive, so
    // a packet list that arrives while the spy shuts down finds it still there
    struct Shared
    {
        CriticalSection lock;
        std::vector<std::unique_ptr<Connection>> connections;

        bool contains(const Connection* connection) const
        {
            return std::any_of(connections.begin(), connections.end(),
                               [connection](const std::unique_ptr<Connection>& c) { return c.get() == connection; });
        }
    };
}

class MacMidiSpy : public MidiSpy
{
public:
    MacMidiSpy(Listener& listener, MIDISpyClientRef client)
        : listener_(listener), client_(client), shared_(std::make_shared<Shared>())
    {
    }

    ~MacMidiSpy() override
    {
        {
            // a late packet list for a connection that is gone is ignored
            const ScopedLock sl(shared_->lock);
            shared_->connections.clear();
        }
        // disposing the port disconnects all its destinations
        if (port_ != nullptr)
        {
            MIDISpyPortDispose(port_);
        }
        if (client_ != nullptr)
        {
            MIDISpyClientDispose(client_);
        }
        if (readBlock_ != nullptr)
        {
            Block_release(readBlock_);
        }
    }

    OSStatus createPort()
    {
        // the client calls the block on its own listener thread
        std::shared_ptr<Shared> shared = shared_;
        readBlock_ = Block_copy(^(const MIDIPacketList* packetList, void* refCon)
        {
            // the time of a packet is what the sender asked for, often zero, so
            // the time it got spied on is used instead; a delayed send shows
            // up only when it goes out (whether a future time ever reaches the
            // spy is unverified)
            const double time = Time::getMillisecondCounterHiRes() * 0.001;

            const ScopedLock sl(shared->lock);
            auto* connection = static_cast<Connection*>(refCon);
            if (packetList == nullptr || !shared->contains(connection))
            {
                return;
            }

            const MIDIPacket* packet = &packetList->packet[0];
            for (UInt32 i = 0; i < packetList->numPackets; ++i)
            {
                connection->stream.push(packet->data, (int)packet->length, time);
                packet = MIDIPacketNext(packet);
            }
        });

        return MIDISpyPortCreate(client_, readBlock_, &port_);
    }

    bool connect(const MidiDeviceInfo& destination) override
    {
        const MIDIEndpointRef endpoint = findDestination(destination);
        if (endpoint == 0)
        {
            return false;
        }

        const ScopedLock sl(shared_->lock);
        for (auto& c : shared_->connections)
        {
            if (c->stream.getDestination().identifier == destination.identifier)
            {
                return true;
            }
        }

        auto connection = std::make_unique<Connection>(destination, endpoint, listener_);
        if (MIDISpyPortConnectDestination(port_, endpoint, connection.get()) != noErr)
        {
            // kMIDISpyConnectionAlreadyExists included: another port name led
            // to the same destination, which is already being spied on
            return false;
        }
        shared_->connections.push_back(std::move(connection));
        return true;
    }

    void disconnect(const MidiDeviceInfo& destination) override
    {
        const ScopedLock sl(shared_->lock);
        auto& connections = shared_->connections;
        for (auto it = connections.begin(); it != connections.end(); ++it)
        {
            if ((*it)->stream.getDestination().identifier == destination.identifier)
            {
                // the endpoint may be gone already; the client still finds
                // its connection by the reference
                MIDISpyPortDisconnectDestination(port_, (*it)->endpoint);
                connections.erase(it);
                return;
            }
        }
    }

    Array<MidiDeviceInfo> connectedDestinations() const override
    {
        Array<MidiDeviceInfo> result;
        const ScopedLock sl(shared_->lock);
        for (auto& c : shared_->connections)
        {
            result.add(c->stream.getDestination());
        }
        return result;
    }

private:
    Listener& listener_;
    MIDISpyClientRef client_ { nullptr };
    MIDISpyPortRef port_ { nullptr };
    MIDIReadBlock readBlock_ { nullptr };
    std::shared_ptr<Shared> shared_;

    JUCE_DECLARE_NON_COPYABLE(MacMidiSpy)
};

bool MidiSpy::isSupported()
{
    return true;
}

std::unique_ptr<MidiSpy> MidiSpy::create(Listener& listener, String& error)
{
    MIDISpyClientRef client = nullptr;
    OSStatus status = MIDISpyClientCreate(&client);
    if (status != noErr)
    {
        error = describeError(status);
        return nullptr;
    }

    // from here on, the spy disposes the client
    auto spy = std::make_unique<MacMidiSpy>(listener, client);
    status = spy->createPort();
    if (status != noErr)
    {
        error = describeError(status);
        return nullptr;
    }

    return spy;
}

#endif
