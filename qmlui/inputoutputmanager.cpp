/*
  Q Light Controller Plus
  inputoutputmanager.cpp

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

#include <QQmlContext>
#include <QSettings>
#include <QDebug>

#include "inputoutputmanager.h"
#include "inputprofileeditor.h"
#include "monitorproperties.h"
#include "audioplugincache.h"
#include "audiorenderer.h"
#include "audiocapture.h"
#include "mastertimer.h"
#include "qlcioplugin.h"
#include "outputpatch.h"
#include "inputpatch.h"
#include "universe.h"
#include "qlcfile.h"
#include "tardis.h"
#include "doc.h"

InputOutputManager::InputOutputManager(QQuickView *view, Doc *doc, QObject *parent)
    : PreviewContext(view, doc, "IOMGR", parent)
    , m_selectedUniverseIndex(-1)
    , m_blackout(false)
    , m_inputCapture(nullptr)
    , m_audioInputLevel(0)
    , m_profileEditor(nullptr)
    , m_editProfile(nullptr)
    , m_beatType("INTERNAL")
{
    Q_ASSERT(m_doc != nullptr);
    m_ioMap = m_doc->inputOutputMap();
    Q_ASSERT(m_ioMap != nullptr);

    setContextResource("qrc:/InputOutputManager.qml");
    setContextTitle(tr("Input/Output Manager"));

    view->rootContext()->setContextProperty("ioManager", this);
    qmlRegisterType<Universe>("org.qlcplus.classes", 1, 0, "Universe");
    qmlRegisterType<InputPatch>("org.qlcplus.classes", 1, 0, "InputPatch");
    qmlRegisterType<OutputPatch>("org.qlcplus.classes", 1, 0, "OutputPatch");
    qmlRegisterUncreatableType<QLCInputProfile>("org.qlcplus.classes", 1, 0, "QLCInputProfile", "Can't create a QLCInputProfile!");
    qmlRegisterUncreatableType<InputProfileEditor>("org.qlcplus.classes", 1, 0, "InputProfEditor", "Can't create a InputProfileEditor!");

    connect(m_doc, SIGNAL(loaded()), this, SLOT(slotDocLoaded()));
    connect(m_ioMap, SIGNAL(universeAdded(quint32)), this, SIGNAL(universesListModelChanged()));
    connect(m_ioMap, SIGNAL(universeAdded(quint32)), this, SIGNAL(universeNamesChanged()));
    connect(m_ioMap, SIGNAL(universeRemoved(quint32)), this, SIGNAL(universesListModelChanged()));
    connect(m_ioMap, SIGNAL(universeRemoved(quint32)), this, SIGNAL(universeNamesChanged()));
    connect(m_ioMap, SIGNAL(beat()), this, SIGNAL(beat()), Qt::QueuedConnection);
    connect(m_ioMap, SIGNAL(beatGeneratorTypeChanged()), this, SLOT(slotBeatTypeChanged()));
    connect(m_ioMap, SIGNAL(bpmNumberChanged(int)), this, SIGNAL(bpmNumberChanged(int)));
    connect(m_ioMap, SIGNAL(linkPeersChanged(int)), this, SIGNAL(linkPeersChanged(int)));
    connect(m_ioMap, SIGNAL(timeCodeSourceChanged()), this, SIGNAL(timeCodeSourceChanged()));
}

void InputOutputManager::slotDocLoaded()
{
    emit universesListModelChanged();
    emit beatsPerBarChanged();
    emit launchQuantizeChanged();
}

/*********************************************************************
 * Universes
 *********************************************************************/

QVariant InputOutputManager::universes()
{
    QVariantList universesList;

    for (Universe *uni : m_ioMap->universes())
    {
        QVariantMap uniMap;
        uniMap.insert("classRef", QVariant::fromValue(uni));
        universesList.append(uniMap);
    }

    return QVariant::fromValue(universesList);
}

QStringList InputOutputManager::universeNames() const
{
    return m_ioMap->universeNames();
}

QString InputOutputManager::universeName(quint32 universeId)
{
    if (universeId == Universe::invalid())
        return tr("All universes");
    else
    {
        Universe *uni = m_ioMap->universe(universeId);
        if (uni != nullptr)
            return uni->name();
    }

    return QString();
}

