/*
  Q Light Controller Plus
  artnet_test.cpp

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

#define private public
#include "artnet_test.h"
#include "artnetpacketizer.h"
#undef private

/****************************************************************************
 * ArtNet tests
 ****************************************************************************/

void ArtNet_Test::setupArtNetDmx()
{
    ArtNetPacketizer ap;

    QByteArray data;
    const QByteArray empty;
    const QByteArray fifty(50, 10);
    const QByteArray fiftyone(51, 10);
    const QByteArray full(512, 20);

    // empty data
    ap.setupArtNetDmx(data, 0, empty);

    QCOMPARE(data.size(), 20);
    QCOMPARE(data.data(), "Art-Net");

    // full data
    ap.setupArtNetDmx(data, 0, full);

    QCOMPARE(data.size(), 18 + 512);
    QCOMPARE(data.data(), "Art-Net");

    // partial data
    ap.setupArtNetDmx(data, 0, fifty);

    QCOMPARE(data.size(), 18 + 50);
    QCOMPARE(data.data(), "Art-Net");

    ap.setupArtNetDmx(data, 0, fiftyone);

    QCOMPARE(data.size(), 18 + 52);
    QCOMPARE(data.data(), "Art-Net");
}

void ArtNet_Test::universeRoundTrip()
{
    ArtNetPacketizer ap;
    QByteArray data;
    quint16 code = 0;
    quint32 universe = 0;
    QByteArray dmx;

    // a universe with the low byte >= 0x80 used to be read back negative
    // (QByteArray::at() returns a signed char)
    const QList<int> universes = QList<int>() << 0 << 127 << 128 << 255 << 0x1B3 << 0x7FFF;
    foreach (int u, universes)
    {
        ap.setupArtNetDmx(data, u, QByteArray(2, 0));
        QVERIFY(ap.checkPacketAndCode(data, code) == true);
        QCOMPARE(code, quint16(ARTNET_DMX));
        QVERIFY(ap.fillDMXdata(data, dmx, universe) == true);
        QCOMPARE(universe, quint32(u));

        // the RDM frame Net is in the same position as the TOD data one
        QByteArray frame(1, char(0xCC));
        frame.append(QByteArray(24, char(0xAA)));
        ap.setupArtNetRdmFrame(data, u, frame);
        QVERIFY(ap.checkPacketAndCode(data, code) == true);
        QCOMPARE(code, quint16(ARTNET_RDM));
        QVERIFY(ap.processRDMframe(data, universe, frame) == true);
        QCOMPARE(universe, quint32(u));
    }

    // an OpCode with the high byte >= 0x80
    data = QByteArray("Art-Net", 8);
    data.append(char(ARTNET_TIMECODE & 0xFF));
    data.append(char(ARTNET_TIMECODE >> 8));
    data.append(QByteArray(9, 0));
    QVERIFY(ap.checkPacketAndCode(data, code) == true);
    QCOMPARE(code, quint16(ARTNET_TIMECODE));
}

void ArtNet_Test::timeCode()
{
    ArtNetPacketizer ap;
    quint32 msec = 0;

    // 01:05:34, frame 12 at 25fps (EBU)
    QByteArray data("Art-Net", 8);
    data.append(char(ARTNET_TIMECODE & 0xFF));
    data.append(char(ARTNET_TIMECODE >> 8));
    data.append(char(0x00)); // ProtVerHi
    data.append(char(0x0e)); // ProtVerLo
    data.append(char(0x00)); // Filler1
    data.append(char(0x00)); // StreamId
    data.append(char(12));   // Frames
    data.append(char(34));   // Seconds
    data.append(char(5));    // Minutes
    data.append(char(1));    // Hours
    data.append(char(1));    // Type: EBU

    QVERIFY(ap.processTimeCode(data, msec) == true);
    QCOMPARE(msec, quint32(((1 * 60 + 5) * 60 + 34) * 1000 + 480));

    // 30fps (SMPTE): frame 15 is half a second
    data[18] = char(3);
    data[14] = char(15);
    QVERIFY(ap.processTimeCode(data, msec) == true);
    QCOMPARE(msec, quint32(((1 * 60 + 5) * 60 + 34) * 1000 + 500));

    // invalid type
    data[18] = char(4);
    QVERIFY(ap.processTimeCode(data, msec) == false);

    // too short
    QVERIFY(ap.processTimeCode(data.left(18), msec) == false);
}

QTEST_MAIN(ArtNet_Test)
