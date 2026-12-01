/*
  Q Light Controller Plus - Unit test
  show_test.cpp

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

#include <QtTest>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

#include "show_test.h"
#include "collection.h"
#include "scene.h"
#include "show.h"

void Show_Test::initTestCase()
{
    m_doc = new Doc(this);
}

void Show_Test::cleanupTestCase()
{
    delete m_doc;
}

void Show_Test::defaults()
{
    Show s(m_doc);

    // check defaults
    QCOMPARE(s.type(), Function::ShowType);
    QCOMPARE(s.id(), Function::invalidId());
    QCOMPARE(s.name(), "New Show");
    QCOMPARE(s.attributes().count(), 0);
}

void Show_Test::copy()
{
    Show show(m_doc);
    show.setID(123);
    show.setTimeDivision(Show::BPM_3_4, 123);

    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);

    Track *t = new Track(123, &show);
    t->setSceneID(456);
    t->setName("Original track");

    ShowFunction *sf = new ShowFunction(show.getLatestShowFunctionId());
    sf->setFunctionID(scene->id());
    sf->setStartTime(1000);
    sf->setDuration(2000);
    sf->setLocked(true);

    t->addShowFunction(sf);
    show.addTrack(t);

    QVERIFY(show.showFunction(666) == NULL);
    QVERIFY(show.showFunction(0) == sf);

    Show showCopy(m_doc);
    showCopy.copyFrom(&show);

    QVERIFY(show.timeDivisionType() == Show::BPM_3_4);
    QVERIFY(show.timeDivisionBPM() == 123);
    QVERIFY(show.totalDuration() == 3000);

    QVERIFY(showCopy.getTracksCount() == show.getTracksCount());

    Track *copyTrack = showCopy.tracks().first();

    QVERIFY(copyTrack->getSceneID() == 456);
    QVERIFY(copyTrack->name() == "Original track");
    QVERIFY(copyTrack->showFunctions().count() == 1);

    ShowFunction *copySF = copyTrack->showFunctions().first();
    QVERIFY(copySF->functionID() != scene->id());
    QVERIFY(copySF->startTime() == 1000);
    QVERIFY(copySF->duration() == 2000);
    QVERIFY(copySF->isLocked() == true);

    QVERIFY(show.contains(123) == true);
    QVERIFY(show.contains(124) == false);
    QVERIFY(show.contains(0) == true);

    QVERIFY(show.components().count() == 1);
}

void Show_Test::timeDivision()
{
    Show s(m_doc);
    QCOMPARE(s.timeDivisionType(), Show::Time);
    QCOMPARE(s.timeDivisionBPM(), 120);

    s.setTimeDivision(Show::BPM_4_4, 111);
    QCOMPARE(s.timeDivisionType(), Show::BPM_4_4);
    QCOMPARE(s.timeDivisionBPM(), 111);

    QCOMPARE(s.beatsDivision(), 4);
    s.setTimeDivisionType(Show::BPM_2_4);
    QCOMPARE(s.beatsDivision(), 2);
    s.setTimeDivisionType(Show::BPM_3_4);
    QCOMPARE(s.beatsDivision(), 3);
    s.setTimeDivisionType(Show::Time);
    QCOMPARE(s.beatsDivision(), 0);

    QCOMPARE(s.stringToTempo("Time"), Show::Time);
    QCOMPARE(s.stringToTempo("BPM_4_4"), Show::BPM_4_4);
    QCOMPARE(s.stringToTempo("BPM_3_4"), Show::BPM_3_4);
    QCOMPARE(s.stringToTempo("BPM_2_4"), Show::BPM_2_4);

    QCOMPARE(s.tempoToString(Show::Time), "Time");
    QCOMPARE(s.tempoToString(Show::BPM_4_4), "BPM_4_4");
    QCOMPARE(s.tempoToString(Show::BPM_3_4), "BPM_3_4");
    QCOMPARE(s.tempoToString(Show::BPM_2_4), "BPM_2_4");
}

void Show_Test::tracks()
{
    Show s(m_doc);
    s.setID(123);

    QCOMPARE(s.tracks().count(), 0);

    Track *t = new Track(123, &s);
    t->setName("First track");

    Track *t2 = new Track(321, &s);
    t2->setName("Second track");

    QVERIFY(s.addTrack(t) == true);
    QCOMPARE(s.getTracksCount(), 1);
    QCOMPARE(s.tracks().count(), 1);

    QVERIFY(s.track(456) == NULL);
    QVERIFY(s.getTrackFromSceneID(456) == NULL);

    QVERIFY(s.track(0) == t);
    QVERIFY(s.getTrackFromSceneID(123) == t);

    // check sutomatic ID assignment
    QVERIFY(t->id() == 0);
    QVERIFY(t->showId() == 123);

    // check automatic attribute registration
    QCOMPARE(s.attributes().count(), 1);
    QVERIFY(s.attributes().at(0).m_name == "First track-0");

    // add a second track and move it up
    QVERIFY(s.addTrack(t2) == true);
    QCOMPARE(s.getTracksCount(), 2);

    s.moveTrack(t2, -1);
    QVERIFY(s.tracks().at(0)->name() == "Second track");
    QVERIFY(s.tracks().at(1)->name() == "First track");

    // no change
    s.moveTrack(t2, -1);
    QVERIFY(s.tracks().at(0)->name() == "Second track");
    QVERIFY(s.tracks().at(1)->name() == "First track");

    // move back as original
    s.moveTrack(t, -1);
    QVERIFY(s.tracks().at(0)->name() == "First track");
    QVERIFY(s.tracks().at(1)->name() == "Second track");

    // check invalid track removal
    QVERIFY(s.removeTrack(456) == false);
    QCOMPARE(s.tracks().count(), 2);

    // check valid track removal
    QVERIFY(s.removeTrack(0) == true);
    QCOMPARE(s.tracks().count(), 1);
    QCOMPARE(s.attributes().count(), 1);

    QVERIFY(s.removeTrack(1) == true);
    QCOMPARE(s.tracks().count(), 0);
    QCOMPARE(s.attributes().count(), 0);
}

void Show_Test::duration()
{
    Show show(m_doc);
    show.setID(123);

    Scene *scene = new Scene(m_doc);
    m_doc->addFunction(scene);

    Track *t = new Track(123, &show);
    ShowFunction *sf = new ShowFunction(show.getLatestShowFunctionId());
    sf->setFunctionID(scene->id());
    sf->setStartTime(1000);
    sf->setDuration(2000);

    t->addShowFunction(sf);
    show.addTrack(t);

    QVERIFY(show.totalDuration() == 3000);

}

void Show_Test::load()
{
    QBuffer buffer;
    buffer.open(QIODevice::WriteOnly | QIODevice::Text);
    QXmlStreamWriter xmlWriter(&buffer);

    xmlWriter.writeStartElement("Function");
    xmlWriter.writeAttribute("Type", "Show");

    xmlWriter.writeStartElement("TimeDivision");
    xmlWriter.writeAttribute("Type", "BPM_2_4");
    xmlWriter.writeAttribute("BPM", "222");
    xmlWriter.writeEndElement();

    xmlWriter.writeStartElement("Track");
    xmlWriter.writeAttribute("ID", "0");
    xmlWriter.writeAttribute("SceneID", "111");
    xmlWriter.writeAttribute("Name", "Read track 1");
    xmlWriter.writeAttribute("isMute", "0");
    xmlWriter.writeEndElement();

    xmlWriter.writeStartElement("Track");
    xmlWriter.writeAttribute("ID", "1");
    xmlWriter.writeAttribute("SceneID", "222");
    xmlWriter.writeAttribute("Name", "Read track 2");
    xmlWriter.writeAttribute("isMute", "1");
    xmlWriter.writeEndElement();

    xmlWriter.writeEndElement();

    xmlWriter.writeEndDocument();
    xmlWriter.setDevice(NULL);
    buffer.close();

    buffer.open(QIODevice::ReadOnly | QIODevice::Text);
    QXmlStreamReader xmlReader(&buffer);
    xmlReader.readNextStartElement();

    Show s(m_doc);
    QVERIFY(s.loadXML(xmlReader) == true);

    QCOMPARE(s.timeDivisionType(), Show::BPM_2_4);
    QCOMPARE(s.timeDivisionBPM(), 222);

    QCOMPARE(s.getTracksCount(), 2);

    Track *t, *t2;
    t = s.track(111);
    QVERIFY(t == NULL);

    t = s.track(0);
    t2 = s.track(1);

    QCOMPARE(t->name(), "Read track 1");
    QVERIFY(t->getSceneID() == 111);
    QCOMPARE(t->isMute(), false);

    QCOMPARE(t2->name(), "Read track 2");
    QVERIFY(t2->getSceneID() == 222);
    QCOMPARE(t2->isMute(), true);
}

void Show_Test::loadSelfReference()
{
    Doc doc(this);

    Scene *scene = new Scene(&doc);
    QVERIFY(doc.addFunction(scene, 1) == true);

    QBuffer buffer;
    buffer.open(QIODevice::WriteOnly | QIODevice::Text);
    QXmlStreamWriter xmlWriter(&buffer);

    // Show 0 containing a ShowFunction referencing Show 0 itself
    xmlWriter.writeStartElement("Function");
    xmlWriter.writeAttribute("ID", "0");
    xmlWriter.writeAttribute("Type", "Show");
    xmlWriter.writeAttribute("Name", "Self referencing Show");

    xmlWriter.writeStartElement("Track");
    xmlWriter.writeAttribute("ID", "0");
    xmlWriter.writeAttribute("Name", "Track 1");
    xmlWriter.writeAttribute("isMute", "0");

    xmlWriter.writeStartElement("ShowFunction");
    xmlWriter.writeAttribute("ID", "0");
    xmlWriter.writeAttribute("StartTime", "1000");
    xmlWriter.writeAttribute("Duration", "500");
    xmlWriter.writeEndElement();

    xmlWriter.writeStartElement("ShowFunction");
    xmlWriter.writeAttribute("ID", "1");
    xmlWriter.writeAttribute("StartTime", "2000");
    xmlWriter.writeAttribute("Duration", "500");
    xmlWriter.writeEndElement();

    xmlWriter.writeEndElement(); // Track
    xmlWriter.writeEndElement(); // Function

    xmlWriter.writeEndDocument();
    xmlWriter.setDevice(NULL);
    buffer.close();

    buffer.open(QIODevice::ReadOnly | QIODevice::Text);
    QXmlStreamReader xmlReader(&buffer);
    xmlReader.readNextStartElement();

    QVERIFY(Function::loader(xmlReader, &doc) == true);

    Show *show = qobject_cast<Show *>(doc.function(0));
    QVERIFY(show != NULL);
    QCOMPARE(show->getTracksCount(), 1);

    // the self reference must be dropped, the Scene must be kept
    Track *track = show->tracks().first();
    QCOMPARE(track->showId(), quint32(0));
    QCOMPARE(track->showFunctions().count(), 1);
    QCOMPARE(track->showFunctions().first()->functionID(), quint32(1));

    // a Collection containing the Show must not recurse endlessly
    Collection *coll = new Collection(&doc);
    QVERIFY(doc.addFunction(coll, 2) == true);
    QVERIFY(coll->addFunction(0) == true);

    show->postLoad();
    coll->postLoad();

    QCOMPARE(track->showFunctions().count(), 1);
    QCOMPARE(coll->functions().count(), 1);
    QVERIFY(show->contains(1) == true);
    QVERIFY(show->contains(2) == false);
}

void Show_Test::save()
{
    Show s(m_doc);
    s.setID(123);
    s.setName("Test Show");
    s.setTimeDivision(Show::BPM_3_4, 111);

    Track *t = new Track(456, &s);
    t->setName("First track");

    Track *t2 = new Track(789, &s);
    t2->setName("Second track");
    t2->setMute(true);

    s.addTrack(t);
    s.addTrack(t2);

    QBuffer buffer;
    buffer.open(QIODevice::WriteOnly | QIODevice::Text);
    QXmlStreamWriter xmlWriter(&buffer);

    QVERIFY(s.saveXML(&xmlWriter) == true);
    xmlWriter.setDevice(NULL);
    buffer.close();

    buffer.open(QIODevice::ReadOnly | QIODevice::Text);
    QXmlStreamReader xmlReader(&buffer);


    xmlReader.readNextStartElement();
    QVERIFY(xmlReader.name().toString() == "Function");
    QVERIFY(xmlReader.attributes().value("Type").toString() == "Show");
    QVERIFY(xmlReader.attributes().value("ID").toString() == "123");
    QVERIFY(xmlReader.attributes().value("Name").toString() == "Test Show");

    xmlReader.readNextStartElement();
    QVERIFY(xmlReader.name().toString() == "TimeDivision");
    QVERIFY(xmlReader.attributes().value("Type").toString() == "BPM_3_4");
    QVERIFY(xmlReader.attributes().value("BPM").toString() == "111");
    xmlReader.skipCurrentElement();

    xmlReader.readNextStartElement();
    QVERIFY(xmlReader.name().toString() == "Track");
    QVERIFY(xmlReader.attributes().value("ID").toString() == "0");
    QVERIFY(xmlReader.attributes().value("SceneID").toString() == "456");
    QVERIFY(xmlReader.attributes().value("Name").toString() == "First track");
    QVERIFY(xmlReader.attributes().value("isMute").toString() == "0");
    xmlReader.skipCurrentElement();

    xmlReader.readNextStartElement();
    QVERIFY(xmlReader.name().toString() == "Track");
    QVERIFY(xmlReader.attributes().value("ID").toString() == "1");
    QVERIFY(xmlReader.attributes().value("SceneID").toString() == "789");
    QVERIFY(xmlReader.attributes().value("Name").toString() == "Second track");
    QVERIFY(xmlReader.attributes().value("isMute").toString() == "1");
}

static Show::TempoMarker tempoMarker(quint32 position, int bpm)
{
    Show::TempoMarker marker;
    marker.position = position;
    marker.bpm = bpm;
    return marker;
}

void Show_Test::tempoMarkers()
{
    Show s(m_doc);
    QCOMPARE(s.tempoMarkers().count(), 0);

    // sorted, invalid BPM dropped, the last of the same position kept
    s.setTempoMarkers(QList<Show::TempoMarker>()
                      << tempoMarker(8000, 140) << tempoMarker(4000, 100)
                      << tempoMarker(4000, 110) << tempoMarker(2000, 0));

    QList<Show::TempoMarker> markers = s.tempoMarkers();
    QCOMPARE(markers.count(), 2);
    QCOMPARE(markers.at(0).position, quint32(4000));
    QCOMPARE(markers.at(0).bpm, 110);
    QCOMPARE(markers.at(1).position, quint32(8000));
    QCOMPARE(markers.at(1).bpm, 140);

    // copied with the Show
    Show copy(m_doc);
    QVERIFY(copy.copyFrom(&s) == true);
    QCOMPARE(copy.tempoMarkers().count(), 2);
    QCOMPARE(copy.tempoMarkers().at(1).bpm, 140);

    s.setTempoMarkers(QList<Show::TempoMarker>());
    QCOMPARE(s.tempoMarkers().count(), 0);
}

void Show_Test::tempoMap()
{
    Show s(m_doc);

    // no markers: a single tempo. At 120 BPM a beat lasts 500ms
    QCOMPARE(s.beatPositionToTime(4000, 120), quint32(2000));
    QCOMPARE(s.timeToBeatPosition(2000, 120), quint32(4000));

    // 120 BPM up to beat 4, 60 BPM up to beat 8, then 240 BPM
    s.setTempoMarkers(QList<Show::TempoMarker>()
                      << tempoMarker(4000, 60) << tempoMarker(8000, 240));

    QCOMPARE(s.beatPositionToTime(0, 120), quint32(0));
    QCOMPARE(s.beatPositionToTime(2000, 120), quint32(1000));
    QCOMPARE(s.beatPositionToTime(4000, 120), quint32(2000));
    QCOMPARE(s.beatPositionToTime(5000, 120), quint32(3000));
    QCOMPARE(s.beatPositionToTime(8000, 120), quint32(6000));
    QCOMPARE(s.beatPositionToTime(12000, 120), quint32(7000));

    QCOMPARE(s.timeToBeatPosition(0, 120), quint32(0));
    QCOMPARE(s.timeToBeatPosition(1000, 120), quint32(2000));
    QCOMPARE(s.timeToBeatPosition(2000, 120), quint32(4000));
    QCOMPARE(s.timeToBeatPosition(3000, 120), quint32(5000));
    QCOMPARE(s.timeToBeatPosition(6000, 120), quint32(8000));
    QCOMPARE(s.timeToBeatPosition(7000, 120), quint32(12000));

    // the start tempo only applies before the first marker
    QCOMPARE(s.beatPositionToTime(12000, 60), quint32(9000));
    QCOMPARE(s.timeToBeatPosition(9000, 60), quint32(12000));

    // a marker at 0 makes the start tempo irrelevant
    s.setTempoMarkers(QList<Show::TempoMarker>() << tempoMarker(0, 60));
    QCOMPARE(s.beatPositionToTime(3000, 120), quint32(3000));
    QCOMPARE(s.timeToBeatPosition(3000, 240), quint32(3000));

    // an invalid start tempo falls back to 120 BPM
    s.setTempoMarkers(QList<Show::TempoMarker>());
    QCOMPARE(s.beatPositionToTime(4000, 0), quint32(2000));
}

void Show_Test::tempoMarkersXML()
{
    Show s(m_doc);
    Show::TempoMarker chorus = tempoMarker(16000, 140);
    chorus.name = "Chorus";
    chorus.color = QColor("#1e88e5");
    s.setTempoMarkers(QList<Show::TempoMarker>()
                      << tempoMarker(0, 128) << chorus);

    QBuffer buffer;
    buffer.open(QIODevice::WriteOnly | QIODevice::Text);
    QXmlStreamWriter xmlWriter(&buffer);
    QVERIFY(s.saveXML(&xmlWriter) == true);
    xmlWriter.setDevice(NULL);
    buffer.close();

    // saved after the time division
    buffer.open(QIODevice::ReadOnly | QIODevice::Text);
    QXmlStreamReader xmlReader(&buffer);
    xmlReader.readNextStartElement();
    xmlReader.readNextStartElement();
    QCOMPARE(xmlReader.name().toString(), QString("TimeDivision"));
    xmlReader.skipCurrentElement();

    xmlReader.readNextStartElement();
    QCOMPARE(xmlReader.name().toString(), QString("TempoMarker"));
    QCOMPARE(xmlReader.attributes().value("Position").toString(), QString("0"));
    QCOMPARE(xmlReader.attributes().value("BPM").toString(), QString("128"));
    // no name or color, no attribute
    QVERIFY(xmlReader.attributes().hasAttribute("Name") == false);
    QVERIFY(xmlReader.attributes().hasAttribute("Color") == false);
    xmlReader.skipCurrentElement();

    xmlReader.readNextStartElement();
    QCOMPARE(xmlReader.name().toString(), QString("TempoMarker"));
    QCOMPARE(xmlReader.attributes().value("Position").toString(), QString("16000"));
    QCOMPARE(xmlReader.attributes().value("BPM").toString(), QString("140"));
    QCOMPARE(xmlReader.attributes().value("Name").toString(), QString("Chorus"));
    QCOMPARE(xmlReader.attributes().value("Color").toString(), QString("#1e88e5"));
    buffer.close();

    // and loaded back
    buffer.open(QIODevice::ReadOnly | QIODevice::Text);
    QXmlStreamReader loadReader(&buffer);
    loadReader.readNextStartElement();

    Show loaded(m_doc);
    QVERIFY(loaded.loadXML(loadReader) == true);
    QCOMPARE(loaded.tempoMarkers().count(), 2);
    QCOMPARE(loaded.tempoMarkers().at(0).position, quint32(0));
    QCOMPARE(loaded.tempoMarkers().at(0).bpm, 128);
    QCOMPARE(loaded.tempoMarkers().at(1).position, quint32(16000));
    QCOMPARE(loaded.tempoMarkers().at(1).bpm, 140);
    QCOMPARE(loaded.tempoMarkers().at(0).name, QString());
    QCOMPARE(loaded.tempoMarkers().at(1).name, QString("Chorus"));
    QVERIFY(loaded.tempoMarkers().at(0).color.isValid() == false);
    QCOMPARE(loaded.tempoMarkers().at(1).color, QColor("#1e88e5"));
}


QTEST_APPLESS_MAIN(Show_Test)