QVariant InputOutputManager::universesListModel() const
{
    QVariantList universesList;

    QVariantMap allMap;
    allMap.insert("mLabel", tr("All universes"));
    allMap.insert("mValue", (int)Universe::invalid());
    universesList.append(allMap);

    for (Universe *uni : m_ioMap->universes())
    {
        QVariantMap uniMap;
        uniMap.insert("mLabel", uni->name());
        uniMap.insert("mValue", uni->id());
        universesList.append(uniMap);
    }

    return QVariant::fromValue(universesList);
}

int InputOutputManager::selectedIndex() const
{
    return m_selectedUniverseIndex;
}

void InputOutputManager::setSelectedIndex(int index)
{
    if (index == m_selectedUniverseIndex)
        return;

    m_selectedUniverseIndex = index;

    emit selectedIndexChanged();
    emit inputCanConfigureChanged();
    emit outputCanConfigureChanged();
}

void InputOutputManager::addUniverse()
{
    m_ioMap->addUniverse();
    m_ioMap->startUniverses();

    quint32 uniID = m_ioMap->universes().last()->id();
    Tardis::instance()->enqueueAction(Tardis::IOAddUniverse, uniID, QVariant(),
                                      Tardis::instance()->actionToByteArray(Tardis::IOAddUniverse, uniID));

    emit universesChanged();
    emit universeNamesChanged();
}

void InputOutputManager::removeLastUniverse()
{
    if (m_selectedUniverseIndex < 0)
        return;

    int index = m_selectedUniverseIndex;

    m_selectedUniverseIndex = -1;
    emit selectedIndexChanged();

    // Check if the universe is patched
    if (m_ioMap->isUniversePatched(index) == true)
    {
        // Show popup ?
    }

    // Check if there are fixtures using this universe
    quint32 uniID = m_ioMap->getUniverseID(index);
    if (uniID == m_ioMap->invalidUniverse())
        return;

    MonitorProperties *mProps = m_doc->monitorProperties();

    for (Fixture *fixture : m_doc->fixtures())
    {
        if (fixture->universe() != uniID)
            continue;

        for (quint32 subID : mProps->fixtureIDList(fixture->id()))
        {
            quint16 headIndex = mProps->fixtureHeadIndex(subID);
            quint16 linkedIndex = mProps->fixtureLinkedIndex(subID);

            // delete the fixture monitor properties
            Tardis::instance()->enqueueAction(Tardis::FixtureSetPosition, fixture->id(),
                                              QVariant(mProps->fixturePosition(fixture->id(), headIndex, linkedIndex)),
                                              QVariant());
        }
        // delete the fixture
        Tardis::instance()->enqueueAction(Tardis::FixtureDelete, fixture->id(),
                                          Tardis::instance()->actionToByteArray(Tardis::FixtureDelete, fixture->id()),
                                          QVariant());
        m_doc->deleteFixture(fixture->id());
        mProps->removeFixture(fixture->id());
    }

    Tardis::instance()->enqueueAction(Tardis::IORemoveUniverse, index,
                                      Tardis::instance()->actionToByteArray(Tardis::IORemoveUniverse, index),
                                      QVariant());

    m_ioMap->removeUniverse(index);

    emit universesChanged();
    emit universeNamesChanged();
}

int InputOutputManager::universesCount()
{
    return m_ioMap->universesCount();
}

bool InputOutputManager::blackout() const
{
    return m_blackout;
}

void InputOutputManager::setBlackout(bool blackout)
{
    if (m_blackout == blackout)
        return;

    m_blackout = blackout;
    m_ioMap->setBlackout(blackout);

    emit blackoutChanged(m_blackout);
}

/*********************************************************************
 * Audio IO
 *********************************************************************/

QVariant InputOutputManager::audioInputDevice()
{
    QSettings settings;
    QString devName;
    QVariant var = settings.value(SETTINGS_AUDIO_INPUT_DEVICE);
    if (var.isValid() == true)
        devName = var.toString();

    if (var.isValid() == false || devName.isEmpty())
    {
        QVariantMap devMap;
        devMap.insert("name", tr("Default device"));
        devMap.insert("privateName", "__qlcplusdefault__");
        return QVariant::fromValue(devMap);
    }

    QList<AudioDeviceInfo> devList = m_doc->audioPluginCache()->audioDevicesList();
    foreach (AudioDeviceInfo info, devList)
    {
        if (info.capabilities & AUDIO_CAP_INPUT &&
            info.deviceName == devName)
        {
            QVariantMap devMap;
            devMap.insert("name", info.deviceName);
            devMap.insert("privateName", info.privateName);
            return QVariant::fromValue(devMap);
        }
    }

    return QVariant();
}

