/*
  Q Light Controller
  midiinputdevice.h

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

#ifndef MIDIINPUTDEVICE_H
#define MIDIINPUTDEVICE_H

#include "mididevice.h"

class MidiInputDevice : public MidiDevice
{
    Q_OBJECT

public:
    MidiInputDevice(const QVariant& uid, const QString& name, QObject* parent = 0);
    virtual ~MidiInputDevice();

    void emitValueChanged(uint channel, uchar value);

signals:
    void valueChanged(const QVariant& uid, ushort channel, uchar value);

    /*************************************************************************
     * MIDI timecode (MTC)
     *************************************************************************/
public:
    /** Process the data byte of a quarter frame message (0xF1). The
     *  timecode position is emitted every 8 quarter frames, once a full
     *  one is assembled. Called by the input thread/callback */
    void processMtcQuarterFrame(uchar data);

    /** Process a SysEx message, from 0xF0 to 0xF7. A MTC full frame
     *  message emits its timecode position */
    void processSysEx(const uchar *data, int length);

    /** Convert a timecode to milliseconds. $rate is the MTC rate code:
     *  0 = 24fps, 1 = 25fps, 2 = 29.97fps (drop frame), 3 = 30fps */
    static quint32 mtcToMsec(uint hours, uint minutes, uint seconds, uint frames, uint rate);

signals:
    void timeCodeReceived(quint32 msec);

private:
    /** The nibbles of the quarter frames received, by piece number */
    uchar m_mtcNibbles[8];
    /** The pieces received since piece 0 (one bit per piece) */
    uchar m_mtcPieces;
};

#endif
