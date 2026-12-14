#pragma once

#include <QMatrix4x4>
#include <QtMath>

// Accumulate the four side-plane constraints in camera coordinates. Keeping
// each object's corners avoids fitting the empty corners of a scene-wide box.
class CameraFit
{
public:
    // The enclosing sphere gives the same zoom limit from every orbit angle.
    static float maximumDistance(QVector3D size, float aspect, float verticalFov)
    {
        float radius = size.length() / 2;
        float slope = 0.9f * qTan(qDegreesToRadians(verticalFov / 2)) * qMin(aspect, 1.0f);
        return qMax(radius + 1.01f, float(radius / qSin(qAtan(slope))));
    }

    CameraFit(QVector3D center, QVector3D back, QVector3D up, float aspect, float verticalFov)
        : m_center(center)
        , m_back(back.normalized())
        , m_right(QVector3D::crossProduct(up, m_back).normalized())
        , m_up(QVector3D::crossProduct(m_back, m_right))
        , m_ySlope(0.9f * qTan(qDegreesToRadians(verticalFov / 2)))
        , m_xSlope(m_ySlope * aspect)
    {
    }

    void addBox(QVector3D center, QVector3D size, const QMatrix4x4 &transform = QMatrix4x4())
    {
        for (int i = 0; i < 8; ++i)
        {
            QVector3D signs(i & 1 ? 1 : -1, i & 2 ? 1 : -1, i & 4 ? 1 : -1);
            QVector3D p = transform.map(center + signs * size / 2) - m_center;
            float x = QVector3D::dotProduct(p, m_right);
            float y = QVector3D::dotProduct(p, m_up);
            float z = QVector3D::dotProduct(p, m_back);
            // Keep the stage centered even when the scene extends beyond it.
            float extent = qMax(qAbs(x) / m_xSlope, qAbs(y) / m_ySlope);
            m_distance = qMax(m_distance, z + qMax(1.01f, extent));
        }
    }

    float distance() const { return m_distance; }

private:
    QVector3D m_center, m_back, m_right, m_up;
    float m_ySlope, m_xSlope;
    float m_distance = 1.0f;
};
