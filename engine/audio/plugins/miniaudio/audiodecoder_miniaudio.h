/*
  Q Light Controller Plus
  audiodecoder_miniaudio.h

  Copyright (c) Massimo Callegari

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

#ifndef AUDIODECODER_MINIAUDIO_H
#define AUDIODECODER_MINIAUDIO_H

#include <QByteArray>
#include <QFile>
#include <QStringList>

#include "audiodecoder.h"
#include "miniaudio/miniaudio.h"

/** @addtogroup engine_audio Audio
 * @{
 */

/**
 * Audio decoder based on the bundled miniaudio library, for the platforms
 * where libsndfile is not available. Android content:// URIs are supported.
 */
class AudioDecoderMiniaudio final : public AudioDecoder
{
    Q_OBJECT
    Q_INTERFACES(AudioDecoder)
    Q_PLUGIN_METADATA(IID QLCPlusAudioPlugin_iid)

public:
    AudioDecoderMiniaudio();
    virtual ~AudioDecoderMiniaudio();

    /** @reimp */
    AudioDecoder *createCopy() override;

    /** @reimp */
    int priority() const override;

    /** @reimp */
    bool initialize(const QString &path) override;

    /** @reimp */
    qint64 totalTime() override;

    /** @reimp */
    int bitrate() override;

    /** @reimp */
    qint64 read(char *audio, qint64 maxSize) override;

    /** @reimp */
    void seek(qint64 time) override;

    /** @reimp */
    QStringList supportedFormats() override;

private:
    /** Open the source file, which can be an Android content:// URI */
    bool openFile(const QString &path);

    /** Release the decoder and the source file */
    void close();

    /** miniaudio callbacks to access the source file */
    static ma_result readCallback(ma_decoder *decoder, void *buffer, size_t bytesToRead, size_t *bytesRead);
    static ma_result seekCallback(ma_decoder *decoder, ma_int64 offset, ma_seek_origin origin);

private:
    QFile m_file;
    /** Encoded content of Ogg files, which are decoded from memory */
    QByteArray m_data;
    ma_decoder m_decoder;
    bool m_initialized;
    int m_bitrate;
    quint32 m_freq;
    quint32 m_channels;
    qint64 m_totalTime;
};

/** @} */

#endif // AUDIODECODER_MINIAUDIO_H
