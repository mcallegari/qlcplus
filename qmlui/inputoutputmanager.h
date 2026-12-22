/*
  Q Light Controller Plus
  inputoutputmanager.h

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

#ifndef INPUTOUTPUTMANAGER_H
#define INPUTOUTPUTMANAGER_H

#include <QStringList>
#include <QQuickItem>
#include <QVariant>

#include "previewcontext.h"

class Doc;
class Universe;
class AudioCapture;
class InputOutputMap;
class QLCInputProfile;
class InputProfileEditor;

class InputOutputManager final : public PreviewContext
{
    Q_OBJECT

    Q_PROPERTY(QVariant universes READ universes NOTIFY universesChanged)
    Q_PROPERTY(QStringList universeNames READ universeNames NOTIFY universeNamesChanged)
    Q_PROPERTY(QVariant universesListModel READ universesListModel NOTIFY universesListModelChanged)
    Q_PROPERTY(int selectedIndex READ selectedIndex WRITE setSelectedIndex NOTIFY selectedIndexChanged)

    Q_PROPERTY(QVariant audioInputSources READ audioInputSources NOTIFY audioInputSourcesChanged)
    Q_PROPERTY(QVariant audioOutputSources READ audioOutputSources NOTIFY audioOutputSourcesChanged)
    Q_PROPERTY(QVariant audioInputDevice READ audioInputDevice NOTIFY audioInputDeviceChanged)
    Q_PROPERTY(QVariant audioOutputDevice READ audioOutputDevice NOTIFY audioOutputDeviceChanged)
    Q_PROPERTY(int audioInputSampleRate READ audioInputSampleRate WRITE setAudioInputSampleRate NOTIFY audioInputSampleRateChanged)
    Q_PROPERTY(int audioInputChannels READ audioInputChannels WRITE setAudioInputChannels NOTIFY audioInputChannelsChanged)
    Q_PROPERTY(int audioInputLevel READ audioInputLevel NOTIFY audioInputLevelChanged)
    Q_PROPERTY(int audioOutputBuffer READ audioOutputBuffer WRITE setAudioOutputBuffer NOTIFY audioOutputBufferChanged)
    Q_PROPERTY(bool blackout READ blackout WRITE setBlackout NOTIFY blackoutChanged)

    Q_PROPERTY(bool inputCanConfigure READ inputCanConfigure NOTIFY inputCanConfigureChanged)
    Q_PROPERTY(bool outputCanConfigure READ outputCanConfigure NOTIFY outputCanConfigureChanged)

    Q_PROPERTY(QString beatType READ beatType WRITE setBeatType NOTIFY beatTypeChanged)
    Q_PROPERTY(int bpmNumber READ bpmNumber WRITE setBpmNumber NOTIFY bpmNumberChanged)
    Q_PROPERTY(int linkPeers READ linkPeers NOTIFY linkPeersChanged)
    Q_PROPERTY(int beatsPerBar READ beatsPerBar WRITE setBeatsPerBar NOTIFY beatsPerBarChanged)
    Q_PROPERTY(int latencyOffset READ latencyOffset WRITE setLatencyOffset NOTIFY latencyOffsetChanged)
    Q_PROPERTY(int launchQuantize READ launchQuantize WRITE setLaunchQuantize NOTIFY launchQuantizeChanged)
    Q_PROPERTY(QString timeCodeSource READ timeCodeSource WRITE setTimeCodeSource NOTIFY timeCodeSourceChanged)

    Q_PROPERTY(QString profileUserFolder READ profileUserFolder CONSTANT)

public:
    InputOutputManager(QQuickView *view, Doc *doc, QObject *parent = 0);

protected slots:
    void slotDocLoaded();

private:
    InputOutputMap *m_ioMap;

    /*********************************************************************
     * Universes
     *********************************************************************/
public:
    QVariant universes();
    QStringList universeNames() const;
    Q_INVOKABLE QString universeName(quint32 universeId);
    QVariant universesListModel() const;

    /** Get/Set the currently selected universe index */
    int selectedIndex() const;
    void setSelectedIndex(int index);

    Q_INVOKABLE void addUniverse();
    Q_INVOKABLE void removeLastUniverse();
    Q_INVOKABLE int  universesCount();

    /** Get/Set the global output blackout state */
    bool blackout() const;
    void setBlackout(bool blackout);

signals:
    void universesChanged();
    void universeNamesChanged();
    void universesListModelChanged();
    void selectedIndexChanged();
    void blackoutChanged(bool blackout);

private:
    /** List of references to the current Universes in Doc */
    QList<Universe *> m_universeList;

    int m_selectedUniverseIndex;
    bool m_blackout;

    /*********************************************************************
     * Audio IO
     *********************************************************************/
