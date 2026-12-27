/*
  Q Light Controller Plus
  audiodecoder_miniaudio.cpp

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

#include <QDebug>

#include "audiodecoder_miniaudio.h"
#if defined(Q_OS_ANDROID)
#include "androidcontent.h"
#endif

AudioDecoderMiniaudio::AudioDecoderMiniaudio()
    : m_initialized(false)
    , m_bitrate(0)
    , m_freq(0)
    , m_channels(0)
    , m_totalTime(0)
{
}

AudioDecoderMiniaudio::~AudioDecoderMiniaudio()
{
    close();
}

AudioDecoder *AudioDecoderMiniaudio::createCopy()
{
    return new AudioDecoderMiniaudio();
}

int AudioDecoderMiniaudio::priority() const
{
    return 20;
}

void AudioDecoderMiniaudio::close()
{
    if (m_initialized)
        ma_decoder_uninit(&m_decoder);

    m_initialized = false;
    m_file.close();
    m_data.clear();
    m_bitrate = 0;
    m_freq = 0;
    m_channels = 0;
    m_totalTime = 0;
}

bool AudioDecoderMiniaudio::openFile(const QString &path)
{
#if defined(Q_OS_ANDROID)
    if (path.startsWith("content:"))
        return AndroidContent::open(m_file, path, QIODevice::ReadOnly);
#endif

    m_file.setFileName(path);
    return m_file.open(QIODevice::ReadOnly);
}

bool AudioDecoderMiniaudio::initialize(const QString &path)
{
    close();

    if (path.isEmpty())
        return false;

    if (openFile(path) == false)
    {
        qWarning() << "DecoderMiniaudio: failed to open:" << path << m_file.errorString();
        return false;
    }

    const qint64 fileSize = m_file.size();

    // always decode to 16bit, with the source channels and sample rate
    ma_decoder_config config = ma_decoder_config_init(ma_format_s16, 0, 0);
    ma_result result;

    if (m_file.peek(4) == "OggS")
    {
        // miniaudio can determine the duration of Vorbis streams
        // only when they are entirely available in memory
        m_data = m_file.readAll();
        m_file.close();
        result = ma_decoder_init_memory(m_data.constData(), size_t(m_data.size()), &config, &m_decoder);
    }
    else
    {
        result = ma_decoder_init(readCallback, seekCallback, &m_file, &config, &m_decoder);
    }

    if (result != MA_SUCCESS)
    {
        qWarning() << "DecoderMiniaudio: failed to decode:" << path << ma_result_description(result);
        close();
        return false;
    }

    m_initialized = true;
    m_freq = m_decoder.outputSampleRate;
    m_channels = m_decoder.outputChannels;

    ma_uint64 frames = 0;
    if (ma_decoder_get_length_in_pcm_frames(&m_decoder, &frames) != MA_SUCCESS)
        qWarning() << "DecoderMiniaudio: unknown duration:" << path;

    m_totalTime = qint64(frames * 1000 / m_freq);
    if (m_totalTime > 0)
        m_bitrate = int(fileSize * 8.0 / m_totalTime + 0.5);

    configure(m_freq, int(m_channels), PCM_S16LE);
    qDebug() << "DecoderMiniaudio: detected format: Sample Rate:" << m_freq
             << ", Channels:" << m_channels << ", Duration:" << m_totalTime;

    return true;
}

qint64 AudioDecoderMiniaudio::totalTime()
{
    return m_totalTime;
}

int AudioDecoderMiniaudio::bitrate()
{
    return m_bitrate;
}

qint64 AudioDecoderMiniaudio::read(char *audio, qint64 maxSize)
{
    if (m_initialized == false || maxSize <= 0)
        return 0;

    const qint64 frameSize = qint64(sizeof(ma_int16)) * m_channels;
    ma_uint64 framesRead = 0;

    // at the end of the stream this fails with MA_AT_END and 0 frames read
    ma_decoder_read_pcm_frames(&m_decoder, audio, ma_uint64(maxSize / frameSize), &framesRead);

    return qint64(framesRead) * frameSize;
}

void AudioDecoderMiniaudio::seek(qint64 time)
{
    if (m_initialized)
        ma_decoder_seek_to_pcm_frame(&m_decoder, ma_uint64(qMax<qint64>(0, time)) * m_freq / 1000);
}

QStringList AudioDecoderMiniaudio::supportedFormats()
{
    return QStringList() << "*.wav" << "*.aiff" << "*.flac" << "*.oga" << "*.ogg" << "*.mp3";
}

ma_result AudioDecoderMiniaudio::readCallback(ma_decoder *decoder, void *buffer, size_t bytesToRead, size_t *bytesRead)
{
    QFile *file = static_cast<QFile *>(decoder->pUserData);
    const qint64 count = file->read(static_cast<char *>(buffer), qint64(bytesToRead));

    *bytesRead = count > 0 ? size_t(count) : 0;

    if (count < 0)
        return MA_IO_ERROR;

    return (count == 0 && bytesToRead > 0) ? MA_AT_END : MA_SUCCESS;
}

ma_result AudioDecoderMiniaudio::seekCallback(ma_decoder *decoder, ma_int64 offset, ma_seek_origin origin)
{
    QFile *file = static_cast<QFile *>(decoder->pUserData);
    qint64 position = offset;

    if (origin == ma_seek_origin_current)
        position += file->pos();
    else if (origin == ma_seek_origin_end)
        position += file->size();

    // QFile allows to seek past the end of a file, while decoders expect an error
    if (position < 0 || position > file->size())
        return MA_BAD_SEEK;

    return file->seek(position) ? MA_SUCCESS : MA_BAD_SEEK;
}
