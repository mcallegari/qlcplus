/*
  Q Light Controller Plus
  midi_test.cpp

  Copyright (c) Jano Svitok

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt

  Unless required by applicable law or agreed to in writing, software
  distributed under the License is distributed on an "AS IS" BASIS,
  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
  See the License for the specific language governing permissions and
  limitations under the License.
*/

#include <QTest>
#include <QSignalSpy>

#define private public
#include "midi_test.h"
#include "midiprotocol.h"
#include "midiinputdevice.h"

#undef private

/****************************************************************************
 * MIDI tests
 ****************************************************************************/

void Midi_Test::midiToInput()
{
    quint32 channel = 0;
    uchar value = 0;

    uchar midiChannel = 7;
    uchar cmd = MIDI_NOTE_ON | midiChannel;
    uchar data1 = 10;
    uchar data2 = 127;

    QLCMIDIProtocol::midiToInput(cmd, data1, data2, midiChannel, &channel, &value);

    QCOMPARE(channel, 138U);
    QCOMPARE(value, uchar(255U));
}

/** An input device with no backend, to feed it MIDI messages */
class MtcInputDevice_Stub : public MidiInputDevice
{
public:
    MtcInputDevice_Stub() : MidiInputDevice(QVariant(1), "MTC test") { }
    bool open() override { return true; }
    void close() override { }
    bool isOpen() const override { return true; }
};

void Midi_Test::mtc()
{
    MtcInputDevice_Stub dev;
    QSignalSpy spy(&dev, SIGNAL(timeCodeReceived(quint32)));
    const quint32 time = ((1 * 60 + 2) * 60 + 3) * 1000; // 01:02:03

    // quarter frames of 01:02:03, frame 10 at 25fps: the nibbles of frames,
    // seconds, minutes and hours, with the rate code in the last one
    const uchar nibbles[8] = { 0xA, 0x0, 0x3, 0x0, 0x2, 0x0, 0x1, 0x2 };

    // a sequence received from the middle is not a full position
    for (int p = 4; p < 8; p++)
        dev.processMtcQuarterFrame(uchar((p << 4) | nibbles[p]));
    QCOMPARE(spy.count(), 0);

    // the position of the first quarter frame (frame 10 = 400ms),
    // 2 frames later (40ms each at 25fps)
    for (int p = 0; p < 8; p++)
        dev.processMtcQuarterFrame(uchar((p << 4) | nibbles[p]));
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(0).toUInt(), time + 400 + 80);

    // a piece out of order breaks the sequence
    dev.processMtcQuarterFrame(uchar(0x00 | nibbles[0]));
    dev.processMtcQuarterFrame(uchar(0x20 | nibbles[2]));
    for (int p = 3; p < 8; p++)
        dev.processMtcQuarterFrame(uchar((p << 4) | nibbles[p]));
    QCOMPARE(spy.count(), 1);

    // a full frame: 01:02:03, frame 15 at 30fps
    uchar sysex[10] = { 0xF0, 0x7F, 0x7F, 0x01, 0x01, uchar((3 << 5) | 1), 2, 3, 15, 0xF7 };
    dev.processSysEx(sysex, 10);
    QCOMPARE(spy.count(), 2);
    QCOMPARE(spy.at(1).at(0).toUInt(), time + 500);

    // another SysEx message
    sysex[3] = 0x02;
    dev.processSysEx(sysex, 10);
    QCOMPARE(spy.count(), 2);

    QCOMPARE(MidiInputDevice::mtcToMsec(0, 0, 1, 12, 0), quint32(1500));
}

QTEST_MAIN(Midi_Test)
