/*
  Q Light Controller Plus - Unit tests
  rgbmatrix_test.cpp

  Copyright (C) Heikki Junnila
                Massimo Callegari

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

#include <QtTest>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

#define protected public
#define private public
#include "rgbscriptscache.h"
#include "rgbmatrix_test.h"
#include "qlcfixturemode.h"
#include "qlcfixturedef.h"
#include "fixturegroup.h"
#include "mastertimer.h"
#include "rgbmatrix.h"
#include "rgbtext.h"
#include "fixture.h"
#include "qlcfile.h"
#include "doc.h"
#undef private
#undef protected

#include "../common/resource_paths.h"

void RGBMatrix_Test::initTestCase()
{
    m_doc = new Doc(this);

    QDir fxiDir(INTERNAL_FIXTUREDIR);
    fxiDir.setFilter(QDir::Files);
    fxiDir.setNameFilters(QStringList() << QString("*%1").arg(KExtFixture));
    QVERIFY(m_doc->fixtureDefCache()->loadMap(fxiDir) == true);

    QLCFixtureDef* def = m_doc->fixtureDefCache()->fixtureDef("Stairville", "LED PAR56");
    QVERIFY(def != NULL);
    QLCFixtureMode* mode = def->modes().first();
    QVERIFY(mode != NULL);

    FixtureGroup* grp = new FixtureGroup(m_doc);
    grp->setName("Test Group");
    grp->setSize(QSize(5, 5));
    m_doc->addFixtureGroup(grp);

    for (int i = 0; i < 25; i++)
    {
        Fixture* fxi = new Fixture(m_doc);
        fxi->setFixtureDefinition(def, mode);
        fxi->setAddress(i * fxi->channels());
        m_doc->addFixture(fxi);

        grp->assignFixture(fxi->id());
    }

    QVERIFY(m_doc->rgbScriptsCache()->load(QDir(INTERNAL_SCRIPTDIR)));
    QVERIFY(m_doc->rgbScriptsCache()->names().size() != 0);
}

void RGBMatrix_Test::cleanupTestCase()
{
    delete m_doc;
}

void RGBMatrix_Test::initial()
{
    RGBMatrix mtx(m_doc);
    QCOMPARE(mtx.type(), Function::RGBMatrixType);
    QCOMPARE(mtx.fixtureGroup(), FixtureGroup::invalidId());
    QCOMPARE(mtx.getColor(0), QColor(Qt::red));
    QCOMPARE(mtx.getColor(1), QColor());
    QCOMPARE(mtx.m_fadersMap.count(), 0);
    QCOMPARE(mtx.m_stepHandler->currentStepIndex(), 0);
    QCOMPARE(mtx.name(), tr("New RGB Matrix"));
    QCOMPARE(mtx.duration(), uint(500));
    QCOMPARE(mtx.totalDuration(), uint(0));
    QVERIFY(mtx.algorithm() != NULL);
    QCOMPARE(mtx.algorithm()->name(), QString("Stripes"));
    QCOMPARE(mtx.components().size(), 0);
}

void RGBMatrix_Test::group()
{
    RGBMatrix mtx(m_doc);
    mtx.setFixtureGroup(0);
    QCOMPARE(mtx.fixtureGroup(), uint(0));

    mtx.setFixtureGroup(15);
    QCOMPARE(mtx.fixtureGroup(), uint(15));

    mtx.setFixtureGroup(FixtureGroup::invalidId());
    QCOMPARE(mtx.fixtureGroup(), FixtureGroup::invalidId());
}

void RGBMatrix_Test::totalDurationWithoutSteps()
{
    RGBMatrix mtx(m_doc);
    mtx.setFixtureGroup(m_doc->fixtureGroups().first()->id());

    RGBText *text = new RGBText(m_doc);
    text->setText(QString());
    text->setAnimationStyle(RGBText::StaticLetters);
    mtx.setAlgorithm(text);
    QCOMPARE(text->rgbMapStepCount(QSize(5, 5)), 0);

    // must not divide by zero
    mtx.setTotalDuration(1000);
    QCOMPARE(mtx.duration(), uint(1000));
    QCOMPARE(mtx.totalDuration(), quint32(0));
}

void RGBMatrix_Test::color()
{
    RGBMatrix mtx(m_doc);
    mtx.setColor(0, Qt::blue);
    QCOMPARE(mtx.getColor(0), QColor(Qt::blue));

    mtx.setColor(0, QColor());
    QCOMPARE(mtx.getColor(0), QColor());

    mtx.setColor(1, Qt::green);
    QCOMPARE(mtx.getColor(1), QColor(Qt::green));

    mtx.setColor(1, QColor());
    QCOMPARE(mtx.getColor(1), QColor());
}

void RGBMatrix_Test::copy()
{
    RGBMatrix mtx(m_doc);
    mtx.setColor(0, Qt::magenta);
    mtx.setColor(1, Qt::yellow);
    mtx.setFixtureGroup(0);
    mtx.setAlgorithm(RGBAlgorithm::algorithm(m_doc, "Stripes"));
    QVERIFY(mtx.algorithm() != NULL);

    RGBMatrix* copyMtx = qobject_cast<RGBMatrix*> (mtx.createCopy(m_doc));
    QVERIFY(copyMtx != NULL);
    QCOMPARE(copyMtx->getColor(0), QColor(Qt::magenta));
    QCOMPARE(copyMtx->getColor(1), QColor(Qt::yellow));
    QCOMPARE(copyMtx->fixtureGroup(), uint(0));
    QVERIFY(copyMtx->algorithm() != NULL);
    QVERIFY(copyMtx->algorithm() != mtx.algorithm()); // Different object pointer!
    QCOMPARE(copyMtx->algorithm()->name(), QString("Stripes"));
}

void RGBMatrix_Test::previewMaps()
{
    RGBMatrix mtx(m_doc);
    RGBMatrixStep handler;
    QVERIFY(mtx.algorithm() != NULL);
    QCOMPARE(mtx.algorithm()->name(), QString("Stripes"));

    int steps = mtx.stepsCount();
    QCOMPARE(steps, 0);

    mtx.previewMap(0, &handler);
    QCOMPARE(handler.m_map.size(), 0); // No fixture group

    mtx.setFixtureGroup(0);
    steps = mtx.stepsCount();
    QCOMPARE(steps, 5);
    QCOMPARE(mtx.components().size(), 25);
    QCOMPARE(mtx.totalDuration(), uint(2500));

    mtx.setTotalDuration(8000);
    QCOMPARE(mtx.totalDuration(), uint(8000));

    mtx.previewMap(0, &handler);
    QCOMPARE(handler.m_map.size(), 5);

    for (int z = 0; z < steps; z++)
    {
        mtx.previewMap(z, &handler);
        for (int y = 0; y < 5; y++)
        {
            for (int x = 0; x < 5; x++)
            {
                if (x == z)
                    QCOMPARE(handler.m_map[y][x], QColor(Qt::black).rgb());
                else
                    QCOMPARE(handler.m_map[y][x], uint(0));
            }
        }
    }
}

void RGBMatrix_Test::property()
{
    RGBMatrix mtx(m_doc);
    QVERIFY(mtx.algorithm() != NULL);
    QCOMPARE(mtx.algorithm()->name(), QString("Stripes"));

    // check on invalid property
    QCOMPARE(mtx.property("foo"), QString());

    // check a valid property
    QCOMPARE(mtx.property("orientation"), QString("Horizontal"));

    mtx.setProperty("orientation", "Vertical");

    QCOMPARE(mtx.property("orientation"), QString("Vertical"));
}

void RGBMatrix_Test::loadSave()
{
    RGBMatrix* mtx = new RGBMatrix(m_doc);
    mtx->setColor(0, Qt::magenta);
    mtx->setColor(1, Qt::blue);
    mtx->setColor(2, Qt::green);
    mtx->setColor(3, Qt::red);
    mtx->setColor(4, Qt::yellow);
    mtx->setControlMode(RGBMatrix::ControlModeRgb);
    mtx->setFixtureGroup(42);
    mtx->setAlgorithm(RGBAlgorithm::algorithm(m_doc, "Stripes"));
    QVERIFY(mtx->algorithm() != NULL);
    QCOMPARE(mtx->algorithm()->name(), QString("Stripes"));

    mtx->setName("Xyzzy");
    mtx->setDirection(Function::Backward);
    mtx->setRunOrder(Function::PingPong);
    mtx->setDuration(1200);
    mtx->setFadeInSpeed(10);
    mtx->setFadeOutSpeed(20);
    m_doc->addFunction(mtx);

    QBuffer buffer;
    buffer.open(QIODevice::WriteOnly | QIODevice::Text);
    QXmlStreamWriter xmlWriter(&buffer);

    QVERIFY(mtx->saveXML(&xmlWriter) == true);

    xmlWriter.setDevice(NULL);
    buffer.close();

    buffer.open(QIODevice::ReadOnly | QIODevice::Text);
    QXmlStreamReader xmlReader(&buffer);
    xmlReader.readNextStartElement();

    QCOMPARE(xmlReader.name().toString(), QString("Function"));
    QCOMPARE(xmlReader.attributes().value("Type").toString(), QString("RGBMatrix"));
    QCOMPARE(xmlReader.attributes().value("ID").toString(), QString::number(mtx->id()));
    QCOMPARE(xmlReader.attributes().value("Name").toString(), QString("Xyzzy"));

    int speed = 0, dir = 0, run = 0, algo = 0, grp = 0, color1 = 0, color2 = 0, color3 = 0, color4 = 0, color5 = 0, colormode = 0;

    while (xmlReader.readNextStartElement())
    {
        if (xmlReader.name().toString() == "Speed")
        {
            QCOMPARE(xmlReader.attributes().value("FadeIn").toString(), QString("10"));
            QCOMPARE(xmlReader.attributes().value("FadeOut").toString(), QString("20"));
            QCOMPARE(xmlReader.attributes().value("Duration").toString(), QString("1200"));
            speed++;
            xmlReader.skipCurrentElement();
        }
        else if (xmlReader.name().toString() == "Direction")
        {
            QCOMPARE(xmlReader.readElementText(), QString("Backward"));
            dir++;
        }
        else if (xmlReader.name().toString() == "RunOrder")
        {
            QCOMPARE(xmlReader.readElementText(), QString("PingPong"));
            run++;
        }
        else if (xmlReader.name().toString() == "Algorithm")
        {
            // RGBAlgorithms take care of Algorithm tag's contents
            algo++;
            xmlReader.skipCurrentElement();
        }
        else if (xmlReader.name().toString() == "Color")
        {
            bool ok = false;
            int colorNum = xmlReader.attributes().value("Index").toInt(&ok);
            QVERIFY(ok);

            switch (colorNum)
            {
                case 0:
                    QCOMPARE(xmlReader.readElementText().toUInt(), QColor(Qt::magenta).rgb());
                    color1++;
                break;
                case 1:
                    QCOMPARE(xmlReader.readElementText().toUInt(), QColor(Qt::blue).rgb());
                    color2++;
                break;
                case 2:
                    QCOMPARE(xmlReader.readElementText().toUInt(), QColor(Qt::green).rgb());
                    color3++;
                break;
                case 3:
                    QCOMPARE(xmlReader.readElementText().toUInt(), QColor(Qt::red).rgb());
                    color4++;
                break;
                case 4:
                    QCOMPARE(xmlReader.readElementText().toUInt(), QColor(Qt::yellow).rgb());
                    color5++;
                break;
                default:
                    // The color number can be between 1 and MAXINT, but here we expect only 5.
                    QVERIFY(colorNum > 0 && colorNum <= 5);
                break;
            }
        }
        else if (xmlReader.name().toString() == "FixtureGroup")
        {
            QCOMPARE(xmlReader.readElementText(), QString("42"));
            grp++;
        }
        else if (xmlReader.name().toString() == "ControlMode")
        {
            QCOMPARE(xmlReader.readElementText(), QString("RGB"));
            colormode++;
        }
        else
        {
            QFAIL(QString("Unexpected tag: %1").arg(xmlReader.name().toString()).toUtf8().constData());
        }
    }

    QCOMPARE(speed, 1);
    QCOMPARE(dir, 1);
    QCOMPARE(run, 1);
    QCOMPARE(algo, 1);
    QCOMPARE(color1, 1);
    QCOMPARE(color2, 1);
    QCOMPARE(color3, 1);
    QCOMPARE(color4, 1);
    QCOMPARE(color5, 1);
    QCOMPARE(grp, 1);
    QCOMPARE(colormode, 1);

    xmlReader.setDevice(NULL);
    buffer.seek(0);
    xmlReader.setDevice(&buffer);
    xmlReader.readNextStartElement();

    RGBMatrix mtx2(m_doc);
    QVERIFY(mtx2.loadXML(xmlReader) == true);
    QCOMPARE(mtx2.direction(), Function::Backward);
    QCOMPARE(mtx2.runOrder(), Function::PingPong);
    QCOMPARE(mtx2.getColor(0), QColor(Qt::magenta));
    QCOMPARE(mtx2.getColor(1), QColor(Qt::blue));
    QCOMPARE(mtx2.controlMode(), RGBMatrix::ControlModeRgb);
    QCOMPARE(mtx2.fixtureGroup(), uint(42));
    QVERIFY(mtx2.algorithm() != NULL);
    QCOMPARE(mtx2.algorithm()->name(), mtx->algorithm()->name());
    QCOMPARE(mtx2.duration(), uint(1200));
    QCOMPARE(mtx2.fadeInSpeed(), uint(10));
    QCOMPARE(mtx2.fadeOutSpeed(), uint(20));

    buffer.close();
    buffer.setData(QByteArray());

    buffer.open(QIODevice::WriteOnly | QIODevice::Text);
    xmlWriter.setDevice(&buffer);

    // Put some extra garbage in
    xmlWriter.writeStartElement("Foo");
    xmlWriter.writeEndElement();

    buffer.close();
    buffer.open(QIODevice::ReadOnly | QIODevice::Text);

    xmlReader.setDevice(&buffer);
    xmlReader.readNextStartElement();

    QVERIFY(mtx2.loadXML(xmlReader) == false); // Not a function node

    xmlReader.setDevice(NULL);
    buffer.close();
    buffer.setData(QByteArray());

    buffer.open(QIODevice::WriteOnly | QIODevice::Text);
    xmlWriter.setDevice(&buffer);

    // Put some extra garbage in
    xmlWriter.writeStartElement("Function");
    xmlWriter.writeAttribute("Type", "Scene");
    xmlWriter.writeEndElement();

    buffer.close();
    buffer.open(QIODevice::ReadOnly | QIODevice::Text);

    xmlReader.setDevice(&buffer);
    xmlReader.readNextStartElement();
    QVERIFY(mtx2.loadXML(xmlReader) == false); // Not an RGBMatrix node

}

void RGBMatrix_Test::groupRemovedWhileRunning()
{
    FixtureGroup *grp = new FixtureGroup(m_doc);
    grp->setSize(QSize(1, 1));
    m_doc->addFixtureGroup(grp);
    grp->assignFixture(m_doc->fixtures().first()->id());

    RGBMatrix *mtx = new RGBMatrix(m_doc);
    mtx->setFixtureGroup(grp->id());
    m_doc->addFunction(mtx);

    MasterTimer *timer = m_doc->masterTimer();
    mtx->start(timer, FunctionParent::master());
    timer->timerTick();
    timer->timerTick();
    QVERIFY(mtx->isRunning() == true);
    QVERIFY(mtx->m_group == grp);

    // the matrix must drop the pointer to the deleted group and stop
    QVERIFY(m_doc->deleteFixtureGroup(grp->id()));
    QVERIFY(mtx->m_group == NULL);

    timer->timerTick();
    timer->timerTick();
    QVERIFY(mtx->stopped() == true);
    QVERIFY(mtx->isRunning() == false);

    m_doc->deleteFunction(mtx->id());
}

/****************************************************************************
 * Beats tempo
 *
 * A beat lasts 50 ticks, so the matrix beat timeline (1000 = 1 beat)
 * advances by 20 every tick, whatever the tick duration is.
 * The test group is 5x5 and the Stripes algorithm has 5 steps.
 ****************************************************************************/

