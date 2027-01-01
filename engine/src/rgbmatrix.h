/*
  Q Light Controller Plus
  rgbmatrix.h

  Copyright (c) Heikki Junnila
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

#ifndef RGBMATRIX_H
#define RGBMATRIX_H

#include <QElapsedTimer>
#include <QVector>
#include <QColor>
#include <QList>
#include <QSize>
#include <QPair>
#include <QMap>
#include <QMutex>

#ifdef QT_QML_LIB
  #include "rgbscriptv4.h"
#else
  #include "rgbscript.h"
#endif
#include "function.h"

class FixtureGroup;
class GenericFader;
class FadeChannel;
class QDir;

/** @addtogroup engine_functions Functions
 * @{
 */

class RGBMatrixStep final
{
public:
    RGBMatrixStep();
    ~RGBMatrixStep() { }

public:
    /** Set/Get the current step index */
    void setCurrentStepIndex(int index);
    int currentStepIndex() const;

    /** Calculate the RGB components delta between $startColor and $endColor */
    void calculateColorDelta(const QColor& startColor, const QColor& endColor, const RGBAlgorithm *algorithm);

    /** Set/Get the final color of the next step to be reproduced */
    void setStepColor(QColor color);
    QColor stepColor() const;

    /** Update the color of the next step to be reproduced, considering the step index,
     *  the start color and the steps count */
    void updateStepColor(int step, QColor startColor, int stepsCount);

    /** Initialize the playback direction and set the initial step index and
      * color based on $startColor and $endColor */
    void initializeDirection(Function::Direction direction, const QColor& startColor, const QColor& endColor, int stepsCount, const RGBAlgorithm *algorithm);

    /** Check the steps progression based on $order and the internal m_direction.
     *  This method returns true if the RGBMatrix can continue to run, otherwise
     *  false is returned and the caller should stop the RGBMatrix */
    bool checkNextStep(Function::RunOrder order, QColor startColor, QColor endColor, int stepsNumber);

public:
    /** Matrix RGB data of the current step */
    RGBMap m_map;

private:
    /** The current direction of the steps playback */
    Function::Direction m_direction;
    /** The index of the algorithm step currently being reproduced */
    int m_currentStepIndex;
    /** The RGB color passed to the currently loaded algorithm */
    QColor m_stepColor;
    /** Color delta values of the RGB components between each step */
    int m_crDelta, m_cgDelta, m_cbDelta;
};

class RGBMatrix final : public Function
{
    Q_OBJECT
    Q_DISABLE_COPY(RGBMatrix)

   /*********************************************************************
     * Initialization
     *********************************************************************/
public:
    explicit RGBMatrix(Doc* parent);
    ~RGBMatrix();

    /** @reimp */
    QIcon getIcon() const override;

    enum MatrixAttribute
    {
        Color1Attr = Function::Intensity + 1,
        Color2Attr = Color1Attr + 1,
        Color3Attr = Color1Attr + 2,
        Color4Attr = Color1Attr + 3,
        Color5Attr = Color1Attr + 4,
        ColorLastAttr = Color1Attr + RGBAlgorithmColorDisplayCount - 1,
        PatternAttr = ColorLastAttr + 1,
        /** First index of the attributes dynamically registered by a Script algorithm. */
        ScriptPropertyAttr = PatternAttr + 1
    };
    enum { ColorAttributeCount = RGBAlgorithmColorDisplayCount };
    static_assert(RGBAlgorithmColorDisplayCount >= 5,
                  "RGBMatrix exposes Color1..Color5 compatibility attributes and requires at least 5 colors");

    /** Return the index of the currently selected algorithm. */
    int algorithmIndex() const;

    /** Re-apply style attributes (colors + pattern) to runtime state. */
    void applyStyleAttributes();

    /*********************************************************************
     * Contents
     *********************************************************************/
public:
    /** @reimp */
    void setTotalDuration(quint32 msec) override;

    /** @reimp */
    quint32 totalDuration() override;

