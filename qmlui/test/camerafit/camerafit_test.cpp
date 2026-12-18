#include <QtTest>
#include "camerafit.h"

class CameraFitTest : public QObject
{
    Q_OBJECT
private slots:
    void framing()
    {
        for (float aspect : {0.5f, 1.0f, 2.0f})
        {
            CameraFit fit({}, {0, 0, 1}, {0, 1, 0}, aspect, 90);
            fit.addBox({0, 0, 0}, {18, 18, 2});
            const float limit = CameraFit::maximumDistance({18, 18, 2}, aspect, 90);
            QVERIFY(limit >= fit.distance());
            QCOMPARE(fit.distance(), 1 + 10 / qMin(aspect, 1.0f));
            QMatrix4x4 transform;
            transform.translate(90, 0, 0);
            transform.scale(2, 1, 1);
            fit.addBox({}, {9, 18, 2}, transform);
            QVERIFY(fit.distance() > limit);
            QCOMPARE(fit.distance(), 1 + 110 / aspect);
        }
    }
};
QTEST_APPLESS_MAIN(CameraFitTest)
#include "camerafit_test.moc"
