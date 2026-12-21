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

// Compiles the MIDISpy client of MIDI Monitor (ThirdParty/MIDISpy, BSD license)
// into the macOS builds. Projucer's Linux and Windows exporters compile every
// .c file of a project, but only the Xcode exporter compiles .m files, so the
// client is included here instead of being listed in the projects. Objective-C
// accepts its C as it is.
#include "../ThirdParty/MIDISpy/MIDISpyClient.c"