QVariant InputOutputManager::audioOutputDevice()
{
    QSettings settings;
    QString devName;
    QVariant var = settings.value(SETTINGS_AUDIO_OUTPUT_DEVICE);
    if (var.isValid() == true)
        devName = var.toString();

    if (var.isValid() == false || devName.isEmpty())
    {
        QVariantMap devMap;
        devMap.insert("name", tr("Default device"));
        devMap.insert("privateName", "__qlcplusdefault__");
        return QVariant::fromValue(devMap);
    }

    QList<AudioDeviceInfo> devList = m_doc->audioPluginCache()->audioDevicesList();
    foreach (AudioDeviceInfo info, devList)
    {
        if (info.capabilities & AUDIO_CAP_OUTPUT &&
            info.deviceName == devName)
        {
            QVariantMap devMap;
            devMap.insert("name", info.deviceName);
            devMap.insert("privateName", info.privateName);
            return QVariant::fromValue(devMap);
        }
    }

    return QVariant();
}

QVariant InputOutputManager::audioInputSources() const
{
    QSettings settings;
    QVariantList inputSources;
    QList<AudioDeviceInfo> devList = m_doc->audioPluginCache()->audioDevicesList();
    QString currDevice = settings.value(SETTINGS_AUDIO_INPUT_DEVICE).toString();

    QVariantMap defAudioMap;
    defAudioMap.insert("mLabel", tr("Default device"));
    defAudioMap.insert("mValue", -1);
    defAudioMap.insert("privateName", "__qlcplusdefault__");
    inputSources.append(defAudioMap);

    int i = 0;
    for (AudioDeviceInfo &info : devList)
    {
        if (info.capabilities & AUDIO_CAP_INPUT)
        {
            if (info.privateName == currDevice)
                continue;

            QVariantMap devMap;
            devMap.insert("mLabel", info.deviceName);
            devMap.insert("mValue", i);
            devMap.insert("privateName", info.privateName);
            inputSources.append(devMap);
        }
        i++;
    }

    return QVariant::fromValue(inputSources);
}

QVariant InputOutputManager::audioOutputSources() const
{
    QSettings settings;
    QVariantList outputSources;
    QList<AudioDeviceInfo> devList = m_doc->audioPluginCache()->audioDevicesList();
    QString currDevice = settings.value(SETTINGS_AUDIO_OUTPUT_DEVICE).toString();

    QVariantMap defAudioMap;
    defAudioMap.insert("mLabel", tr("Default device"));
    defAudioMap.insert("mValue", -1);
    defAudioMap.insert("privateName", "__qlcplusdefault__");
    outputSources.append(defAudioMap);

    int i = 0;
    for (AudioDeviceInfo &info : devList)
    {
        if (info.capabilities & AUDIO_CAP_OUTPUT)
        {
            if (info.privateName == currDevice)
                continue;

            QVariantMap devMap;
            devMap.insert("mLabel", info.deviceName);
            devMap.insert("mValue", i);
            devMap.insert("privateName", info.privateName);
            outputSources.append(devMap);
        }
        i++;
    }

    return QVariant::fromValue(outputSources);
}

void InputOutputManager::setAudioInput(QString privateName)
{
    QSettings settings;
    if (privateName == "__qlcplusdefault__")
        settings.remove(SETTINGS_AUDIO_INPUT_DEVICE);
    else
        settings.setValue(SETTINGS_AUDIO_INPUT_DEVICE, privateName);
    m_doc->destroyAudioCapture();
    emit audioInputSourcesChanged();
    emit audioInputDeviceChanged();
}

void InputOutputManager::setAudioOutput(QString privateName)
{
    QSettings settings;
    if (privateName == "__qlcplusdefault__")
        settings.remove(SETTINGS_AUDIO_OUTPUT_DEVICE);
    else
        settings.setValue(SETTINGS_AUDIO_OUTPUT_DEVICE, privateName);
    emit audioOutputSourcesChanged();
    emit audioOutputDeviceChanged();
}

int InputOutputManager::audioInputSampleRate() const
{
    QSettings settings;
    return settings.value(SETTINGS_AUDIO_INPUT_SRATE, AUDIO_DEFAULT_SAMPLE_RATE).toInt();
}

void InputOutputManager::setAudioInputSampleRate(int sampleRate)
{
    if (sampleRate == audioInputSampleRate())
        return;

    QSettings settings;
    if (sampleRate == AUDIO_DEFAULT_SAMPLE_RATE)
        settings.remove(SETTINGS_AUDIO_INPUT_SRATE);
    else
        settings.setValue(SETTINGS_AUDIO_INPUT_SRATE, sampleRate);

    enableAudioInputPreview(false);
    m_doc->destroyAudioCapture();
    emit audioInputSampleRateChanged();
}