#define BEAT_TICKS 50
#define BEATS_STEPS 5

static void setupBeatsTimer(MasterTimer &timer)
{
    timer.m_beatTimeDuration = MasterTimer::tick() * BEAT_TICKS;
    timer.m_beatRequested = false;
}

static void setupBeatsMatrix(RGBMatrix &mtx, MasterTimer &timer, uint duration)
{
    mtx.setFixtureGroup(0);
    mtx.setDirection(Function::Forward);
    mtx.setRunOrder(Function::Loop);
    mtx.setTempoType(Function::Beats);
    mtx.setDuration(duration);
    mtx.preRun(&timer);
}

/* Return the list of ticks, from $first to $last included, every $period ticks */
static QList<int> beatTicks(int first, int last, int period = BEAT_TICKS)
{
    QList<int> ticks;
    for (int i = first; i <= last; i += period)
        ticks << i;
    return ticks;
}

/* Write $mtx for $ticks times, firing a beat on the writes listed in $beats.
 * Return the index of the current step after each write. If $unwritten is
 * given, count the writes after which the written map isn't the map of the
 * current step (the map of a new step is written by the following write) */
static QVector<int> runBeats(RGBMatrix &mtx, MasterTimer &timer, int ticks,
                             const QList<int> &beats, int *unwritten = NULL)
{
    QVector<int> steps;
    for (int i = 0; i < ticks; i++)
    {
        int stepBefore = mtx.m_stepHandler->currentStepIndex();
        timer.m_beatRequested = beats.contains(i);
        mtx.write(&timer, QList<Universe*>());
        int step = mtx.m_stepHandler->currentStepIndex();
        steps.append(step);

        if (unwritten != NULL && i > 0 && step == stepBefore)
        {
            RGBMap expected;
            mtx.m_runAlgorithm->rgbMap(mtx.m_group->size(), mtx.m_stepHandler->stepColor().rgb(),
                                       step, expected);
            if (mtx.m_stepHandler->m_map != expected)
                (*unwritten)++;
        }
    }
    timer.m_beatRequested = false;
    return steps;
}

