/*
  Q Light Controller Plus
  editorview.cpp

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

#include <QQmlEngine>

#include "qlcfixturemode.h"
#include "qlcfixturedef.h"
#include "qlccapability.h"

#include "channeledit.h"
#include "aliasedit.h"
#include "editorview.h"
#include "listmodel.h"
#include "qlcfile.h"

EditorView::EditorView(QQuickView *view, int id, QLCFixtureDef *fixtureDef, QObject *parent)
    : QObject(parent)
    , m_view(view)
    , m_id(id)
    , m_channelEdit(nullptr)
    , m_modeEdit(nullptr)
    , m_aliasEdit(nullptr)
    , m_isModified(false)
{
    m_fixtureDef = new QLCFixtureDef(fixtureDef);

    m_globalPhy = new PhysicalEdit(m_fixtureDef->physical(), this);
    connect(m_globalPhy, SIGNAL(changed()), this, SLOT(setModified()));

    m_fileName = fixtureDef->definitionSourceFile();
    qDebug() << "Editing fixture on file:" << m_fileName;

    m_channelList = new ListModel(this);
    QStringList chRoles;
    chRoles << "cRef" << "isSelected";
    m_channelList->setRoleNames(chRoles);

    updateChannelList();

    m_modeList = new ListModel(this);
    QStringList modeRoles;
    modeRoles << "name" << "channels" << "heads" << "isSelected";
    m_modeList->setRoleNames(modeRoles);

    updateModeList();

    m_aliasList = new ListModel(this);
    QStringList aliasRoles;
    aliasRoles << "cRef" << "capIndex" << "label" << "aliasCount" << "isSelected";
    m_aliasList->setRoleNames(aliasRoles);

    updateAliasList();
}

EditorView::~EditorView()
{
    delete m_channelList;
    delete m_globalPhy;

    dismissChannelEditor();
    dismissModeEditor();
    dismissAliasEditor();
}

int EditorView::id() const
{
    return m_id;
}

QLCFixtureDef *EditorView::fixtureDefinition()
{
    return m_fixtureDef;
}

bool EditorView::isUser() const
{
    return m_fixtureDef->isUser();
}

void EditorView::remapFilename(QString userFolder)
{
    if (!isUser())
    {
        const QString file = QFileInfo(m_fileName).fileName();
        m_fileName = QDir(userFolder).filePath(file);
        m_fixtureDef->setIsUser(true);
        m_fixtureDef->setDefinitionSourceFile(m_fileName);
        qDebug() << "Definition name remapped to" << m_fileName;
    }
}

int EditorView::productType() const
{
    return int(m_fixtureDef->type());
}

void EditorView::setProductType(int type)
{
    if (m_fixtureDef->type() == type)
        return;

    m_fixtureDef->setType(QLCFixtureDef::FixtureType(type));
    emit productTypeChanged(type);
    setModified(true);
}

QString EditorView::manufacturer() const
{
    return m_fixtureDef->manufacturer();
}

void EditorView::setManufacturer(QString manufacturer)
{
    if (m_fixtureDef->manufacturer() == manufacturer)
        return;

    m_fixtureDef->setManufacturer(manufacturer);
    emit manufacturerChanged(manufacturer);
    setModified(true);
}

QString EditorView::model() const
{
    return m_fixtureDef->model();
}

void EditorView::setModel(QString model)
{
    if (m_fixtureDef->model() == model)
        return;

    m_fixtureDef->setModel(model);
    emit modelChanged(model);
    setModified(true);
}

QString EditorView::author() const
{
    return m_fixtureDef->author();
}

void EditorView::setAuthor(QString author)
{
    if (m_fixtureDef->author() == author)
        return;

    m_fixtureDef->setAuthor(author);
    emit authorChanged(author);
    setModified(true);
}

PhysicalEdit *EditorView::globalPhysical()
{
    return m_globalPhy;
}

/************************************************************************
 * Channels
 ************************************************************************/

void EditorView::updateChannelList()
{
    m_channelList->clear();

    for (QLCChannel *channel : m_fixtureDef->channels())
    {
        QVariantMap chanMap;
        chanMap.insert("cRef", QVariant::fromValue(channel));
        chanMap.insert("isSelected", false);
        m_channelList->addDataMap(chanMap);
    }

    emit channelsChanged();
}