int InputOutputManager::audioInputChannels() const
{
    QSettings settings;
    return settings.value(SETTINGS_AUDIO_INPUT_CHANNELS, AUDIO_DEFAULT_CHANNELS).toInt();
}

void InputOutputManager::setAudioInputChannels(int channels)
{
    if (channels == audioInputChannels())
        return;

    QSettings settings;
    if (channels == AUDIO_DEFAULT_CHANNELS)
        settings.remove(SETTINGS_AUDIO_INPUT_CHANNELS);
    else
        settings.setValue(SETTINGS_AUDIO_INPUT_CHANNELS, channels);

    enableAudioInputPreview(false);
    m_doc->destroyAudioCapture();
    emit audioInputChannelsChanged();
}

int InputOutputManager::audioOutputBuffer() const
{
    QSettings settings;
    return settings.value(SETTINGS_AUDIO_OUTPUT_BUFFER, DEFAULT_AUDIO_OUTPUT_BUFFER_MS).toInt();
}

void InputOutputManager::setAudioOutputBuffer(int bufferMs)
{
    if (bufferMs == audioOutputBuffer())
        return;

    QSettings settings;
    if (bufferMs == DEFAULT_AUDIO_OUTPUT_BUFFER_MS)
        settings.remove(SETTINGS_AUDIO_OUTPUT_BUFFER);
    else
        settings.setValue(SETTINGS_AUDIO_OUTPUT_BUFFER, bufferMs);

    emit audioOutputBufferChanged();
}

int InputOutputManager::audioInputLevel() const
{
    return m_audioInputLevel;
}

void InputOutputManager::enableAudioInputPreview(bool enable)
{
    QSharedPointer<AudioCapture> capture(m_doc->audioInputCapture());
    m_inputCapture = capture.data();

    if (m_inputCapture == nullptr)
        return;

    if (enable == true)
    {
        connect(m_inputCapture, SIGNAL(dataProcessed(double*,int,double,quint32)),
                this, SLOT(slotAudioInputLevelChanged(double*,int,double,quint32)));
        m_inputCapture->registerBandsNumber(FREQ_SUBBANDS_DEFAULT_NUMBER);
    }
    else
    {
        m_inputCapture->unregisterBandsNumber(FREQ_SUBBANDS_DEFAULT_NUMBER);
        disconnect(m_inputCapture, SIGNAL(dataProcessed(double*,int,double,quint32)),
                   this, SLOT(slotAudioInputLevelChanged(double*,int,double,quint32)));

        m_audioInputLevel = 0;
        emit audioInputLevelChanged();
    }
}

void InputOutputManager::slotAudioInputLevelChanged(double *spectrumBands, int size, double maxMagnitude, quint32 power)
{
    Q_UNUSED(spectrumBands)
    Q_UNUSED(size)
    Q_UNUSED(maxMagnitude)

    m_audioInputLevel = int(power);
    emit audioInputLevelChanged();
}

/*********************************************************************
 * IO Patches
 *********************************************************************/

QVariant InputOutputManager::universeInputSources(int universe)
{
    QVariantList inputSources;
    QString currPlugin;
    int currLine = -1;
    InputPatch *ip = m_ioMap->inputPatch(universe);
    if (ip != nullptr)
    {
        currPlugin = ip->pluginName();
        currLine = ip->input();
    }

    foreach (QString pluginName,  m_ioMap->inputPluginNames())
    {
        QLCIOPlugin *plugin = m_doc->ioPluginCache()->plugin(pluginName);
        int i = 0;
        foreach (QString pLine, m_ioMap->pluginInputs(pluginName))
        {
            if (pluginName == currPlugin && i == currLine)
            {
                i++;
                continue;
            }
            quint32 uni = m_ioMap->inputMapping(pluginName, i);
            if (uni == InputOutputMap::invalidUniverse() ||
               (uni == (quint32)universe || plugin->capabilities() & QLCIOPlugin::Infinite))
            {
                QVariantMap lineMap;
                lineMap.insert("universe", universe);
                lineMap.insert("name", pLine);
                lineMap.insert("line", i);
                lineMap.insert("plugin", pluginName);
                inputSources.append(lineMap);
            }
            i++;
        }
    }

    return QVariant::fromValue(inputSources);
}

