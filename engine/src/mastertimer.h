/*
  Q Light Controller Plus
  mastertimer.h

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

#ifndef MASTERTIMER_H
#define MASTERTIMER_H

#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QMutex>
#include <QList>
#include <atomic>

/** Beats in a bar of a project that doesn't specify it */
#define MASTERTIMER_DEFAULT_BEATS_PER_BAR 4

class MasterTimerPrivate;
class GenericFader;
class FadeChannel;
class DMXSource;
class Function;
class Universe;
class Doc;

/** @addtogroup engine Engine
 * @{
 */

class MasterTimer : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY(MasterTimer)

    friend class MasterTimerPrivate;

    /*************************************************************************
     * Initialization
     *************************************************************************/
public:
    /**
     * Create a new MasterTimer instance. MasterTimer takes care of running
     * functions and driving internal DMX universe dumping to output plugins.
     *
     * @param parent The parent Doc that owns the instance
     */
    explicit MasterTimer(Doc* doc);

    /** Destroy a MasterTimer instance */
    virtual ~MasterTimer();

    /** Start the MasterTimer */
    void start();

    /** Stop the MasterTimer */
    void stop();

    /** Get the timer tick frequency in Hertz */
    static uint frequency();

    /** Get the length of one timer tick in milliseconds */
    static uint tick();

signals:
    void tickReady();

private:
    /** Execute one timer tick (called by MasterTimerPrivate) */
    void timerTick();

private:
    /** The timer tick frequency in Hertz */
    static uint s_frequency;

    /** Duration in milliseconds of a single tick */
    static uint s_tick;

    /** The private reference to a MasterTimer platform dependent implementation */
    MasterTimerPrivate* d_ptr;

    /*********************************************************************
     * Functions
     *********************************************************************/
public:
    /** Start the given function */
    /** This should be called by the function itself */
    virtual void startFunction(Function* function);

    /** Stop all functions. Doesn't affect registered DMX sources. */
    void stopAllFunctions();

    /** Fade all functions for a given time and then stop them all */
    void fadeAndStopAll(int timeout);

    /** Get the number of currently running functions */
    int runningFunctions() const;

signals:
    /** Tells that the list of running functions has changed */
    void functionListChanged();

    /** Emitted when a Function is started */
    void functionStarted(quint32 id);

    /** Emitted when a Function has just been stopped */
    void functionStopped(quint32 id);

private:
    /** Execute one timer tick for each registered Function */
    void timerTickFunctions(QList<Universe *> universes);

private:
    /** List of currently running functions */
    QList <Function*> m_functionList;
    QList <Function*> m_startQueue;

    /** Mutex that guards access to m_startQueue */
    QMutex m_functionListMutex;

    /** Flag for stopping all functions */
    std::atomic<bool> m_stopAllFunctions;

    /*************************************************************************
     * DMX Sources
     *************************************************************************/
public:
    /**
     * Register a DMXSource for additional DMX data output (sliders and
     * other directly user-controlled gadgets). Each DMXSource instance
     * can be registered exactly once.
     *
     * @param source The DMXSource to register
     */
    virtual void registerDMXSource(DMXSource *source);

    /**
     * Unregister a previously registered DMXSource. This should be called
     * in the DMXSource's destructor (at the latest).
     *
     * @param source The DMXSource to unregister
     */
    virtual void unregisterDMXSource(DMXSource *source);

private:
    /** Execute one timer tick for each registered DMXSource */
    void timerTickDMXSources(QList<Universe *> universes);

private:
    /** List of currently registered DMX sources */
    QList <DMXSource*> m_dmxSourceList;

    /** Mutex that guards access to m_dmxSourceList
     *
     * In case both m_functionListMutex and m_dmxSourceListMutex are needed,
     * always lock m_functionListMutex first!
     */
#if QT_VERSION < QT_VERSION_CHECK(5, 14, 0)
    QMutex m_dmxSourceListMutex;
#else
    QRecursiveMutex m_dmxSourceListMutex;
#endif

    /*************************************************************************
     * Beats generation
     *************************************************************************/