/* Build the expected step index for each tick: step 0 from tick 0,
 * then the next step (looping) at each tick of $changes */
static QVector<int> expectedSteps(int ticks, const QList<int> &changes)
{
    QVector<int> steps(ticks, 0);
    for (int c = 0; c < changes.count(); c++)
    {
        for (int i = changes.at(c); i < ticks; i++)
            steps[i] = (c + 1) % BEATS_STEPS;
    }
    return steps;
}

/* Return a description of the first tick where the steps differ, or an empty string */
static QString stepsMismatch(const QVector<int> &actual, const QVector<int> &expected)
{
    for (int i = 0; i < expected.count(); i++)
    {
        if (i >= actual.count() || actual.at(i) != expected.at(i))
            return QString("tick %1: step %2, expected %3").arg(i)
                .arg(i < actual.count() ? actual.at(i) : -1).arg(expected.at(i));
    }
    return QString();
}

void RGBMatrix_Test::writeBeatsWhole()
{
    MasterTimer timer(m_doc);
    setupBeatsTimer(timer);
    RGBMatrix mtx(m_doc);
    setupBeatsMatrix(mtx, timer, 1000);

    // steps change only on beats. With no beats after tick 150,
    // the step started on that beat holds
    QVector<int> steps = runBeats(mtx, timer, 230, beatTicks(0, 150));

    QCOMPARE(stepsMismatch(steps, expectedSteps(230, QList<int>() << 50 << 100 << 150)), QString());
    mtx.postRun(&timer, QList<Universe*>());
}