QVariant InputOutputManager::universeOutputSources(int universe)
{
    QVariantList outputSources;
    QString currPlugin;
    int currLine = -1;
    OutputPatch *op = m_ioMap->outputPatch(universe);
    if (op != nullptr)
    {
        currPlugin = op->pluginName();
        currLine = op->output();
    }

    foreach (QString pluginName,  m_ioMap->outputPluginNames())
    {
        QLCIOPlugin *plugin = m_doc->ioPluginCache()->plugin(pluginName);
        int i = 0;
        foreach (QString pLine, m_ioMap->pluginOutputs(pluginName))
        {
            if (pluginName == currPlugin && i == currLine)
            {
                i++;
                continue;
            }
            quint32 uni = m_ioMap->outputMapping(pluginName, i);
            if (uni == InputOutputMap::invalidUniverse() ||
               (uni == (quint32)universe || plugin->capabilities() & QLCIOPlugin::Infinite))
            {
                QVariantMap lineMap;
                lineMap.insert("universe", universe);
                lineMap.insert("name", pLine);
                lineMap.insert("line", i);
                lineMap.insert("plugin", pluginName);
                outputSources.append(lineMap);
            }
            i++;
        }
    }

    return QVariant::fromValue(outputSources);
}

QVariant InputOutputManager::universeFeedbackSources(int universe)
{
    QVariantList feedbackSources;

    InputPatch *ip = m_ioMap->inputPatch(universe);
    if (ip == nullptr)
        return QVariant::fromValue(feedbackSources);

    QString pluginName = ip->pluginName();

    QString currPlugin;
    int currLine = -1;
    OutputPatch *fp = m_ioMap->feedbackPatch(universe);
    if (fp != nullptr)
    {
        currPlugin = fp->pluginName();
        currLine = fp->output();
    }

    QLCIOPlugin *plugin = m_doc->ioPluginCache()->plugin(pluginName);
    int i = 0;
    foreach (QString pLine, m_ioMap->pluginOutputs(pluginName))
    {
        quint32 uni = m_ioMap->outputMapping(pluginName, i);
        if (uni == InputOutputMap::invalidUniverse() ||
           (uni == (quint32)universe || (plugin && plugin->capabilities() & QLCIOPlugin::Infinite)))
        {
            QVariantMap lineMap;
            lineMap.insert("universe", universe);
            lineMap.insert("name", pLine);
            lineMap.insert("line", i);
            lineMap.insert("plugin", pluginName);
            lineMap.insert("checked", (pluginName == currPlugin && i == currLine) ? true : false);
            feedbackSources.append(lineMap);
        }
        i++;
    }

    return QVariant::fromValue(feedbackSources);
}

void InputOutputManager::setOutputPatch(int universe, QString plugin, QString line, int index)
{
    m_ioMap->setOutputPatch(universe, plugin, "", "", line.toUInt(), false, index);
    m_doc->setModified();
    emit outputCanConfigureChanged();
}

void InputOutputManager::removeOutputPatch(int universe, int index)
{
    m_ioMap->setOutputPatch(universe, KOutputNone, "", "", QLCIOPlugin::invalidLine(), false, index);
    m_doc->setModified();
    emit outputCanConfigureChanged();
}

void InputOutputManager::addInputPatch(int universe, QString plugin, QString line)
{
    m_ioMap->setInputPatch(universe, plugin, "", "", line.toUInt());
    checkTimeCodeSource();
    m_doc->setModified();
    emit inputCanConfigureChanged();
}

bool InputOutputManager::setFeedbackPatch(int universe, bool enable)
{
    InputPatch *patch = m_ioMap->inputPatch(universe);

    if (patch == nullptr)
        return false;

    if (enable)
    {
        // find a matching output line
        QString inputName = patch->inputName();
        int i = 0;
        bool found = false;

        for (QString &pLine : m_ioMap->pluginOutputs(patch->pluginName()))
        {
            if (pLine == inputName)
            {
                m_ioMap->setOutputPatch(universe, patch->pluginName(), "", "", i, true);
                m_doc->setModified();
                found = true;
                break;
            }
            i++;
        }
        return found;
    }
    else
    {
        m_ioMap->setOutputPatch(universe, KInputNone, "", "", QLCIOPlugin::invalidLine(), true);
        m_doc->setModified();
    }
    return true;
}

void InputOutputManager::setFeedbackLine(int universe, QString plugin, int line)
{
    m_ioMap->setOutputPatch(universe, plugin, "", "", (quint32)line, true);
    m_doc->setModified();
}

