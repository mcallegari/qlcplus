/*
  Q Light Controller
  midiinputdevice.cpp

  Copyright (c) Heikki Junnila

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

#include <QDebug>
#include <cstring>
#include "midiinputdevice.h"

MidiInputDevice::MidiInputDevice(const QVariant& uid, const QString& name, QObject* parent)
    : MidiDevice(uid, name, Input, parent)
    , m_mtcPieces(0)
{
    memset(m_mtcNibbles, 0, sizeof(m_mtcNibbles));
    //qDebug() << Q_FUNC_INFO;
}

MidiInputDevice::~MidiInputDevice()
{
    //qDebug() << Q_FUNC_INFO;
}

void MidiInputDevice::emitValueChanged(uint channel, uchar value)
{
    emit valueChanged(uid(), channel, value);
}

/*****************************************************************************
 * MIDI timecode (MTC)
 *****************************************************************************/

quint32 MidiInputDevice::mtcToMsec(uint hours, uint minutes, uint seconds, uint frames, uint rate)
{
    // drop frame labels follow the wall clock, with 30 frames per second
    static const uint fps[] = { 24, 25, 30, 30 };

    return ((hours * 60 + minutes) * 60 + seconds) * 1000 + (frames * 1000) / fps[rate & 0x03];
}

void MidiInputDevice::processMtcQuarterFrame(uchar data)
{
    uint piece = (data >> 4) & 0x07;

    // a new sequence starts at piece 0. Only a running forward
    // timecode is followed: the pieces must arrive in order
    if (piece == 0)
        m_mtcPieces = 0;
    else if ((m_mtcPieces & (1 << (piece - 1))) == 0)
        return;

    m_mtcNibbles[piece] = data & 0x0F;
    m_mtcPieces |= (1 << piece);

    if (piece != 7 || m_mtcPieces != 0xFF)
        return;

    uint frames = m_mtcNibbles[0] | ((m_mtcNibbles[1] & 0x01) << 4);
    uint seconds = m_mtcNibbles[2] | ((m_mtcNibbles[3] & 0x03) << 4);
    uint minutes = m_mtcNibbles[4] | ((m_mtcNibbles[5] & 0x03) << 4);
    uint hours = m_mtcNibbles[6] | ((m_mtcNibbles[7] & 0x01) << 4);
    uint rate = (m_mtcNibbles[7] >> 1) & 0x03;

    // the 8 quarter frames take 2 frames, and the position they carry is
    // the one of the first of them: the timecode is now 2 frames later
    quint32 frameMs = rate == 0 ? 1000 / 24 : (rate == 1 ? 1000 / 25 : 1000 / 30);
    emit timeCodeReceived(mtcToMsec(hours, minutes, seconds, frames, rate) + 2 * frameMs);
}

void MidiInputDevice::processSysEx(const uchar *data, int length)
{
    // MTC full frame: F0 7F <device> 01 01 hr mn sc fr F7,
    // with the rate code in bits 5-6 of hr
    if (data == NULL || length < 10)
        return;

    if (data[0] != 0xF0 || data[1] != 0x7F || data[3] != 0x01 || data[4] != 0x01)
        return;

    uint rate = (data[5] >> 5) & 0x03;
    uint hours = data[5] & 0x1F;

    // a full frame restarts the quarter frames sequence
    m_mtcPieces = 0;

    emit timeCodeReceived(mtcToMsec(hours, data[6] & 0x3F, data[7] & 0x3F, data[8] & 0x1F, rate));
}
