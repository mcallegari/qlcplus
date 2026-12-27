/*
  Q Light Controller Plus
  iconmaskprovider.cpp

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

#include <QSvgRenderer>
#include <QImageReader>
#include <QPainter>
#include <QtMath>
#include <QVector>
#include <QUrl>

#include "iconmaskprovider.h"

#define MASK_DEFAULT_SIZE   256
#define MASK_ALPHA_LIMIT    32

/** Id of the optional SVG element that defines the lit area of an icon */
#define MASK_LIGHT_ELEMENT  QStringLiteral("light")

/**
 * Find the largest disc that fits in the empty area enclosed by the icon outline
 * (outline excluded), with a small margin. $outside flags the pixels outside the outline.
 */
static bool largestDot(const QImage &src, const QVector<bool> &outside, int w, int h,
                       QPointF &dotCenter, qreal &dotRadius)
{
    const float INF = 1e9f;
    const float D1 = 1.0f, D2 = 1.41421f;
    QVector<float> dist(w * h);

    // inner pixels: enclosed by the outline and not part of the outline itself
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
        {
            int i = y * w + x;
            bool inner = !outside[i] && qAlpha(src.pixel(x, y)) < MASK_ALPHA_LIMIT;
            dist[i] = inner ? INF : 0;
        }

    // two pass chamfer distance transform
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
        {
            int i = y * w + x;
            if (dist[i] == 0)
                continue;
            float d = INF;
            if (x > 0) d = qMin(d, dist[i - 1] + D1); else d = qMin(d, D1);
            if (y > 0) d = qMin(d, dist[i - w] + D1); else d = qMin(d, D1);
            if (x > 0 && y > 0) d = qMin(d, dist[i - w - 1] + D2);
            if (x < w - 1 && y > 0) d = qMin(d, dist[i - w + 1] + D2);
            dist[i] = qMin(dist[i], d);
        }
    for (int y = h - 1; y >= 0; y--)
        for (int x = w - 1; x >= 0; x--)
        {
            int i = y * w + x;
            if (dist[i] == 0)
                continue;
            float d = dist[i];
            if (x < w - 1) d = qMin(d, dist[i + 1] + D1); else d = qMin(d, D1);
            if (y < h - 1) d = qMin(d, dist[i + w] + D1); else d = qMin(d, D1);
            if (x < w - 1 && y < h - 1) d = qMin(d, dist[i + w + 1] + D2);
            if (x > 0 && y < h - 1) d = qMin(d, dist[i + w - 1] + D2);
            dist[i] = d;
        }

    // find the deepest point. On ties, prefer the one closest to the icon center
    float best = 0;
    QPointF center;
    qreal bestCenterDist = 0;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
        {
            float d = dist[y * w + x];
            if (d < best - 0.5f || d <= 0)
                continue;
            qreal cd = qPow(x - w / 2.0, 2) + qPow(y - h / 2.0, 2);
            if (d > best + 0.5f || cd < bestCenterDist)
            {
                best = qMax(best, d);
                center = QPointF(x + 0.5, y + 0.5);
                bestCenterDist = cd;
            }
        }

    if (best <= 0)
        return false;

    dotCenter = center;
    dotRadius = best * 0.88;
    return true;
}

IconMaskProvider::IconMaskProvider()
    : QQuickImageProvider(QQuickImageProvider::Image)
{
}

QString IconMaskProvider::localPath(const QString &url)
{
    if (url.startsWith("file:"))
        return QUrl(url).toLocalFile();
    if (url.startsWith("qrc:"))
        return url.mid(3);
    return url;
}

