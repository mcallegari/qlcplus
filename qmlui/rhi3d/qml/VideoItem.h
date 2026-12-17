/*
  Q Light Controller Plus
  VideoItem.h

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

#pragma once

#include <QtCore/QMutex>
#include <QtCore/QPointer>
#include <QtGui/QImage>
#include <QtMultimedia/QMediaPlayer>

#include "qml/MeshItem.h"

class QVideoSink;
class QVideoFrame;

class VideoItem : public MeshItem
{
    Q_OBJECT
    Q_PROPERTY(QMediaPlayer *player READ player WRITE setPlayer NOTIFY playerChanged)
    Q_PROPERTY(int ledColumns READ ledColumns WRITE setLedColumns NOTIFY ledColumnsChanged)
    Q_PROPERTY(int ledRows READ ledRows WRITE setLedRows NOTIFY ledRowsChanged)

public:
    explicit VideoItem(QObject *parent = nullptr);

    MeshType type() const override { return MeshType::Video; }

    QMediaPlayer *player() const { return m_player; }
    void setPlayer(QMediaPlayer *player);

    int ledColumns() const { return m_ledColumns; }
    void setLedColumns(int columns);

    int ledRows() const { return m_ledRows; }
    void setLedRows(int rows);

    bool takeFrame(QImage &frame);

    /** Mirror the frames of $sink, owned by somebody else, or show $picture
     *  when $sink is null. With neither, the item shows black */
    void setSource(QVideoSink *sink, const QImage &picture = QImage());

Q_SIGNALS:
    void playerChanged();
    void ledColumnsChanged();
    void ledRowsChanged();

private:
    void onVideoFrameChanged(const QVideoFrame &frame);
    void setStillFrame(const QImage &image);
    QImage applyLedEffect(const QImage &image, int columns, int rows) const;

    QVideoSink *m_videoSink = nullptr;
    QPointer<QMediaPlayer> m_player;
    QPointer<QVideoSink> m_sourceSink;
    qint64 m_sourcePictureKey = 0;
    mutable QMutex m_frameMutex;
    QImage m_latestFrame;
    bool m_frameDirty = false;
    int m_ledColumns = 0;
    int m_ledRows = 0;
};
