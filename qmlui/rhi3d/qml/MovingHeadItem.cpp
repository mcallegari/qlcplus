/*
  Q Light Controller Plus
  MovingHeadItem.cpp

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

#include "qml/MovingHeadItem.h"
#include "qlcfile.h"
#include "qlcconfig.h"

#include <QDir>
#include <QFileInfo>
#include <QDebug>
#include <QUrl>

#include <QtMath>

static QString localPathForFileCheck(const QString &path)
{
    const QUrl url(path);
    if (url.isValid() && url.isLocalFile())
        return url.toLocalFile();
    return path;
}

MovingHeadItem::MovingHeadItem(QObject *parent)
    : MeshItem(parent)
{
    m_path = QDir::cleanPath(QLCFile::systemDirectory(MESHESDIR).path()
                             + QDir::separator() + "fixtures"
                             + QDir::separator() + "moving_head.glb");
}

void MovingHeadItem::setPath(const QString &path)
{
    if (m_path == path)
        return;

    if (path.isEmpty())
    {
        qWarning() << "MovingHeadItem: empty mesh path";
    }
    else if (!QFileInfo::exists(localPathForFileCheck(path)))
    {
        qWarning() << "MovingHeadItem: mesh path does not exist:" << path;
    }

    m_path = path;
    emit pathChanged();
    notifyParent();
}

void MovingHeadItem::setColor(const QVector3D &color)
{
    if (m_color == color)
        return;
    m_color = color;
    emit colorChanged();
    notifyParent();
}

void MovingHeadItem::setIntensity(float intensity)
{
    if (qFuzzyCompare(m_intensity, intensity))
        return;
    m_intensity = intensity;
    emit intensityChanged();
    notifyParent();
}

void MovingHeadItem::setZoom(float zoom)
{
    if (qFuzzyCompare(m_zoom, zoom))
        return;
    m_zoom = zoom;
    emit zoomChanged();
    notifyParent();
}

void MovingHeadItem::setBeamMode(bool enabled)
{
    if (m_beamMode == enabled)
        return;
    m_beamMode = enabled;
    emit beamModeChanged();
    notifyParent();
}

void MovingHeadItem::setBeamRadius(float radius)
{
    if (qFuzzyCompare(m_beamRadius, radius))
        return;
    m_beamRadius = radius;
    emit beamRadiusChanged();
    notifyParent();
}

void MovingHeadItem::setPan(float panDegrees)
{
    if (qFuzzyCompare(m_pan, panDegrees))
        return;
    m_pan = panDegrees;
    emit panChanged();
    notifyParent();
}

void MovingHeadItem::setTilt(float tiltDegrees)
{
    if (qFuzzyCompare(m_tilt, tiltDegrees))
        return;
    m_tilt = tiltDegrees;
    emit tiltChanged();
    notifyParent();
}

void MovingHeadItem::setGoboPath(const QString &path)
{
    if (m_goboPath == path)
        return;
    m_goboPath = path;
    emit goboPathChanged();
    notifyParent();
}

void MovingHeadItem::setGoboRotation(float degrees)
{
    if (qFuzzyCompare(m_goboRotation, degrees))
        return;
    m_goboRotation = degrees;
    emit goboRotationChanged();
    notifyParent();
}

void MovingHeadItem::setGoboShake(float degrees)
{
    if (qFuzzyCompare(m_goboShake, degrees))
        return;
    m_goboShake = degrees;
    emit goboShakeChanged();
    notifyParent();
}

void MovingHeadItem::setPrismFacets(int facets)
{
    if (m_prismFacets == facets)
        return;
    m_prismFacets = facets;
    emit prismFacetsChanged();
    notifyParent();
}

void MovingHeadItem::setPrismRotation(float degrees)
{
    if (qFuzzyCompare(m_prismRotation, degrees))
        return;
    m_prismRotation = degrees;
    emit prismRotationChanged();
    // rotation has no visible effect while the prism is out of the beam
    if (m_prismFacets >= 2)
        notifyParent();
}

void MovingHeadItem::setPrismSpread(float degrees)
{
    if (qFuzzyCompare(m_prismSpread, degrees))
        return;
    m_prismSpread = degrees;
    emit prismSpreadChanged();
    notifyParent();
}

Light MovingHeadItem::toLight() const
{
    Light light;
    light.type = Light::Type::Spot;
    light.position = QVector3D(0.0f, 0.0f, 0.0f);
    light.direction = QVector3D(0.0f, -1.0f, 0.0f);
    light.color = m_color;
    light.intensity = m_intensity;
    light.range = 20.0f;
    light.beamRadius = m_beamRadius;
    light.beamShape = m_beamMode
            ? Light::BeamShapeType::BeamShape
            : Light::BeamShapeType::ConeShape;
    if (m_beamMode)
    {
        // BeamShape is evaluated cylindrically in the lighting shader, but
        // a few auxiliary paths still rely on spot-cone parameters.
        // Use an almost-flat frustum so any residual cone apex offset is
        // effectively zero-height at the emitter.
        const float halfAngle = qDegreesToRadians(85.0f);
        light.outerCone = halfAngle;
        light.innerCone = qDegreesToRadians(80.0f);
    }
    else
    {
        const float halfAngle = qDegreesToRadians(m_zoom * 0.5f);
        light.outerCone = halfAngle;
        light.innerCone = halfAngle * 0.8f;
    }
    light.castShadows = true;
    light.goboPath = m_goboPath;
    light.goboRotation = qDegreesToRadians(m_goboRotation);
    light.goboShake = qDegreesToRadians(m_goboShake);
    if (m_prismFacets >= 2)
    {
        light.prismFacets = m_prismFacets;
        light.prismRotation = qDegreesToRadians(m_prismRotation);
        light.prismSpread = qDegreesToRadians(qBound(0.0f, m_prismSpread, 45.0f));
    }
    return light;
}