bool IconMaskProvider::loadSilhouette(const QString &path, const QSize &requestedSize,
                                      QImage &src, QVector<bool> &outside)
{
    QImageReader reader(path);
    QSize srcSize = reader.size();
    if (srcSize.isEmpty())
        srcSize = QSize(MASK_DEFAULT_SIZE, MASK_DEFAULT_SIZE);

    // render at a decent resolution, keeping the aspect ratio
    QSize target = requestedSize.isValid() && !requestedSize.isEmpty() ?
                       requestedSize.expandedTo(QSize(MASK_DEFAULT_SIZE, MASK_DEFAULT_SIZE)) :
                       QSize(MASK_DEFAULT_SIZE, MASK_DEFAULT_SIZE);
    reader.setScaledSize(srcSize.scaled(target, Qt::KeepAspectRatio));

    src = reader.read().convertToFormat(QImage::Format_ARGB32);

    // an SVG may define its lit area with an element (usually a group) with id="light":
    // in that case only that element is used to build the silhouette
    if (src.isNull() == false && path.endsWith(".svg", Qt::CaseInsensitive))
    {
        QSvgRenderer svg(path);
        QRectF vb = svg.viewBoxF();
        if (svg.isValid() && svg.elementExists(MASK_LIGHT_ELEMENT) && vb.width() > 0 && vb.height() > 0)
        {
            qreal sx = src.width() / vb.width();
            qreal sy = src.height() / vb.height();
            QRectF el = svg.transformForElement(MASK_LIGHT_ELEMENT).mapRect(svg.boundsOnElement(MASK_LIGHT_ELEMENT));
            QRectF target((el.x() - vb.x()) * sx, (el.y() - vb.y()) * sy, el.width() * sx, el.height() * sy);

            QImage lit(src.size(), QImage::Format_ARGB32);
            lit.fill(Qt::transparent);
            QPainter painter(&lit);
            painter.setRenderHint(QPainter::Antialiasing);
            svg.render(&painter, MASK_LIGHT_ELEMENT, target);
            painter.end();
            src = lit;
        }
    }
    if (src.isNull())
        return false;

    const int w = src.width();
    const int h = src.height();

    // flood fill the outside, starting from the borders, over the transparent pixels
    outside = QVector<bool>(w * h, false);
    QVector<int> stack;
    stack.reserve(w * 4 + h * 4);

    auto push = [&](int x, int y)
    {
        if (x < 0 || y < 0 || x >= w || y >= h)
            return;
        int i = y * w + x;
        if (outside[i] || qAlpha(src.pixel(x, y)) >= MASK_ALPHA_LIMIT)
            return;
        outside[i] = true;
        stack.append(i);
    };

    for (int x = 0; x < w; x++)
    {
        push(x, 0);
        push(x, h - 1);
    }
    for (int y = 0; y < h; y++)
    {
        push(0, y);
        push(w - 1, y);
    }

    while (stack.isEmpty() == false)
    {
        int i = stack.takeLast();
        int x = i % w, y = i / w;
        push(x + 1, y);
        push(x - 1, y);
        push(x, y + 1);
        push(x, y - 1);
    }

    return true;
}

bool IconMaskProvider::dotGeometry(const QString &url, QPointF &center, qreal &radius)
{
    QImage src;
    QVector<bool> outside;

    if (loadSilhouette(localPath(url), QSize(), src, outside) == false)
        return false;

    const int w = src.width();
    const int h = src.height();
    QPointF c;
    qreal r = 0;
    if (largestDot(src, outside, w, h, c, r) == false)
        return false;

    // normalized to the icon size: center in [0,1], radius relative to the width
    center = QPointF(c.x() / w, c.y() / h);
    radius = r / w;
    return true;
}

QImage IconMaskProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    QString path = localPath(QUrl::fromPercentEncoding(id.toUtf8()));
    QImage src;
    QVector<bool> outside;

    if (loadSilhouette(path, requestedSize, src, outside) == false)
    {
        if (size)
            *size = QSize();
        return QImage();
    }

    const int w = src.width();
    const int h = src.height();

    QImage mask(w, h, QImage::Format_ARGB32);
    for (int y = 0; y < h; y++)
    {
        QRgb *line = reinterpret_cast<QRgb *>(mask.scanLine(y));
        for (int x = 0; x < w; x++)
            line[x] = outside[y * w + x] ? qRgba(0, 0, 0, 0) : qRgba(255, 255, 255, 255);
    }

    if (size)
        *size = mask.size();

    return mask;
}