void InputOutputManager::removeInputPatch(int universe)
{
    m_ioMap->setInputPatch(universe, KInputNone, "", "", QLCIOPlugin::invalidLine());
    checkTimeCodeSource();
    if (m_ioMap->feedbackPatch(universe) != nullptr)
        m_ioMap->setOutputPatch(universe, KOutputNone, "", "", QLCIOPlugin::invalidLine(), true);
    m_doc->setModified();
    emit inputCanConfigureChanged();
}

void InputOutputManager::setInputProfile(int universe, QString profileName)
{
    m_ioMap->setInputProfile(universe, profileName);
    m_doc->setModified();
}

void InputOutputManager::configurePlugin(bool input)
{
    if (m_selectedUniverseIndex == -1)
        return;

    if (input)
    {
        InputPatch *patch = m_ioMap->inputPatch(m_selectedUniverseIndex);

        if (patch == nullptr || patch->plugin() == nullptr)
            return;

        m_ioMap->configurePlugin(patch->plugin()->name());
    }
    else
    {
        // an output universe can have multiple patches, so open the
        // configuration dialog of every patched plugin, once each
        QStringList configured;

        for (int i = 0; i < m_ioMap->outputPatchesCount(m_selectedUniverseIndex); i++)
        {
            OutputPatch *patch = m_ioMap->outputPatch(m_selectedUniverseIndex, i);

            if (patch == nullptr || patch->plugin() == nullptr)
                continue;

            QString pluginName = patch->plugin()->name();

            if (configured.contains(pluginName))
                continue;

            configured.append(pluginName);
            m_ioMap->configurePlugin(pluginName);
        }
    }
}

bool InputOutputManager::inputCanConfigure() const
{
    if (m_selectedUniverseIndex == -1)
        return false;

    InputPatch *patch = m_ioMap->inputPatch(m_selectedUniverseIndex);

    if (patch == nullptr || patch->plugin() == nullptr)
        return false;

    return patch->plugin()->canConfigure();
}

bool InputOutputManager::outputCanConfigure() const
{
    if (m_selectedUniverseIndex == -1)
        return false;

    for (int i = 0; i < m_ioMap->outputPatchesCount(m_selectedUniverseIndex); i++)
    {
        OutputPatch *patch = m_ioMap->outputPatch(m_selectedUniverseIndex, i);

        if (patch == nullptr || patch->plugin() == nullptr)
            continue;

        if (patch->plugin()->canConfigure())
            return true;
    }

    return false;
}

int InputOutputManager::outputPatchesCount(int universe) const
{
    return m_ioMap->outputPatchesCount(universe);
}

/*********************************************************************
 * Input Profiles
 *********************************************************************/

QString InputOutputManager::profileUserFolder()
{
    return m_ioMap->userProfileDirectory().absolutePath();
}

void InputOutputManager::createInputProfile()
{
    finishInputProfile();
    m_editProfile = new QLCInputProfile();
    m_profileEditor = new InputProfileEditor(m_editProfile, m_doc);
    view()->rootContext()->setContextProperty("profileEditor", m_profileEditor);
}

bool InputOutputManager::editInputProfile(QString name)
{
    QLCInputProfile *ip = m_ioMap->profile(name);
    if (ip == nullptr)
        return false;

    finishInputProfile();
    m_editProfile = ip->createCopy();

    qDebug() << "Profile TYPE:" << m_editProfile->type();

    m_profileEditor = new InputProfileEditor(m_editProfile, m_doc);
    view()->rootContext()->setContextProperty("profileEditor", m_profileEditor);

    qDebug() << "Edit profile" << ip->path();

    return true;
}

bool InputOutputManager::saveInputProfile()
{
    if (m_editProfile == nullptr)
        return false;

    QDir dir(InputOutputMap::userProfileDirectory());
    QString absPath = QString("%1/%2-%3%4").arg(dir.absolutePath())
                       .arg(m_editProfile->manufacturer())
                       .arg(m_editProfile->model())
                       .arg(KExtInputProfile);

    bool profileExists = QFileInfo::exists(absPath);

    if (m_editProfile->saveXML(absPath) == false)
        return false;

    if (m_profileEditor != nullptr)
        m_profileEditor->setModified(false);

    if (profileExists == false)
    {
        // Keep InputOutputMap ownership separate from the editor's working copy.
        if (m_doc->inputOutputMap()->profile(m_editProfile->name()) == nullptr)
            m_doc->inputOutputMap()->addProfile(m_editProfile->createCopy());
    }

    return true;
}