public:
    enum BeatsSourceType
    {
        None,       //! MasterTimer won't bother to perform any beat generation
        Internal,   //! MasterTimer will be the beat generator
        External,   //! Beats requests will come from an external source,
                    //! like MIDI beat clock or AudioInput BPM detection
        Timeline    //! Beat position and tempo are read at every tick from an
                    //! external timeline (see InputOutputMap::captureBeatTimeline())
    };

    /** Set the type of source for beats generation. */
    void setBeatSourceType(BeatsSourceType type);

    /** Get the current type of beat generation source */
    BeatsSourceType beatSourceType() const;

    /** Requests a $bpm number to be generated by MasterTimer if m_beatSourceType is "Internal",
     *  otherwise informs MasterTimer about how many $bpm have been detected by an external generator.
     *  Ignored with a Timeline source, which provides its own tempo */
    void requestBpmNumber(int bpm);

    /** Get the current number of BPM under MasterTimer control */
    int bpmNumber() const;

    /** Get the duration of a beat in milliseconds */
    int beatTimeDuration() const;

    /** Get the time in milliseconds to the next beat */
    int timeToNextBeat() const;

    /** Get a positive or negative time offset in milliseconds that
     *  indicates how close the current timer tick is from a beat.
     *
     *  Example: a Scene with 1 beat fade in, at 120BPM (= 500ms)
     *  If the Scene is started 60ms after a beat, then this method returns 60,
     *  so the fade in should be 440ms long.
     *  If the Scene is started 380ms after a beat, then this method returns -120,
     *  so the fade in should be 620ms long.
     */
    int nextBeatTimeOffset() const;

    /** Return true if the current tick is also a beat, otherwise false */
    bool isBeat() const;

    /** Request MasterTimer to generate a beat. This is typically used by
     *  external beat detectors/generators. Note that this is a request, and
     *  not an immediate beat generation, since MasterTimer still works with ticks
     *  so the requested beat will happen in the worst case after a s_tick time, so typically 20ms
     *  unless otherwise specified by MASTERTIMER_FREQUENCY.
     *  This is quite safe cause even 300bpm should happen every 200ms. */
    void requestBeat();

    /** Get the absolute beat position (fractional) at the current tick.
     *  With a Timeline source this is the timeline beat, otherwise the beats
     *  counted since the beat source was set. Meant to be read by the
     *  MasterTimer thread (e.g. Function::write()). */
    double beatPosition() const;

    /** Get the position within the current bar, in [0, beatsPerBar()) */
    double barPhase() const;

    /** Set/get the number of beats in a bar. A Timeline source uses it
     *  to align its bars too */
    void setBeatsPerBar(int beats);
    int beatsPerBar() const;

    /** Set/get a time offset in milliseconds to compensate the output latency
     *  (DMX output + fixture response), so that lights land on the audible beat.
     *  A positive value moves beats earlier. It applies to the external beat
     *  sources (Timeline and the beat position of External) and it is saved
     *  in the machine settings, not in the project */
    void setLatencyOffset(int ms);
    int latencyOffset() const;

    enum LaunchQuantize
    {
        QuantizeOff,    //! quantized starts happen immediately
        QuantizeBeat,   //! quantized starts wait for the next beat
        QuantizeBar     //! quantized starts wait for the next bar
    };

    /** Set/get how the starts requested with requestQuantizedStart()
     *  are aligned to the beats. Saved in the project */
    void setLaunchQuantize(LaunchQuantize quantize);
    LaunchQuantize launchQuantize() const;

    /** Request the next start of $function to wait for the next beat/bar,
     *  according to launchQuantize(). Used for manual starts (VC buttons,
     *  cue lists), so it must be called right before Function::start().
     *  A Function stopped while waiting is not started. */
    void requestQuantizedStart(Function *function);

signals:
    void bpmNumberChanged(int bpm);
    void beat();

private:
    /** Run the Timeline beat source for the current tick */
    void timerTickTimeline();

    /** The current type of beat source */
    BeatsSourceType m_beatSourceType;
    /** The current number of beats per minute emitted by a generator */
    int m_currentBPM;
    /** The duration of a beat in milliseconds according to m_currentBPM */
    int m_beatTimeDuration;
    /** Flag to request a beat generation at the next MasterTimer tick */
    bool m_beatRequested;
    /** The reference of a platform dependent timer to measure precise elapsed time */
    QElapsedTimer m_beatTimer;
    /** Time offset in milliseconds when the last beat occurred */
    int m_lastBeatOffset;
    /** Beats counted since the beat source was set (not used by Timeline) */
    quint64 m_beatCount;
    /** The absolute beat position at the current tick */
    double m_beatPosition;
    /** The number of beats in a bar */
    int m_beatsPerBar;
    /** The output latency compensation in milliseconds */
    int m_latencyOffset;

    /** Return true if quantized starts must wait (quantize on and a beat source) */
    bool isQuantizing() const;
    /** Return true if the current tick is a beat/bar where quantized starts happen */
    bool isLaunchBoundary() const;

    /** The current launch quantization */
    LaunchQuantize m_launchQuantize;
    /** Functions whose next start is quantized (guarded by m_functionListMutex) */
    QList<Function*> m_quantizeRequests;
    /** Functions waiting for the next beat/bar to start (guarded by m_functionListMutex) */
    QList<Function*> m_heldFunctions;

    /** The Timeline beat index seen at the previous tick, to detect beats */
    double m_lastTimelineBeat;
    /** False until the first Timeline tick, to avoid a spurious first beat */
    bool m_timelineBeatValid;
    /** Time in milliseconds to the next Timeline beat, at the last tick */
    int m_timelineTimeToNextBeat;
};

/** @} */

#endif
