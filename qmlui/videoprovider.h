/*
  Q Light Controller Plus
  videoprovider.h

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

#ifndef VIDEOPROVIDER_H
#define VIDEOPROVIDER_H

#include <QQuickView>
#include <QQuickItem>
#include <QMediaPlayer>
#include <QPointer>
#include <QImage>
#include <QHash>
#include <QVideoSink>

#include "video.h"

class Doc;
class VideoContent;

/**
 * The live media of the Video functions being played, so that the
 * 3D preview can mirror them on its video surfaces: the video sink of
 * a playing video or the image of a shown picture.
 */
class MediaSourceRegistry final : public QObject
{
    Q_OBJECT

public:
    static MediaSourceRegistry *instance();

    struct Source
    {
        QPointer<QVideoSink> sink;
        QImage picture;
        /** increases with each new source: the highest is the latest */
        quint64 serial = 0;
    };

    /** Publish the media of the Video function $functionID.
     *  Returns a token to withdraw it */
    quint64 publish(quint32 functionID, QVideoSink *sink, const QImage &picture);
    /** Withdraw the media published with $token, unless
     *  a newer one was published for the same function */
    void withdraw(quint32 functionID, quint64 token);

    bool contains(quint32 functionID) const;
    Source source(quint32 functionID) const;

signals:
    void sourcesChanged();

private:
    explicit MediaSourceRegistry(QObject *parent = nullptr);

    QHash<quint32, Source> m_sources;
    quint64 m_serial = 0;
};

class VideoProvider final : public QObject
{
    Q_OBJECT
public:
    VideoProvider(QQuickView *view, Doc *doc, QObject *parent = 0);
    ~VideoProvider();

    /** Get the main QML view */
    QQuickView *view() const;
    /** Get/Set the shared fullscreen context */
    QQuickView *fullscreenContext() const;
    void setFullscreenContext(QQuickView *context);
    /** Force close any video windows and contexts */
    void shutdown();

protected slots:
    void slotFunctionAdded(quint32 id);
    void slotFunctionRemoved(quint32 id);

    void slotRequestPlayback();
    void slotRequestPause(bool enable);
    void slotRequestStop();

private:
    /** Reference of the QML view */
    QQuickView *m_view;
    /** Reference of the project workspace */
    Doc *m_doc;
    /** Map of the currently available Video functions */
    QMap<quint32, VideoContent *> m_videoMap;
    /** A single instance for fullscreen rendering shared between videos */
    QPointer<QQuickView> m_fullscreenContext;
};

class VideoContent final : public QObject
{
    Q_OBJECT

    Q_PROPERTY(quint32 id READ id CONSTANT)

public:
    explicit VideoContent(Video *video, VideoProvider *parent = nullptr);

    quint32 id() const;
    Q_INVOKABLE void destroyContext();

    /** Publish the media shown by a QML playback item: the video sink
     *  of a video, or the picture file of a picture when $sink is null.
     *  Returns the token to withdraw it */
    Q_INVOKABLE QVariant publishMedia(QObject *sink);
    Q_INVOKABLE void withdrawMedia(QVariant token);

    void playContent();
    void pauseContent(bool enable);
    void stopContent();

protected:
    QVariant getAttribute(quint32 id, const char *propName) const;
    void updateAttribute(quint32 id, const char *propName, QVariant value);

public slots:
    void slotDetectResolution();
    void slotAttributeChanged(int attrIndex, qreal value);

protected slots:
    void slotDurationChanged(qint64 duration);
    void slotMetaDataChanged();
    void slotWindowClosing();

protected:
    /** Reference to the parent video provider */
    VideoProvider *m_provider;
    /** reference to the actual Video Function */
    Video *m_video;
    /** temporary media player to retrieve the video resolution */
    QMediaPlayer *m_mediaPlayer;
    /** the video position considering its resolution and the target screen */
    QRect m_geometry;
    /** Quick context for windowed video playback */
    QPointer<QQuickView> m_viewContext;
};

#endif // VIDEOPROVIDER_H