    /** Set the matrix to control or not the dimmer channel */
    void setDimmerControl(bool dimmerControl);

    /** Get the matrix ability to control the dimmer channel */
    bool dimmerControl() const;

private:
    // LEGACY: replaced by ControlModeDimmer
    bool m_dimmerControl;

    /*********************************************************************
     * Copying
     *********************************************************************/
public:
    /** @reimp */
    virtual Function* createCopy(Doc* doc, bool addToDoc = true) override;

    /** @reimp */
    virtual bool copyFrom(const Function* function) override;

    /************************************************************************
     * Fixture Group
     ************************************************************************/
public:
    /** Get/Set the Fixture Group associated to this RGBMatrix */
    quint32 fixtureGroup() const;
    void setFixtureGroup(quint32 id);

    /** @reimp */
    QList<quint32> components() const override;

private slots:
    /** Forget the Fixture Group when it gets deleted */
    void slotFixtureGroupRemoved(quint32 id);

private:
    quint32 m_fixtureGroupID;
    FixtureGroup *m_group;

    /************************************************************************
     * Algorithm
     ************************************************************************/
public:
    /** Set the current RGB Algorithm. RGBMatrix takes ownership of the pointer. */
    void setAlgorithm(RGBAlgorithm* algo);

    /** Get the current RGB Algorithm. */
    RGBAlgorithm* algorithm() const;

    /** Get the algorithm protection mutex */
#if QT_VERSION < QT_VERSION_CHECK(5, 14, 0)
    QMutex& algorithmMutex();
#else
    QRecursiveMutex& algorithmMutex();
#endif

    /** Get the number of steps of the current algorithm */
    int stepsCount() const;

    /** Get the preview of the current algorithm at the given step */
    void previewMap(int step, RGBMatrixStep *handler);

private:
    int algorithmStepsCount();

private:
    bool m_requestEngineCreation;
    RGBAlgorithm *m_runAlgorithm;
    RGBAlgorithm *m_algorithm;
#if QT_VERSION < QT_VERSION_CHECK(5, 14, 0)
    QMutex m_algorithmMutex;
#else
    QRecursiveMutex m_algorithmMutex;
#endif

    /************************************************************************
     * Color
     ************************************************************************/
public:
    void setColor(int i, QColor c);
    QColor getColor(int i) const;
    QVector <QColor> getColors() const;

    void updateColorDelta();

    /** Set the colors of the current algorithm */
    void setMapColors(RGBAlgorithm *algorithm);

private:
    QVector<QColor> m_rgbColors;
    RGBMatrixStep *m_stepHandler;

    /************************************************************************
     * Properties
     ************************************************************************/
public:
    /** Set the value of the property with the given name */
    void setProperty(QString propName, QString value);

    /** Retrieve the value of the property with the given name */
    QString property(QString propName);

private:
    /** Return the properties of the currently loaded Script algorithm that
     *  are exposed as Function attributes. Index 0 of the returned list
     *  matches the attribute index $ScriptPropertyAttr */
    QList<RGBScriptProperty> scriptPropertyAttributes() const;

    /** Return the attribute name used to expose the given Script property */
    static QString scriptPropertyAttributeName(const RGBScriptProperty &prop);

    /** Register a Function attribute for every property exposed by the
     *  currently loaded Script algorithm, so that they can be controlled
     *  by a VC Slider in 'Adjust' mode */
    void registerScriptPropertyAttributes();

    /** Unregister the attributes of the currently loaded Script algorithm.
     *  To be called before replacing it, since the attribute names are
     *  retrieved from the algorithm itself */
    void unregisterScriptPropertyAttributes();

    /** Apply the value of a Script property attribute to the algorithm.
     *  $attrIndex is an index of $scriptPropertyAttributes */
    void applyScriptPropertyAttribute(int attrIndex, qreal value);

private:
    /** A map of the custom properties for this matrix */
    QMap<QString, QString>m_properties;