public:
    QVariant audioInputDevice();
    QVariant audioOutputDevice();

    QVariant audioInputSources() const;
    QVariant audioOutputSources() const;

    Q_INVOKABLE void setAudioInput(QString privateName);
    Q_INVOKABLE void setAudioOutput(QString privateName);

    /** Get/Set the audio input sample rate (Hz) */
    int audioInputSampleRate() const;
    void setAudioInputSampleRate(int sampleRate);

    /** Get/Set the audio input channel count (1 = mono, 2 = stereo) */
    int audioInputChannels() const;
    void setAudioInputChannels(int channels);

    /** Get/Set the audio output buffer length in milliseconds */
    int audioOutputBuffer() const;
    void setAudioOutputBuffer(int bufferMs);

    /** Current audio input signal level (0 - 0x7FFF), updated while preview is on */
    int audioInputLevel() const;

    /** Enable/disable the audio input signal level monitoring */
    Q_INVOKABLE void enableAudioInputPreview(bool enable);

signals:
    void audioInputDeviceChanged();
    void audioOutputDeviceChanged();

    void audioInputSourcesChanged();
    void audioOutputSourcesChanged();

    void audioInputSampleRateChanged();
    void audioInputChannelsChanged();
    void audioOutputBufferChanged();
    void audioInputLevelChanged();

protected slots:
    void slotAudioInputLevelChanged(double *spectrumBands, int size, double maxMagnitude, quint32 power);

private:
    AudioCapture *m_inputCapture;
    int m_audioInputLevel;

    /*********************************************************************
     * IO Patches
     *********************************************************************/
public:
    Q_INVOKABLE QVariant universeInputSources(int universe);
    Q_INVOKABLE QVariant universeOutputSources(int universe);
    Q_INVOKABLE QVariant universeFeedbackSources(int universe);

    Q_INVOKABLE int outputPatchesCount(int universe) const;
    Q_INVOKABLE void setOutputPatch(int universe, QString plugin, QString line, int index);
    Q_INVOKABLE void removeOutputPatch(int universe, int index);
    Q_INVOKABLE void addInputPatch(int universe, QString plugin, QString line);
    Q_INVOKABLE bool setFeedbackPatch(int universe, bool enable);
    Q_INVOKABLE void setFeedbackLine(int universe, QString plugin, int line);
    Q_INVOKABLE void removeInputPatch(int universe);
    Q_INVOKABLE void setInputProfile(int universe, QString profileName);

    Q_INVOKABLE void configurePlugin(bool input);

    bool inputCanConfigure() const;
    bool outputCanConfigure() const;

signals:
    void inputCanConfigureChanged();
    void outputCanConfigureChanged();

private:
    void clearInputList();
    void clearOutputList();

    /*********************************************************************
     * Input Profiles
     *********************************************************************/
public:
    QString profileUserFolder();

    Q_INVOKABLE void createInputProfile();
    Q_INVOKABLE bool editInputProfile(QString name);
    Q_INVOKABLE bool saveInputProfile();
    Q_INVOKABLE void finishInputProfile();
    Q_INVOKABLE bool removeInputProfile(QString name);
    Q_INVOKABLE QVariant universeInputProfiles(int universe);

private:
    InputProfileEditor *m_profileEditor;
    QLCInputProfile *m_editProfile;

    /*********************************************************************
     * Beats
     *********************************************************************/
public:
    Q_INVOKABLE QVariant beatGeneratorsList();

    /** Get/Set the beat generator type */
    QString beatType() const;
    void setBeatType(QString beatType);

    /** Get/Set the number of beats per minute to emit
     *  if beat generator is internal */
    int bpmNumber() const;
    void setBpmNumber(int bpmNumber);

    /** Get the number of other peers in the Ableton Link session */
    int linkPeers() const;

    /** Get/Set the number of beats in a bar (saved in the project) */
    int beatsPerBar() const;
    void setBeatsPerBar(int beats);

    /** Get/Set the output latency compensation in milliseconds */
    int latencyOffset() const;
    void setLatencyOffset(int ms);

    /** Get/Set the launch quantization (MasterTimer::LaunchQuantize)
     *  of the VC buttons and cue lists (saved in the project) */
    int launchQuantize() const;
    void setLaunchQuantize(int quantize);

    /** Get the index of the current beat in the bar, from 0 to beatsPerBar - 1 */
    Q_INVOKABLE int beatInBar() const;

    /** Get/Set the name of the plugin providing the timecode,
     *  empty if disabled (saved in the project) */
    QString timeCodeSource() const;
    void setTimeCodeSource(QString source);

    /** Return the names of the plugins able to receive a timecode */
    Q_INVOKABLE QStringList timeCodeSources() const;

private:
    /** Disable the timecode source when its plugin has no input patch
     *  left, since its toggle is not visible anymore */
    void checkTimeCodeSource();

signals:
    void beatTypeChanged(QString beatType);
    void beat();
    void bpmNumberChanged(int bpmNumber);
    void linkPeersChanged(int peers);
    void beatsPerBarChanged();
    void latencyOffsetChanged();
    void launchQuantizeChanged();
    void timeCodeSourceChanged();

protected slots:
    void slotBeatTypeChanged();

private:
    QString m_beatType;
};

#endif // INPUTOUTPUTMANAGER_H
