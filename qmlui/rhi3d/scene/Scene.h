/*
  Q Light Controller Plus
  Scene.h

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

#include <QtCore/QVector>
#include <QtCore/QString>
#include <QtGui/QVector3D>
#include <QtGui/QVector2D>

#include "scene/Camera.h"
#include "scene/Mesh.h"

struct Light
{
    enum class Type
    {
        Directional,
        Point,
        Spot,
        Area
    };
    enum class BeamShapeType
    {
        ConeShape,
        BeamShape
    };

    Type type = Type::Point;
    QVector3D color = QVector3D(1.0f, 1.0f, 1.0f);
    float intensity = 1.0f;
    QVector3D position;
    QVector3D direction;
    float range = 10.0f;
    float innerCone = 0.5f;
    float outerCone = 0.7f;
    QVector2D areaSize = QVector2D(1.0f, 1.0f);
    QVector3D areaRight;       // area lights: direction of the width. Null derives it from the direction
    bool castShadows = true;
    int qualitySteps = 8;
    QString goboPath;
    float goboRotation = 0.0f; // radians, around the beam axis
    float goboShake = 0.0f;    // radians, lateral image deviation
    int prismFacets = 0;       // number of prism faces. < 2 means no prism
    float prismRotation = 0.0f; // radians, around the beam axis
    float prismSpread = 0.0f;  // radians, deflection of each facet image from the beam axis
    float beamRadius = 0.15f;
    float smokeGain = 1.0f;    // brightness multiplier of the beam in the smoke
    BeamShapeType beamShape = BeamShapeType::ConeShape;
};

// A light emitting rectangle lighting the smoke: a group of pixel bar
// emitters or a tile of an LED wall / video. It emits from its front face,
// towards normal, and spans size.x along right and size.y along normal x right
struct EmissivePatch
{
    QVector3D center;
    QVector3D normal;
    QVector3D right;
    QVector2D size;
    QVector3D radiance;

    bool operator==(const EmissivePatch &other) const
    {
        return center == other.center && normal == other.normal && right == other.right
                && size == other.size && radiance == other.radiance;
    }
};

// Unit vector along the width of an area light, perpendicular to its direction.
// When not set, it is horizontal (perpendicular to the world up axis), or the
// world X axis for lights pointing straight up or down
inline QVector3D areaLightRight(const Light &light)
{
    const QVector3D normal = light.direction.normalized();
    QVector3D right = light.areaRight - normal * QVector3D::dotProduct(light.areaRight, normal);
    if (right.lengthSquared() < 1e-8f)
        right = QVector3D::crossProduct(QVector3D(0.0f, 1.0f, 0.0f), normal);
    if (right.lengthSquared() < 1e-8f)
        right = QVector3D(1.0f, 0.0f, 0.0f);
    return right.normalized();
}

class RhiScene
{
public:
    enum class BeamModel
    {
        SoftHaze,
        Physical
    };
    Camera &camera()
    {
        return m_camera;
    }
    const Camera &camera() const
    {
        return m_camera;
    }

    QVector<Mesh> &meshes()
    {
        return m_meshes;
    }
    const QVector<Mesh> &meshes() const
    {
        return m_meshes;
    }

    QVector<Light> &lights()
    {
        m_lightsDirty = true;
        return m_lights;
    }
    const QVector<Light> &lights() const
    {
        return m_lights;
    }
    bool setLights(const QVector<Light> &lights);
    void markLightsDirty() { m_lightsDirty = true; }
    bool lightsDirty() const { return m_lightsDirty; }

    const QVector<EmissivePatch> &emissivePatches() const
    {
        return m_emissivePatches;
    }
    void setEmissivePatches(const QVector<EmissivePatch> &patches)
    {
        if (patches == m_emissivePatches)
            return;
        m_emissivePatches = patches;
        ++m_emissivePatchesRevision;
    }
    // changes whenever the patches do
    quint64 emissivePatchesRevision() const
    {
        return m_emissivePatchesRevision;
    }
    void clearLightsDirty() { m_lightsDirty = false; }

    QVector3D ambientLight() const
    {
        return m_ambientLight;
    }
    void setAmbientLight(const QVector3D &ambient)
    {
        if (m_ambientLight == ambient)
            return;
        m_ambientLight = ambient;
        m_lightParamsDirty = true;
    }
    float ambientIntensity() const
    {
        return m_ambientIntensity;
    }
    void setAmbientIntensity(float intensity)
    {
        if (m_ambientIntensity == intensity)
            return;
        m_ambientIntensity = intensity;
        m_lightParamsDirty = true;
    }
    float smokeAmount() const
    {
        return m_smokeAmount;
    }
    void setSmokeAmount(float amount)
    {
        if (m_smokeAmount == amount)
            return;
        m_smokeAmount = amount;
        m_lightParamsDirty = true;
    }
    BeamModel beamModel() const
    {
        return m_beamModel;
    }
    void setBeamModel(BeamModel mode)
    {
        if (m_beamModel == mode)
            return;
        m_beamModel = mode;
        m_lightParamsDirty = true;
    }
    QVector3D hazePosition() const
    {
        return m_hazePosition;
    }
    void setHazePosition(const QVector3D &position)
    {
        if (m_hazePosition == position)
            return;
        m_hazePosition = position;
    }
    QVector3D hazeDirection() const
    {
        return m_hazeDirection;
    }
    void setHazeDirection(const QVector3D &direction)
    {
        if (m_hazeDirection == direction)
            return;
        m_hazeDirection = direction;
    }
    float hazeLength() const
    {
        return m_hazeLength;
    }
    void setHazeLength(float length)
    {
        if (m_hazeLength == length)
            return;
        m_hazeLength = length;
    }
    float hazeRadius() const
    {
        return m_hazeRadius;
    }
    void setHazeRadius(float radius)
    {
        if (m_hazeRadius == radius)
            return;
        m_hazeRadius = radius;
    }
    float hazeDensity() const
    {
        return m_hazeDensity;
    }
    void setHazeDensity(float density)
    {
        if (m_hazeDensity == density)
            return;
        m_hazeDensity = density;
    }
    bool hazeEnabled() const
    {
        return m_hazeEnabled;
    }
    void setHazeEnabled(bool enabled)
    {
        if (m_hazeEnabled == enabled)
            return;
        m_hazeEnabled = enabled;
    }
    float bloomIntensity() const
    {
        // Bloom feeds on the emissive buffer, which carries the wireframe
        // line color: disable it so lines stay flat.
        return m_wireframe ? 0.0f : m_bloomIntensity;
    }
    void setBloomIntensity(float intensity)
    {
        if (m_bloomIntensity == intensity)
            return;
        m_bloomIntensity = intensity;
        m_lightParamsDirty = true;
    }
    float bloomRadius() const
    {
        return m_bloomRadius;
    }
    void setBloomRadius(float radius)
    {
        if (m_bloomRadius == radius)
            return;
        m_bloomRadius = radius;
        m_lightParamsDirty = true;
    }
    bool volumetricEnabled() const
    {
        return m_volumetricEnabled;
    }
    void setVolumetricEnabled(bool enabled)
    {
        if (m_volumetricEnabled == enabled)
            return;
        m_volumetricEnabled = enabled;
        m_lightParamsDirty = true;
    }
    bool shadowsEnabled() const
    {
        return m_shadowsEnabled && !m_wireframe;
    }
    bool wireframe() const
    {
        return m_wireframe;
    }
    void setWireframe(bool enabled)
    {
        if (m_wireframe == enabled)
            return;
        m_wireframe = enabled;
        m_lightParamsDirty = true; // shadow flag in light UBOs
        m_cameraDirty = true;      // wireframe flag in G-buffer camera UBO
    }
    void setShadowsEnabled(bool enabled)
    {
        if (m_shadowsEnabled == enabled)
            return;
        m_shadowsEnabled = enabled;
        m_lightParamsDirty = true;
    }
    bool smokeNoiseEnabled() const
    {
        return m_smokeNoiseEnabled;
    }
    void setSmokeNoiseEnabled(bool enabled)
    {
        if (m_smokeNoiseEnabled == enabled)
            return;
        m_smokeNoiseEnabled = enabled;
        m_lightParamsDirty = true;
    }
    /** Smoke noise amount, 0..1: how uneven the smoke is */
    float smokeNoiseAmount() const
    {
        return m_smokeNoiseAmount;
    }
    void setSmokeNoiseAmount(float amount)
    {
        if (m_smokeNoiseAmount == amount)
            return;
        m_smokeNoiseAmount = amount;
        m_lightParamsDirty = true;
    }
    /** Smoke volume: an axis-aligned box where the smoke has full density,
     *  fading to zero over smokeVolumeFalloff() meters outside it.
     *  When disabled, the smoke fills the whole scene. */
    bool smokeVolumeEnabled() const
    {
        return m_smokeVolumeEnabled;
    }
    QVector3D smokeVolumeMin() const
    {
        return m_smokeVolumeMin;
    }
    QVector3D smokeVolumeMax() const
    {
        return m_smokeVolumeMax;
    }
    float smokeVolumeFalloff() const
    {
        return m_smokeVolumeFalloff;
    }
    void setSmokeVolume(bool enabled, const QVector3D &min, const QVector3D &max, float falloff)
    {
        if (m_smokeVolumeEnabled == enabled && m_smokeVolumeMin == min
                && m_smokeVolumeMax == max && m_smokeVolumeFalloff == falloff)
            return;
        m_smokeVolumeEnabled = enabled;
        m_smokeVolumeMin = min;
        m_smokeVolumeMax = max;
        m_smokeVolumeFalloff = falloff;
        m_lightParamsDirty = true;
    }
    /** Draw the outline of the smoke volume, to help adjusting it */
    bool smokeVolumeVisible() const
    {
        return m_smokeVolumeVisible && m_smokeVolumeEnabled;
    }
    void setSmokeVolumeVisible(bool visible)
    {
        m_smokeVolumeVisible = visible;
    }
    float timeSeconds() const
    {
        return m_timeSeconds;
    }
    void setTimeSeconds(float seconds)
    {
        if (m_timeSeconds == seconds)
            return;
        m_timeSeconds = seconds;
        m_timeDirty = true;
    }

    bool cameraDirty() const { return m_cameraDirty || m_camera.isDirty(); }
    void clearCameraDirty()
    {
        m_cameraDirty = false;
        m_camera.clearDirty();
    }
    bool timeDirty() const { return m_timeDirty; }
    void clearTimeDirty() { m_timeDirty = false; }
    bool lightParamsDirty() const { return m_lightParamsDirty; }
    void clearLightParamsDirty() { m_lightParamsDirty = false; }
    bool selectionDirty() const { return m_selectionDirty; }
    void markSelectionDirty() { m_selectionDirty = true; }
    void clearSelectionDirty() { m_selectionDirty = false; }
    void clearFrameDirty()
    {
        clearLightsDirty();
        clearLightParamsDirty();
        clearCameraDirty();
        clearTimeDirty();
        clearSelectionDirty();
    }

