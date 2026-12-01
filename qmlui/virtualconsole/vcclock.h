/*
  Q Light Controller Plus
  vcclock.h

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

#ifndef VCCLOCK_H
#define VCCLOCK_H

#include <QElapsedTimer>

#include "vcwidget.h"

#define KXMLQLCVCClock QStringLiteral("Clock")

class QTimer;

class VCClockSchedule : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY(VCClockSchedule)

    Q_PROPERTY(int functionID READ functionID WRITE setFunctionID NOTIFY functionIDChanged)
    Q_PROPERTY(int startTime READ startTime WRITE setStartTime NOTIFY startTimeChanged)
    Q_PROPERTY(int stopTime READ stopTime WRITE setStopTime NOTIFY stopTimeChanged)
    Q_PROPERTY(int weekFlags READ weekFlags WRITE setWeekFlags NOTIFY weekFlagsChanged)

public:
    explicit VCClockSchedule(QObject* parent = 0);

    virtual ~VCClockSchedule() { }

    void setFunctionID(quint32 id)
    {
        if (m_id == id)
            return;
        m_id = id;
        emit functionIDChanged();
    }
    quint32 functionID() const { return m_id; }

    void setStartTime(int time)
    {
        if (m_startTime == time)
            return;
        m_startTime = time;
        emit startTimeChanged();
    }
    int startTime() const { return m_startTime; }

    void setStopTime(int time)
    {
        if (m_stopTime == time)
            return;
        m_stopTime = time;
        emit stopTimeChanged();
    }
    int stopTime() const { return m_stopTime; }

    void setWeekFlags(int flags)
    {
        if (m_weekFlags == flags)
            return;
        m_weekFlags = flags;
        emit weekFlagsChanged();
    }
    int weekFlags() const { return m_weekFlags; }

    /** Sorting operator */
    bool operator<(const VCClockSchedule& sch) const;

    /** Load & Save */
    bool loadXML(QXmlStreamReader &root);
    bool saveXML(QXmlStreamWriter *doc) const;

public:
    bool m_canPlay;
    /** Cached duration in seconds of the attached Function,
     *  to avoid calculating it every timer tick (1s), which
     *  might be a waste of resources */
    int m_cachedDuration;

signals:
    void functionIDChanged();
    void startTimeChanged();
    void stopTimeChanged();
    void weekFlagsChanged();

protected:
    /** Get the parent Doc object */
    Doc* doc() const { return qobject_cast<Doc*>(parent()); }

private:
    quint32 m_id;
    int m_startTime;
    int m_stopTime;
    int m_weekFlags;
};

class VCClock : public VCWidget
{
    Q_OBJECT

    Q_PROPERTY(bool enableSchedule READ enableSchedule WRITE setEnableSchedule NOTIFY enableScheduleChanged)
    Q_PROPERTY(ClockType clockType READ clockType WRITE setClockType NOTIFY clockTypeChanged)
    Q_PROPERTY(int  currentTime READ currentTime NOTIFY currentTimeChanged)
    Q_PROPERTY(int  targetTime READ targetTime WRITE setTargetTime NOTIFY targetTimeChanged)
    Q_PROPERTY(QVariantList scheduleList READ scheduleList NOTIFY scheduleListChanged)

    /*********************************************************************
     * Initialization
     *********************************************************************/
public:
    explicit VCClock(Doc* doc = nullptr, QObject *parent = nullptr);
    virtual ~VCClock();

    /** @reimp */
    QString defaultCaption() const override;

    /** @reimp */
    void setupLookAndFeel(qreal pixelDensity, int page) override;

    /** @reimp */
    void render(QQuickView *view, QQuickItem *parent) override;

    /** @reimp */
    QString propertiesResource() const override;

    /** @reimp */
    VCWidget *createCopy(VCWidget *parent) const override;

protected:
    /** @reimp */
    bool copyFrom(const VCWidget* widget) override;

private:
    FunctionParent functionParent() const;

    /*********************************************************************
     * Type
     *********************************************************************/
public:
    enum ClockType { Clock, Stopwatch, Countdown };
    Q_ENUM(ClockType)

    void setClockType(ClockType type);
    ClockType clockType() const;

    QString typeToString(ClockType type) const;
    ClockType stringToType(QString str) const;

signals:
    void clockTypeChanged(ClockType type);

private:
    ClockType m_clocktype;

    /*********************************************************************
     * Time
     *********************************************************************/
public:
    /** Get the current day time in seconds */
    int currentTime() const;

    /** Get/Set the target time for Countdown and Stopwatch */
    int targetTime() const;
    void setTargetTime(int ms);
    Q_INVOKABLE void playPauseTimer();
    Q_INVOKABLE void resetTimer();
    bool timerRunning() const;

protected slots:
    void slotTimerTimeout();

signals:
    /** Notify the listeners about the current day time in seconds */
    void currentTimeChanged(int s);

    /** Notify the listeners that the clock target time has changed */
    void targetTimeChanged(int ms);
    void timerRunningChanged(bool running);

private:
    void setTimerRunning(bool running);
    void triggerCountdownSchedules();
    void sortSchedules();

    /** the target time in ms of the clock. Used by Countdown and Stopwatch */
    int m_targetTime;
    /** Runtime time in ms used by Stopwatch and Countdown */
    int m_runtimeTime;
    bool m_timerRunning;
    /** Value of m_runtimeTime when Stopwatch/Countdown were last started */
    int m_startTime;
    /** Monotonic time elapsed since Stopwatch/Countdown were last started */
    QElapsedTimer m_elapsedTime;
    /** Timer ticking every second in Clock mode. In Stopwatch/Countdown
     *  modes it only refreshes the runtime time while running */
    QTimer *m_timer;

    /*********************************************************************
     * Functions scheduling
     *********************************************************************/
public:
    bool enableSchedule() const;
    void setEnableSchedule(bool enableSchedule);

    QVariantList scheduleList();
    QList<VCClockSchedule*> schedules() const;

    void addSchedule(VCClockSchedule *schedule);
    Q_INVOKABLE void addSchedules(QVariantList idsList);
    Q_INVOKABLE void removeSchedule(int index);

signals:
    void scheduleListChanged();
    void enableScheduleChanged(bool enableSchedule);

private:
    bool m_enableSchedule;
    QList<VCClockSchedule*>m_scheduleList;

    /*********************************************************************
     * External input
     *********************************************************************/
public:
    /** @reimp */
    void updateFeedback() override;

public slots:
    /** @reimp */
    void slotInputValueChanged(quint8 id, uchar value) override;

    /*********************************************************************
     * Load & Save
     *********************************************************************/
public:
    bool loadXML(QXmlStreamReader &root) override;
    bool saveXML(QXmlStreamWriter *doc) const override;
};

#endif