void RGBMatrix_Test::writeBeatsTwoAndQuarter()
{
    MasterTimer timer(m_doc);
    setupBeatsTimer(timer);
    RGBMatrix mtx(m_doc);
    setupBeatsMatrix(mtx, timer, 2250);

    // steps change at 2250, 4500, 6750 (a quarter, half and three quarters
    // of a beat after beats 2, 4 and 6) and on beat 9, and every step map is written
    int unwritten = 0;
    QVector<int> steps = runBeats(mtx, timer, 470, beatTicks(0, 450), &unwritten);

    QCOMPARE(stepsMismatch(steps, expectedSteps(470, QList<int>() << 113 << 225 << 338 << 450)), QString());
    QCOMPARE(unwritten, 0);
    mtx.postRun(&timer, QList<Universe*>());
}

void RGBMatrix_Test::writeBeatsQuarter()
{
    MasterTimer timer(m_doc);
    setupBeatsTimer(timer);
    RGBMatrix mtx(m_doc);
    setupBeatsMatrix(mtx, timer, 250);

    // 4 steps per beat: at 250, 500 and 750 (ticks 13, 25 and 38)
    // and on the beat, and every step map is written
    int unwritten = 0;
    QVector<int> steps = runBeats(mtx, timer, 200, beatTicks(0, 150), &unwritten);

    QList<int> changes;
    for (int beat = 0; beat <= 150; beat += BEAT_TICKS)
    {
        if (beat > 0)
            changes << beat;
        changes << beat + 13 << beat + 25 << beat + 38;
    }

    QCOMPARE(stepsMismatch(steps, expectedSteps(200, changes)), QString());
    QCOMPARE(unwritten, 0);
    mtx.postRun(&timer, QList<Universe*>());
}

