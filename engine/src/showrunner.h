/*
  Q Light Controller
  showrunner.h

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

#ifndef SHOWRUNNER_H
#define SHOWRUNNER_H

#include <QObject>
#include <QMutex>
#include <QMap>

#include <function.h>
#include "show.h"

class ShowFunction;
class Function;
class Track;
class Show;
class Doc;

/** @addtogroup engine_functions Functions
 * @{
 */

class ShowRunner final : public QObject
{
    Q_OBJECT

public:
    ShowRunner(const Doc *doc, quint32 showID, quint32 startTime = 0);
    ~ShowRunner();

    /** Start the runner */
    void start();

    /** If running, pauses the runner and all the current running functions. */
    void setPause(bool enable);

    /** Stop the runner */
    void stop();

    /** Move the runner to the given position in ms. The running items are
     *  stopped, and the ones covering the new position are started again
     *  there, with the start offset, at the next write(). The tempo markers
     *  apply as on a start from that position. Called by the MasterTimer
     *  thread (see Show::jumpTo()) */
    void jumpTo(quint32 time);

    void write(MasterTimer *timer);

private:
    const Doc *m_doc;

    /** The reference of the show to play */
    Show* m_show;

    /** The list of time-based Functions the Show needs to play */
    QList <ShowFunction *> m_timeFunctions;

    /** Index of the item in m_timeFunctions to be considered for playback */
    int m_currentTimeFunctionIndex;

    /** Elapsed time since runner start. Used also to move the cursor in the track view */
    quint32 m_elapsedTime;

    /** The list of beat-based Functions the Show needs to play */
    QList <ShowFunction *> m_beatFunctions;

    /** Index of the item in m_beatFunctions to be considered for playback */
    int m_currentBeatFunctionIndex;

    /** Elapsed beats since runner start */
    quint32 m_elapsedBeats;

    /** Flag used to sinchronize playback to beats */
    bool beatSynced;

    /** m_elapsedTime at the moment beatSynced became true, and the ms
     *  equivalent of m_elapsedBeats at that same moment (i.e. the resumed
     *  beat position, if any). Used to derive a smoothly advancing, but
     *  beat-zeroed, cursor position for a BPM based Show (see write()) */
    quint32 m_syncElapsedTime;
    quint32 m_syncBeatsTime;

    /** Total time (in ms) the runner has to run, computed from m_timeFunctions */
    quint32 m_totalRunTime;

    /** Total time (in beats, expressed as ms, i.e. 1000 per beat) the
     *  runner has to run, computed from m_beatFunctions */
    quint32 m_totalRunBeats;

    /** List of the currently running Functions and their stop time */
    QList < QPair<Function *, quint32> > m_runningQueue;

    /** A copy of the Show tempo markers, taken when the runner is created */
    QList <Show::TempoMarker> m_tempoMarkers;

    /** Index of the next marker in m_tempoMarkers to be applied */
    int m_currentTempoMarkerIndex;

    /** The global BPM when the runner is created, i.e. the tempo before
     *  the first marker. Used to convert between ms and beats */
    int m_startBpm;

private:
    FunctionParent functionParent() const;

    /** Fill the lists of time-based and beat-based items with the ones
     *  that didn't end before $startTime, and compute the total run times */
    void fillFunctionLists(quint32 startTime);

    /** Return true if $function is in the running queue for any item */
    bool isQueued(Function *function) const;

    /** Start the Function of $sf with the given $startTime offset and add it
     *  to the running queue. Does not restart an already running Function */
    void startShowFunction(ShowFunction *sf, Function *f, quint32 startTime);

    /** Set the global tempo of a tempo marker. Only an internal or a
     *  timeline beat source follows the markers: an external one
     *  (MIDI clock, audio) is never overridden */
    void setTempo(int bpm);

signals:
    void timeChanged(quint32 time);
    void showFinished();

    /************************************************************************
     * Intensity
     ************************************************************************/
public:
    /**
     * Adjust the intensity of show track
     */
    void adjustIntensity(qreal fraction, const Track *track);

private:
    QMap<quint32, qreal> m_intensityMap;

};

/** @} */

#endif