    /************************************************************************
     * Load & Save
     ************************************************************************/
public:
    /** @reimp */
    bool loadXML(QXmlStreamReader &root) override;

    /** @reimp */
    bool saveXML(QXmlStreamWriter *doc) const override;

    /************************************************************************
     * Running
     ************************************************************************/
public:
    /** @reimp */
    void tap() override;

    /** @reimp */
    void preRun(MasterTimer *timer) override;

    /** @reimp */
    void write(MasterTimer *timer, QList<Universe*> universes) override;

    /** @reimp */
    void postRun(MasterTimer *timer, QList<Universe*> universes) override;

private:
    /** Check what should be done when elapsed() >= duration() */
    void roundCheck();

    /** Beats tempo: advance the beat timeline by one MasterTimer tick */
    void updateBeatPosition(MasterTimer *timer);

    /** Beats tempo: check if the current step is done and proceed to the next one */
    void beatStepCheck(MasterTimer *timer);

    /** Check if the engine needs to be re-created */
    void checkEngineCreation();

    QSharedPointer<GenericFader> getFader(Universe *universe);
    void updateFaderValues(FadeChannel &fc, uchar value, uint fadeTime);

    /** Update FadeChannels when $map has changed since last time */
    void updateMapChannels(const RGBMap& map, const FixtureGroup* grp, QList<Universe *> universes);
    void applyColorAttribute(int colorIndex, qreal packedColor);
    void applyPatternAttribute(qreal patternIndex);

public:
    /** Convert color values to fader value */
    static uchar rgbToGrey(uint col);

private:
    /** Reference to a timer counting the time in ms between steps */
    QElapsedTimer m_roundTime;

    /** The number of steps returned by the currently loaded algorithm */
    int m_stepsCount;

    /** True when the step changed and its map has to be written */
    bool m_stepChanged;

    /** Beats tempo: the step timeline, where 1000 = 1 beat. The position
     *  moves on whole beats when the MasterTimer beats, and in between by the
     *  time elapsed since the last beat, so fractional step durations
     *  stay in phase with the beats */
    bool m_beatClockStarted;    //! True once the timeline is aligned to the MasterTimer beats
    qint64 m_lastBeatPosition;  //! Timeline position of the last beat (multiple of 1000)
    qint64 m_beatPosition;      //! Current timeline position
    int m_msSinceBeat;          //! Milliseconds elapsed since the last beat
    qint64 m_stepBeatStart;     //! Timeline position where the current step started, -1 if not set
    bool m_beatStepRestart;     //! A tap requested to restart the current step now

    /** Continuous phase (0.0 - 1.0) for accurate phase scaling during runtime speed changes.
     *  This prevents cumulative rounding errors when properties are changed multiple times.
     *  Analogous to EFX's m_currentAngle, but for RGBMatrix step-based animations. */
    double m_continuousPhase;

    bool m_applyingStyleAttributes;

    /*********************************************************************
     * Attributes
     *********************************************************************/
public:
    /** @reimp */
    int adjustAttribute(qreal fraction, int attributeId) override;

    /*************************************************************************
     * Blend mode
     *************************************************************************/
public:
    /** @reimp */
    void setBlendMode(Universe::BlendMode mode) override;

    /*************************************************************************
     * Control Mode
     *************************************************************************/
public:
    /** Control modes for the RGB Matrix */
    enum ControlMode
    {
        ControlModeRgb = 0,
        ControlModeWhite,
        ControlModeAmber,
        ControlModeUV,
        ControlModeDimmer,
        ControlModeShutter
    };

    /** Get/Set the control mode associated to this RGBMatrix */
    RGBMatrix::ControlMode controlMode() const;
    void setControlMode(RGBMatrix::ControlMode mode);

    /** Return a control mode from a string */
    static RGBMatrix::ControlMode stringToControlMode(QString mode);

    /** Return a string from a control mode, to be saved into a XML */
    static QString controlModeToString(RGBMatrix::ControlMode mode);

private:
    RGBMatrix::ControlMode m_controlMode;
};

/** @} */

#endif