void EditorView::dismissChannelEditor()
{
    if (m_channelEdit == nullptr)
        return;

    disconnect(m_channelEdit, SIGNAL(channelChanged()), this, SLOT(setModified()));
    disconnect(m_channelEdit, SIGNAL(capabilitiesChanged()), this, SLOT(setModified()));
    disconnect(m_channelEdit, &ChannelEdit::capabilitiesChanged, this, &EditorView::updateAliasList);
    delete m_channelEdit;
    m_channelEdit = nullptr;
}

QVariant EditorView::channels() const
{
    return QVariant::fromValue(m_channelList);
}

ChannelEdit *EditorView::requestChannelEditor(QString name)
{
    dismissModeEditor();
    dismissAliasEditor();
    dismissChannelEditor();

    QLCChannel *ch = m_fixtureDef->channel(name);
    if (ch == nullptr)
    {
        ch = new QLCChannel();
        ch->setName(tr("New channel %1").arg(m_fixtureDef->channels().count() + 1));
        m_fixtureDef->addChannel(ch);
        updateChannelList();
        setModified(true);
    }
    QQmlEngine::setObjectOwnership(ch, QQmlEngine::CppOwnership);

    m_channelEdit = new ChannelEdit(ch);
    QQmlEngine::setObjectOwnership(m_channelEdit, QQmlEngine::CppOwnership);
    connect(m_channelEdit, SIGNAL(channelChanged()), this, SLOT(setModified()));
    connect(m_channelEdit, SIGNAL(capabilitiesChanged()), this, SLOT(setModified()));
    // capability preset changes may add/remove alias capabilities
    connect(m_channelEdit, &ChannelEdit::capabilitiesChanged, this, &EditorView::updateAliasList);
    return m_channelEdit;
}

void EditorView::addPresetChannel(QString name, int group)
{
    QLCChannel *channel = new QLCChannel();
    channel->setName(name);
    if (group > QLCChannel::Nothing)
    {
        channel->setGroup(QLCChannel::Intensity);
        channel->setColour(QLCChannel::PrimaryColour(group));

        switch (QLCChannel::PrimaryColour(group))
        {
            case QLCChannel::Red:
                channel->setPreset(QLCChannel::IntensityRed);
            break;
            case QLCChannel::Green:
                channel->setPreset(QLCChannel::IntensityGreen);
            break;
            case QLCChannel::Blue:
                channel->setPreset(QLCChannel::IntensityBlue);
            break;
            case QLCChannel::White:
                channel->setPreset(QLCChannel::IntensityWhite);
            break;
            case QLCChannel::Amber:
                channel->setPreset(QLCChannel::IntensityAmber);
            break;
            case QLCChannel::UV:
                channel->setPreset(QLCChannel::IntensityUV);
            break;
            case QLCChannel::Lime:
                channel->setPreset(QLCChannel::IntensityLime);
            break;
            case QLCChannel::Indigo:
                channel->setPreset(QLCChannel::IntensityIndigo);
            break;
            default:
            break;
        }
    }
    else
    {
        channel->setGroup(QLCChannel::Group(group));

        switch (QLCChannel::Group(group))
        {
            case QLCChannel::Intensity:
                channel->setPreset(QLCChannel::IntensityDimmer);
            break;
            case QLCChannel::Pan:
                channel->setPreset(QLCChannel::PositionPan);
            break;
            case QLCChannel::Tilt:
                channel->setPreset(QLCChannel::PositionTilt);
            break;
            case QLCChannel::Colour:
                channel->setPreset(QLCChannel::ColorMacro);
            break;
            case QLCChannel::Shutter:
                channel->setPreset(QLCChannel::ShutterStrobeSlowFast);
            break;
            case QLCChannel::Beam:
                channel->setPreset(QLCChannel::NoFunction);
            break;
            case QLCChannel::Effect:
                channel->setPreset(QLCChannel::NoFunction);
            break;
            default:
            break;
        }
    }
    channel->addPresetCapability();
    m_fixtureDef->addChannel(channel);
    updateChannelList();
    setModified(true);
}