void RGBMatrix_Test::writeBeatsLateBeat()
{
    MasterTimer timer(m_doc);
    setupBeatsTimer(timer);
    RGBMatrix mtx(m_doc);
    setupBeatsMatrix(mtx, timer, 1000);

    // the second and third beats are 5 ticks late: the steps wait for them,
    // without an extra step on time before the beat
    QVector<int> steps = runBeats(mtx, timer, 120, QList<int>() << 0 << 55 << 105);

    QCOMPARE(stepsMismatch(steps, expectedSteps(120, QList<int>() << 55 << 105)), QString());
    mtx.postRun(&timer, QList<Universe*>());
}

void RGBMatrix_Test::writeBeatsEarlyBeat()
{
    MasterTimer timer(m_doc);
    setupBeatsTimer(timer);
    RGBMatrix mtx(m_doc);
    setupBeatsMatrix(mtx, timer, 250);

    // the second beat is 5 ticks early: the last step of the beat
    // is cut short (but not skipped), and the next one starts on the beat
    int unwritten = 0;
    QVector<int> steps = runBeats(mtx, timer, 110, QList<int>() << 0 << 45 << 95, &unwritten);

    QCOMPARE(stepsMismatch(steps, expectedSteps(110, QList<int>()
        << 13 << 25 << 38 << 45 << 58 << 70 << 83 << 95 << 108)), QString());
    QCOMPARE(steps.at(44), 3);
    QCOMPARE(unwritten, 0);
    mtx.postRun(&timer, QList<Universe*>());
}

void RGBMatrix_Test::writeBeatsStartLateInBeat()
{
    MasterTimer timer(m_doc);
    setupBeatsTimer(timer);
    RGBMatrix mtx(m_doc);
    setupBeatsMatrix(mtx, timer, 250);

    // start 30 ticks after a beat (position 600): the first step lasts until
    // the next beat plus its own duration, then the steps follow the beat grid
    mtx.m_beatClockStarted = true;
    mtx.m_msSinceBeat = MasterTimer::tick() * 29;

    QVector<int> steps = runBeats(mtx, timer, 110, QList<int>() << 20 << 70);

    QCOMPARE(stepsMismatch(steps, expectedSteps(110, QList<int>()
        << 33 << 45 << 58 << 70 << 83 << 95 << 108)), QString());
    mtx.postRun(&timer, QList<Universe*>());
}

QTEST_MAIN(RGBMatrix_Test)