void InputOutputManager::finishInputProfile()
{
    if (m_editProfile != nullptr)
    {
        delete m_editProfile;
        m_editProfile = nullptr;
    }

    if (m_profileEditor != nullptr)
    {
        view()->rootContext()->setContextProperty("profileEditor", nullptr);
        delete m_profileEditor;
        m_profileEditor = nullptr;
    }
}

bool InputOutputManager::removeInputProfile(QString name)
{
    QLCInputProfile *profile = m_ioMap->profile(name);
    if (profile == nullptr)
        return false;

    QFile file(profile->path());
    if (file.remove() == true)
    {
        m_ioMap->removeProfile(name);
        return true;
    }

    qDebug() << "Failed to remove input profile" << profile->path();

    return false;
}

QVariant InputOutputManager::universeInputProfiles(int universe)
{
    QVariantList profilesList;
    QStringList profileNames = m_ioMap->profileNames();
    profileNames.sort(Qt::CaseInsensitive);
    QDir pSysPath = m_ioMap->systemProfileDirectory();

    foreach (QString name, profileNames)
    {
        QLCInputProfile *ip = m_ioMap->profile(name);
        if (ip != nullptr)
        {
            QString type = ip->typeToString(ip->type());
            QVariantMap profileMap;
            profileMap.insert("universe", universe);
            profileMap.insert("name", name);
            profileMap.insert("line", name);
            profileMap.insert("plugin", type);
            if (ip->path().startsWith(pSysPath.absolutePath()))
                profileMap.insert("isUser", false);
            else
                profileMap.insert("isUser", true);
            profilesList.append(profileMap);
        }
    }

    return QVariant::fromValue(profilesList);
}

/*********************************************************************
 * Beats
 *********************************************************************/

QVariant InputOutputManager::beatGeneratorsList()
{
    QVariantList genList;

    // add a default entry to disable the beat system
    QVariantMap disableMap;
    disableMap.insert("type", "OFF");
    disableMap.insert("name", tr("Disabled"));
    disableMap.insert("uni", 0);
    disableMap.insert("line", 0);
    disableMap.insert("privateName", "");
    genList.append(disableMap);

    // add a default entry to enable MasterTimer beats generation
    QVariantMap internalMap;
    internalMap.insert("type", "INTERNAL");
    internalMap.insert("name", tr("Internal generator"));
    internalMap.insert("uni", 0);
    internalMap.insert("line", 0);
    internalMap.insert("privateName", "");
    genList.append(internalMap);

    // add Ableton Link, if the service plugin is available
    if (m_ioMap->linkAvailable())
    {
        QVariantMap linkMap;
        linkMap.insert("type", "LINK");
        linkMap.insert("name", tr("Ableton Link"));
        linkMap.insert("uni", 0);
        linkMap.insert("line", 0);
        linkMap.insert("privateName", "");
        genList.append(linkMap);
    }

    // add the currently open input devices that support beats
    foreach (Universe *uni, m_ioMap->universes())
    {
        InputPatch *ip = uni->inputPatch();
        if (ip == nullptr || (ip->plugin()->capabilities() & QLCIOPlugin::Beats) == 0)
            continue;

        QVariantMap pluginMap;
        pluginMap.insert("type", "PLUGIN");
        pluginMap.insert("name", ip->inputName());
        pluginMap.insert("uni", uni->id());
        pluginMap.insert("line", ip->input());
        pluginMap.insert("privateName", ip->pluginName());
        genList.append(pluginMap);
    }

    // add the currently selected audio input device
    QSettings settings;
    QString devName;
    QVariant var = settings.value(SETTINGS_AUDIO_INPUT_DEVICE);
    if (var.isValid() == true)
        devName = var.toString();

    if (var.isValid() == false || devName.isEmpty())
    {
        QVariantMap audioInMap;
        audioInMap.insert("type", "AUDIO");
        audioInMap.insert("name", tr("Default device"));
        audioInMap.insert("uni", 0);
        audioInMap.insert("line", 0);
        audioInMap.insert("privateName", "__qlcplusdefault__");
        genList.append(audioInMap);
    }
    else
    {
        QList<AudioDeviceInfo> devList = m_doc->audioPluginCache()->audioDevicesList();
        foreach (AudioDeviceInfo info, devList)
        {
            if (info.capabilities & AUDIO_CAP_INPUT &&
                info.deviceName == devName)
            {
                QVariantMap audioInMap;
                audioInMap.insert("type", "AUDIO");
                audioInMap.insert("name", info.deviceName);
                audioInMap.insert("uni", 0);
                audioInMap.insert("line", 0);
                audioInMap.insert("privateName", info.privateName);
                genList.append(audioInMap);
            }
        }
    }

    return QVariant::fromValue(genList);
}