bool EditorView::deleteChannel(const QLCChannel *channel)
{
    // TODO: Tardis
    bool res = m_fixtureDef->removeChannel(channel);
    setModified(true);
    // a removed channel may have carried alias capabilities
    updateAliasList();
    return res;
}

bool EditorView::deleteChannels(QVariantList channels)
{
    bool res;
    for (int i = 0; i < channels.count(); i++)
    {
        QLCChannel *channel = channels.at(i).value<QLCChannel*>();
        res = deleteChannel(channel);
        if (res == false)
            return false;
    }
    if (channels.count())
        updateChannelList();

    return true;
}

/************************************************************************
 * Modes
 ************************************************************************/

QVariant EditorView::modes() const
{
    return QVariant::fromValue(m_modeList);
}

ModeEdit *EditorView::requestModeEditor(QString name)
{
    dismissChannelEditor();
    dismissAliasEditor();
    dismissModeEditor();

    QLCFixtureMode *mode = m_fixtureDef->mode(name);
    if (mode == nullptr)
    {
        mode = new QLCFixtureMode(m_fixtureDef);
        mode->setName(tr("New mode"));
        m_fixtureDef->addMode(mode);
        updateModeList();
    }

    m_modeEdit = new ModeEdit(mode);
    connect(m_modeEdit, SIGNAL(nameChanged()), this, SLOT(modeNameChanged()));
    connect(m_modeEdit, SIGNAL(channelsChanged()), this, SLOT(setModified()));
    return m_modeEdit;
}

bool EditorView::deleteMode(QString name)
{
    qDebug() << "Remove mode" << name;
    QLCFixtureMode *mode = m_fixtureDef->mode(name);
    if (mode != nullptr)
    {
        bool ret = m_fixtureDef->removeMode(mode);
        if (ret == true)
        {
            updateModeList();
            return true;
        }
    }

    return false;
}

void EditorView::updateModeList()
{
    m_modeList->clear();

    for (QLCFixtureMode *mode : m_fixtureDef->modes())
    {
        QVariantMap modeMap;
        modeMap.insert("name", mode->name());
        modeMap.insert("channels", mode->channels().count());
        modeMap.insert("heads", mode->heads().count());
        m_modeList->addDataMap(modeMap);
    }

    emit modesChanged();
}

void EditorView::dismissModeEditor()
{
    if (m_modeEdit == nullptr)
        return;

    disconnect(m_modeEdit, SIGNAL(nameChanged()), this, SLOT(modeNameChanged()));
    disconnect(m_modeEdit, SIGNAL(channelsChanged()), this, SLOT(setModified()));
    delete m_modeEdit;
    m_modeEdit = nullptr;
}

void EditorView::modeNameChanged()
{
    setModified(true);
    updateModeList();
    // a mode rename may invalidate alias mode references
    updateAliasList();
}

/************************************************************************
 * Aliases
 ************************************************************************/

QVariant EditorView::aliasCapabilities() const
{
    return QVariant::fromValue(m_aliasList);
}

void EditorView::updateAliasList()
{
    m_aliasList->clear();

    for (QLCChannel *channel : m_fixtureDef->channels())
    {
        const QList<QLCCapability*> caps = channel->capabilities();
        for (int capIndex = 0; capIndex < caps.count(); capIndex++)
        {
            QLCCapability *cap = caps.at(capIndex);
            if (cap->preset() != QLCCapability::Alias)
                continue;

            QVariantMap aliasMap;
            aliasMap.insert("cRef", QVariant::fromValue(channel));
            aliasMap.insert("capIndex", capIndex);
            aliasMap.insert("label", QString("%1 - %2 [%3-%4]")
                                        .arg(channel->name(), cap->name())
                                        .arg(cap->min()).arg(cap->max()));
            aliasMap.insert("aliasCount", cap->aliasList().count());
            aliasMap.insert("isSelected", false);
            m_aliasList->addDataMap(aliasMap);
        }
    }

    emit aliasCapabilitiesChanged();
}