private:
    Camera m_camera;
    QVector<Mesh> m_meshes;
    QVector<Light> m_lights;
    QVector<EmissivePatch> m_emissivePatches;
    quint64 m_emissivePatchesRevision = 0;
    QVector3D m_ambientLight = QVector3D(0.0f, 0.0f, 0.0f);
    float m_ambientIntensity = 1.0f;
    float m_smokeAmount = 0.0f;
    BeamModel m_beamModel = BeamModel::SoftHaze;
    float m_bloomIntensity = 0.0f;
    float m_bloomRadius = 4.0f;
    float m_timeSeconds = 0.0f;
    bool m_volumetricEnabled = true;
    bool m_shadowsEnabled = true;
    bool m_wireframe = false;
    bool m_smokeNoiseEnabled = true;
    float m_smokeNoiseAmount = 0.5f;
    bool m_smokeVolumeEnabled = false;
    QVector3D m_smokeVolumeMin = QVector3D(0.0f, 0.0f, 0.0f);
    QVector3D m_smokeVolumeMax = QVector3D(0.0f, 0.0f, 0.0f);
    float m_smokeVolumeFalloff = 0.5f;
    bool m_smokeVolumeVisible = false;
    QVector3D m_hazePosition = QVector3D(0.0f, 0.0f, 0.0f);
    QVector3D m_hazeDirection = QVector3D(0.0f, 1.0f, 0.0f);
    float m_hazeLength = 3.0f;
    float m_hazeRadius = 1.0f;
    float m_hazeDensity = 0.0f;
    bool m_hazeEnabled = false;
    bool m_lightsDirty = true;
    bool m_lightParamsDirty = true;
    bool m_cameraDirty = true;
    bool m_timeDirty = true;
    bool m_selectionDirty = true;
};