QString InputOutputManager::beatType() const
{
    return m_beatType;
}

void InputOutputManager::setBeatType(QString beatType)
{
    if (m_beatType == beatType)
        return;

    m_beatType = beatType;

    qDebug() << "[InputOutputManager] Setting beat type:" << m_beatType;

    if (m_beatType == "INTERNAL")
        m_ioMap->setBeatGeneratorType(InputOutputMap::Internal);
    else if (m_beatType == "PLUGIN")
        m_ioMap->setBeatGeneratorType(InputOutputMap::Plugin);
    else if (m_beatType == "AUDIO")
        m_ioMap->setBeatGeneratorType(InputOutputMap::Audio);
    else if (m_beatType == "LINK")
        m_ioMap->setBeatGeneratorType(InputOutputMap::Link);
    else
        m_ioMap->setBeatGeneratorType(InputOutputMap::Disabled);

    setBpmNumber(m_ioMap->bpmNumber());

    emit beatTypeChanged(beatType);
}

void InputOutputManager::slotBeatTypeChanged()
{
    switch(m_ioMap->beatGeneratorType())
    {
        case InputOutputMap::Internal: m_beatType = "INTERNAL"; break;
        case InputOutputMap::Plugin: m_beatType = "PLUGIN"; break;
        case InputOutputMap::Audio: m_beatType = "AUDIO"; break;
        case InputOutputMap::Link: m_beatType = "LINK"; break;
        case InputOutputMap::Disabled:
        default:
            m_beatType = "OFF";
        break;
    }
    emit beatTypeChanged(m_beatType);
    emit bpmNumberChanged(m_ioMap->bpmNumber());
}

int InputOutputManager::bpmNumber() const
{
    return m_ioMap->bpmNumber();
}

void InputOutputManager::setBpmNumber(int bpmNumber)
{
    if (m_ioMap->bpmNumber() == bpmNumber)
        return;

    m_ioMap->setBpmNumber(bpmNumber);
    emit bpmNumberChanged(bpmNumber);
}

int InputOutputManager::linkPeers() const
{
    return m_ioMap->linkPeers();
}

int InputOutputManager::beatsPerBar() const
{
    return m_doc->masterTimer()->beatsPerBar();
}

void InputOutputManager::setBeatsPerBar(int beats)
{
    if (beats < 1 || beats == beatsPerBar())
        return;

    m_doc->masterTimer()->setBeatsPerBar(beats);
    m_doc->setModified();
    emit beatsPerBarChanged();
}

int InputOutputManager::latencyOffset() const
{
    return m_doc->masterTimer()->latencyOffset();
}

void InputOutputManager::setLatencyOffset(int ms)
{
    if (ms == latencyOffset())
        return;

    m_doc->masterTimer()->setLatencyOffset(ms);
    emit latencyOffsetChanged();
}

int InputOutputManager::launchQuantize() const
{
    return m_doc->masterTimer()->launchQuantize();
}

void InputOutputManager::setLaunchQuantize(int quantize)
{
    if (quantize == launchQuantize())
        return;

    m_doc->masterTimer()->setLaunchQuantize(MasterTimer::LaunchQuantize(quantize));
    m_doc->setModified();
    emit launchQuantizeChanged();
}

QString InputOutputManager::timeCodeSource() const
{
    return m_ioMap->timeCodeSource();
}

void InputOutputManager::setTimeCodeSource(QString source)
{
    if (source == timeCodeSource())
        return;

    m_ioMap->setTimeCodeSource(source);
    m_doc->setModified();
}

QStringList InputOutputManager::timeCodeSources() const
{
    return m_ioMap->timeCodeSources();
}

void InputOutputManager::checkTimeCodeSource()
{
    if (timeCodeSource().isEmpty())
        return;

    for (Universe *uni : m_ioMap->universes())
    {
        if (uni->inputPatch() != nullptr && uni->inputPatch()->pluginName() == timeCodeSource())
            return;
    }

    m_ioMap->setTimeCodeSource(QString());
}

int InputOutputManager::beatInBar() const
{
    // called on a beat: round to the nearest beat, since the position
    // can be slightly before or after it
    return qRound(m_doc->masterTimer()->barPhase()) % beatsPerBar();
}

