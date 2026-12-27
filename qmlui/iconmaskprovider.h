/*
  Q Light Controller Plus
  iconmaskprovider.h

  Copyright (c) 2026 Thierry (bischop91)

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

#ifndef ICONMASKPROVIDER_H
#define ICONMASKPROVIDER_H

#include <QQuickImageProvider>
#include <QVector>

/**
 * Provides the silhouette of a 2D fixture icon: every pixel enclosed by the
 * icon outline is opaque white, everything outside is transparent.
 * Used by the 2D view to fill a custom icon with the fixture light color.
 *
 * Usage from QML: "image://iconmask/" + encodeURIComponent(iconUrl)
 */
class IconMaskProvider final : public QQuickImageProvider
{
public:
    IconMaskProvider();

    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;

    /** Compute the largest dot fitting in the lit area of an icon.
     *  $center is normalized to the icon size, $radius is relative to the icon width */
    static bool dotGeometry(const QString &url, QPointF &center, qreal &radius);

private:
    static QString localPath(const QString &url);
    static bool loadSilhouette(const QString &path, const QSize &requestedSize,
                               QImage &src, QVector<bool> &outside);
};

#endif // ICONMASKPROVIDER_H