AliasEdit *EditorView::requestAliasEditor(QString channelName, int capIndex)
{
    dismissChannelEditor();
    dismissModeEditor();
    dismissAliasEditor();

    QLCChannel *channel = m_fixtureDef->channel(channelName);
    if (channel == nullptr)
        return nullptr;

    const QList<QLCCapability*> caps = channel->capabilities();
    if (capIndex < 0 || capIndex >= caps.count())
        return nullptr;

    QLCCapability *cap = caps.at(capIndex);
    if (cap->preset() != QLCCapability::Alias)
        return nullptr;

    m_aliasEdit = new AliasEdit(m_fixtureDef, channel, cap);
    QQmlEngine::setObjectOwnership(m_aliasEdit, QQmlEngine::CppOwnership);
    connect(m_aliasEdit, SIGNAL(aliasesModified()), this, SLOT(aliasesModified()));
    return m_aliasEdit;
}

void EditorView::dismissAliasEditor()
{
    if (m_aliasEdit == nullptr)
        return;

    disconnect(m_aliasEdit, SIGNAL(aliasesModified()), this, SLOT(aliasesModified()));
    delete m_aliasEdit;
    m_aliasEdit = nullptr;
}

void EditorView::aliasesModified()
{
    setModified(true);
    // refresh the left column so alias counts stay in sync
    updateAliasList();
}

/*********************************************************************
 * Load & Save
 *********************************************************************/

QString EditorView::checkFixture()
{
    QString errors;

    if (m_fixtureDef->channels().count() == 0)
    {
        errors.append(tr("<li>No channels provided</li>"));
    }
    else
    {
        for (QLCChannel *channel : m_fixtureDef->channels())
        {
            if (channel->capabilities().isEmpty())
                errors.append(tr("<li>No capability provided in channel '%1'</li>").arg(channel->name()));

            for (QLCCapability *cap : channel->capabilities())
            {
                if (cap->name().isEmpty())
                    errors.append(tr("<li>Empty capability description provided in channel '%1'</li>").arg(channel->name()));
            }
        }

        for (QLCFixtureMode *mode : m_fixtureDef->modes())
        {
            if (mode->name().isEmpty())
                errors.append(tr("<li>Empty mode name provided</li>"));

            if (mode->channels().count() == 0)
                errors.append(tr("<li>Mode '%1' has no channels defined</li>").arg(mode->name()));

            quint32 chIndex = 0;
            for (QLCChannel *channel : mode->channels())
            {

                if (mode->channelActsOn(chIndex) == chIndex)
                    errors.append(tr("<li>In mode '%1', channel '%2' cannot act on itself</li>").arg(mode->name(), channel->name()));
                chIndex++;
            }
        }
    }

    if (m_fixtureDef->modes().count() == 0)
        errors.append(tr("<li>No modes provided. Without modes, this fixture will not appear in the list!</li>"));

    return errors;
}

QString EditorView::save()
{
    QString errors;

    if (m_fileName.isEmpty())
        setFilenameFromModel();

    m_fixtureDef->setPhysical(m_globalPhy->physical());

    errors.append(checkFixture());

    QFile::FileError error = m_fixtureDef->saveXML(m_fileName);
    if (error != QFile::NoError)
        return tr("Could not save file! (%1)").arg(QLCFile::errorString(error));

    setModified(false);
    emit definitionSaved(m_fixtureDef);
    return errors;
}

QString EditorView::saveAs(QString path)
{
    QString localFilename = QLCFile::pathFromUrl(path);

    /* Always use the fixture suffix, except for Android content URIs
       (the name is chosen in the system picker) */
    if (!QLCFile::isContentUri(localFilename) && localFilename.right(4) != KExtFixture)
        localFilename += KExtFixture;

    m_fileName = localFilename;

    return save();
}

QString EditorView::fileName()
{
    return m_fileName;
}

void EditorView::setFilenameFromModel()
{
    QString man = m_fixtureDef->manufacturer().replace(" ", "-");
    QString mod = m_fixtureDef->model().replace(" ", "-");
    m_fileName = QString("%1-%2%3").arg(man, mod, KExtFixture);
}

bool EditorView::isModified() const
{
    return m_isModified;
}

void EditorView::setModified(bool modified)
{
    m_isModified = modified;
    emit hasChanged();
}
