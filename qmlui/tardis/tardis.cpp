/*
  Q Light Controller Plus
  tardis.cpp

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

#include <QMutexLocker>
#include <QXmlStreamReader>
#include <QtCore/qbuffer.h>

#include "tardis.h"

#include "networkmanager.h"
#include "virtualconsole.h"
#include "fixturemanager.h"
#include "functionmanager.h"
#include "genericdmxsource.h"
#include "contextmanager.h"
#include "chasereditor.h"
#include "showmanager.h"
#include "mainview2d.h"
#include "mainview3d.h"
#include "simpledesk.h"
#include "collection.h"
#include "rgbmatrix.h"
#include "vccuelist.h"
#include "rgbimage.h"
#include "vcwidget.h"
#include "vcbutton.h"
#include "vcslider.h"
#include "vcspeeddial.h"
#include "vcaudiotriggers.h"
#include "vcanimation.h"
#include "vcxypad.h"
#include "vcclock.h"
#include "universe.h"
#include "vcframe.h"
#include "rgbtext.h"
#include "qlcpalette.h"
#include "chaser.h"
#include "scriptwrapper.h"
#include "sequence.h"
#include "scene.h"
#include "audio.h"
#include "video.h"
#include "show.h"
#include "efx.h"
#include "doc.h"

/* The time in milliseconds to declare an action
 * a duplicate or belonging to a batch of actions */
#define TARDIS_ACTION_INTERTIME     150
/* The maximum number of action a Tardis can hold */
#define TARDIS_MAX_ACTIONS_NUMBER   100

Tardis* Tardis::s_instance = nullptr;

Tardis::Tardis(QQuickView *view, Doc *doc, NetworkManager *netMgr,
               FixtureManager *fxMgr, FunctionManager *funcMgr, ContextManager *ctxMgr, SimpleDesk *sDesk,
               ShowManager *showMgr, VirtualConsole *vc, QObject *parent)
    : QThread(parent)
    , m_running(false)
    , m_view(view)
    , m_doc(doc)
    , m_networkManager(netMgr)
    , m_fixtureManager(fxMgr)
    , m_functionManager(funcMgr)
    , m_contextManager(ctxMgr)
    , m_simpleDesk(sDesk)
    , m_showManager(showMgr)
    , m_virtualConsole(vc)
    , m_historyIndex(-1)
    , m_historyCount(0)
    , m_busy(false)
{
    Q_ASSERT(s_instance == nullptr);
    s_instance = this;

    qRegisterMetaType<TardisAction>();

    m_uptime.start();

    connect(m_networkManager, &NetworkManager::actionReady, this, &Tardis::slotProcessNetworkAction);

    start();
}

Tardis::~Tardis()
{
    if (isRunning() == true)
    {
        m_running = false;
        wait();
    }
}

Tardis *Tardis::instance()
{
    return s_instance;
}

void Tardis::enqueueAction(int code, quint32 objID, QVariant oldVal, QVariant newVal)
{
    if (m_busy || m_doc->loadStatus() == Doc::Loading ||
        m_virtualConsole->loadStatus() == VirtualConsole::Loading)
        return;

    TardisAction action;
    action.m_timestamp = m_uptime.elapsed();
    action.m_action = code;
    action.m_objID = objID;
    action.m_oldValue = oldVal;
    action.m_newValue = newVal;
    action.m_group = m_activeGroup;
    {
        // enqueue the action under protection
        QMutexLocker locker(&m_queueMutex);
        m_actionsQueue.enqueue(action);
    }
    // inform the thread an action is available
    m_queueSem.release();

    // set modify flag for non-live actions
    if (action.m_action < LIVE_ACTIONS_START_CODE)
        m_doc->setModified();
}

void Tardis::enqueueDataChange(int code, quint32 objID, const QByteArray &previous)
{
    QByteArray current = actionToByteArray(code, objID);

    if (previous.isEmpty() || current.isEmpty() || current == previous)
        return;

    enqueueAction(code, objID, previous, current);
}

void Tardis::beginGroup()
{
    if (m_groupDepth++ == 0)
        m_activeGroup = ++m_lastGroup;
}

void Tardis::endGroup()
{
    if (m_groupDepth > 0 && --m_groupDepth == 0)
        m_activeGroup = 0;
}

bool Tardis::isSameBatch(const TardisAction &ref, const TardisAction &action)
{
    if (ref.m_group != 0 || action.m_group != 0)
        return ref.m_group == action.m_group;

    quint64 delta = ref.m_timestamp > action.m_timestamp ? ref.m_timestamp - action.m_timestamp :
                                                           action.m_timestamp - ref.m_timestamp;

    return delta <= TARDIS_ACTION_INTERTIME;
}

QString Tardis::actionToString(int action)
{
    int index = staticMetaObject.indexOfEnumerator("ActionCodes");
    const char *key = staticMetaObject.enumerator(index).valueToKey(action);

    /* valueToKey returns null on an unknown code, which would build a null
     * QString and hide the actual value */
    return key ? QString(key) : QString("Unknown");
}

void Tardis::undoAction()
{
    QList<TardisAction> batch;

    {
        QMutexLocker locker(&m_historyMutex);

        if (m_historyIndex == -1 || m_history.isEmpty())
            return;

        const TardisAction ref = m_history.at(m_historyIndex);

        while (m_historyIndex >= 0)
        {
            const TardisAction &action = m_history.at(m_historyIndex);

            if (isSameBatch(ref, action) == false)
                break;

            batch.append(action);
            m_historyIndex--;
        }

        qDebug() << "History index:" << m_historyIndex;
    }

    /* Actions are processed without holding the history lock,
     * so the Tardis thread is never blocked by a slow undo */
    m_busy = true;

    for (TardisAction &action : batch)
    {
        qDebug() << "Undo action" << actionToString(action.m_action);

        int code = processAction(action, true);

        /* If there are active network connections, send the action there too */
        forwardActionToNetwork(code, action, true);
    }

    m_busy = false;
}

void Tardis::redoAction()
{
    QList<TardisAction> batch;

    {
        QMutexLocker locker(&m_historyMutex);

        if (m_history.isEmpty() || m_historyIndex >= m_history.count() - 1)
            return;

        const TardisAction ref = m_history.at(m_historyIndex + 1);

        while (m_historyIndex < m_history.count() - 1)
        {
            const TardisAction &action = m_history.at(m_historyIndex + 1);

            /* Stop at the first action of the next batch,
             * the same way undoAction does */
            if (isSameBatch(ref, action) == false)
                break;

            batch.append(action);
            m_historyIndex++;
        }

        qDebug() << "History index:" << m_historyIndex;
    }

    m_busy = true;

    for (TardisAction &action : batch)
    {
        qDebug() << "Redo action" << actionToString(action.m_action);

        int code = processAction(action, false);

        /* If there are active network connections, send the action there too */
        forwardActionToNetwork(code, action);
    }

    m_busy = false;
}

void Tardis::resetHistory()
{
    QMutexLocker locker(&m_historyMutex);

    m_history.clear();
    m_historyIndex = -1;
    m_historyCount = 0;
    m_busy = false;
}

void Tardis::forwardActionToNetwork(int code, TardisAction &action, bool undo)
{
    if (m_networkManager->connectionsCount() == 0)
        return;

    TardisAction netAction = action;

    /* When undoing, the peers must replay what has just been applied locally,
     * not the original action: the code has already been reversed by
     * processAction (e.g. FunctionCreate -> FunctionDelete) and the value to
     * transmit is the old one. Normalize the action so that the receiving side
     * handles it exactly like a regular forward action */
    if (undo)
    {
        netAction.m_action = code;
        netAction.m_newValue = action.m_oldValue;
        netAction.m_oldValue = action.m_newValue;
    }

    /* A null value means a Scene or Sequence step value removal, but null
     * values are not transmitted. Send the removed value with the unset code */
    if (netAction.m_newValue.isNull())
    {
        if (code == SceneSetChannelValue || code == SceneUnsetChannelValue)
            code = SceneUnsetChannelValue;
        else if (code == ChaserSetStepValue || code == ChaserUnsetStepValue)
            code = ChaserUnsetStepValue;

        if (code == SceneUnsetChannelValue || code == ChaserUnsetStepValue)
            netAction.m_newValue = netAction.m_oldValue;
    }

    QMetaObject::invokeMethod(m_networkManager, "sendAction", Qt::QueuedConnection,
            Q_ARG(int, code),
            Q_ARG(TardisAction, netAction));
}

void Tardis::run()
{
    m_running = true;

    while (m_running)
    {
        if (m_queueSem.tryAcquire(1, 1000) == false)
        {
            //qDebug() << "No actions to process, history length:" << m_historyCount << "(" << m_history.count() << ")";
            continue;
        }

        TardisAction action;
        bool match = false;

        {
            QMutexLocker locker(&m_queueMutex);
            if (m_actionsQueue.isEmpty())
                continue;

            action = m_actionsQueue.dequeue();
        }

        /* Function start/stop and VC Live actions don't make history */
        if (action.m_action >= FunctionStart)
        {
            /* If there are active network connections, send the action there too */
            forwardActionToNetwork(action.m_action, action);
            continue;
        }

        {
            QMutexLocker locker(&m_historyMutex);

            /* If the history index is halfway (including when everything
             * has been undone and the index is -1), it means I need to
             * remove all the actions after the last undo operation before
             * pushing a new one */
            if (m_historyIndex < m_history.count() - 1)
            {
                while (m_history.count() > m_historyIndex + 1)
                    m_history.removeLast();

                /* count again the batches left */
                m_historyCount = 0;
                for (int i = 0; i < m_history.count(); i++)
                {
                    if (i == 0 || isSameBatch(m_history.at(i - 1), m_history.at(i)) == false)
                        m_historyCount++;
                }
            }

            /* Removals have no new value and never chain with a previous
             * action. Skipping them also avoids a quadratic search when a
             * deletion records thousands of them */
            if (m_history.count() && action.m_newValue.isValid())
            {
                // scan history from the last item to find a match
                for (int i = m_history.count() - 1; i >= 0; i--)
                {
                    if (isSameBatch(m_history.at(i), action) == false)
                        break;

                    /* Moves are not value changes: two consecutive moves
                     * cannot be merged into a single one */
                    if (action.m_action != ChaserMoveStep &&
                        action.m_action != ShowManagerMoveTrack &&
                        action.m_action == m_history.at(i).m_action &&
                        action.m_objID == m_history.at(i).m_objID &&
                        action.m_oldValue == m_history.at(i).m_newValue)
                    {
                        //qDebug() << "Found match at" << i << action.m_oldValue << m_history.at(i).m_newValue;
                        action.m_oldValue = m_history.at(i).m_oldValue;
                        m_history.replace(i, action);
                        match = true;
                        break;
                    }
                }
            }

            if (m_history.isEmpty() || isSameBatch(m_history.last(), action) == false)
                m_historyCount++;

            if (match == false)
                m_history.append(action);

            /* So long and thanks for all the fish */
            if (m_historyCount > TARDIS_MAX_ACTIONS_NUMBER)
            {
                const TardisAction ref = m_history.first();
                while (m_history.count() > 1 && isSameBatch(ref, m_history.first()))
                    m_history.removeFirst();
                m_historyCount = TARDIS_MAX_ACTIONS_NUMBER;
            }

            m_historyIndex = m_history.count() - 1;
        }

        //qDebug("Got action: 0x%02X, history length: %d (%d)", action.m_action, m_historyCount, int(m_history.count()));

        /* If there are active network connections, send the action there too */
        forwardActionToNetwork(action.m_action, action);
    }
}

QByteArray Tardis::actionToByteArray(int code, quint32 objID, QVariant data)
{
    QBuffer buffer;
    buffer.open(QIODevice::WriteOnly | QIODevice::Text);
    QXmlStreamWriter xmlWriter(&buffer);

    switch(code)
    {
        case IOAddUniverse:
        case IORemoveUniverse:
        {
            if (objID >= quint32(m_doc->inputOutputMap()->universes().count()))
                break;

            Universe *universe = m_doc->inputOutputMap()->universes().at(int(objID));
            universe->saveXML(&xmlWriter);
        }
        break;

        case FixtureCreate:
        case FixtureDelete:
        {
            Fixture *fixture = qobject_cast<Fixture *>(m_doc->fixture(objID));
            if (fixture)
                fixture->saveXML(&xmlWriter);
        }
        break;
        case FixtureGroupCreate:
        case FixtureGroupDelete:
        case FixtureGroupSetData:
        {
            FixtureGroup *group = qobject_cast<FixtureGroup *>(m_doc->fixtureGroup(objID));
            if (group)
                group->saveXML(&xmlWriter);
        }
        break;
        case PaletteCreate:
        case PaletteDelete:
        case PaletteSetData:
        {
            QLCPalette *palette = m_doc->palette(objID);
            if (palette)
                palette->saveXML(&xmlWriter);
        }
        break;
        case FunctionCreate:
        case FunctionDelete:
        {
            Function *function = qobject_cast<Function *>(m_doc->function(objID));
            if (function)
                function->saveXML(&xmlWriter);
        }
        break;
        case ChaserAddStep:
        case ChaserRemoveStep:
        {
            Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(objID));
            ChaserStep *step = chaser->stepAt(data.toInt());
            step->saveXML(&xmlWriter, data.toInt(), chaser->type() == Function::SequenceType ? true : false);
        }
        break;
        case EFXAddFixture:
        case EFXRemoveFixture:
        {
            // EFXFixture reference is stored on data, so let's C-cast the QVariant value
            EFXFixture *fixture = (EFXFixture *)data.value<void *>();
            fixture->saveXML(&xmlWriter);
        }
        break;
        case ShowManagerAddTrack:
        case ShowManagerDeleteTrack:
        {
            Show *show = qobject_cast<Show *>(m_doc->function(objID));
            Track *track = show->track(data.toInt());
            track->saveXML(&xmlWriter);
        }
        break;
        case ShowManagerAddFunction:
        case ShowManagerDeleteFunction:
        {
            Show *show = qobject_cast<Show *>(m_doc->function(objID));
            ShowFunction *sf = show->showFunction(data.toUInt());
            Track *track = show->getTrackFromShowFunctionID(sf->id());
            sf->saveXML(&xmlWriter, track->id());
        }
        break;
        case VCWidgetCreate:
        case VCWidgetDelete:
        {
            VCWidget *widget = qobject_cast<VCWidget *>(m_virtualConsole->widget(objID));
            if (widget)
                widget->saveXML(&xmlWriter);
        }
        break;
        default:
            qWarning() << "Buffered action" << code << "not implemented!";
        break;
    }

    return buffer.buffer();
}

bool Tardis::processBufferedAction(int action, quint32 objID, QVariant &value)
{
    if (value.metaType().id() != QMetaType::QByteArray)
    {
        switch (action)
        {
            case IOAddUniverse:
            case IORemoveUniverse:
            case FixtureCreate:
            case FixtureDelete:
            case FixtureGroupCreate:
            case FixtureGroupDelete:
            case FixtureGroupSetData:
            case PaletteCreate:
            case PaletteDelete:
            case PaletteSetData:
            case FunctionCreate:
            case FunctionDelete:
            case ChaserAddStep:
            case ChaserRemoveStep:
            case EFXAddFixture:
            case EFXRemoveFixture:
            case ShowManagerAddTrack:
            case ShowManagerDeleteTrack:
            case ShowManagerAddFunction:
            case ShowManagerDeleteFunction:
            case VCWidgetCreate:
            case VCWidgetDelete:
                qWarning("Action 0x%02X is not buffered!", action);
            break;
            default:
            break;
        }

        return false;
    }

    QBuffer buffer;
    buffer.setData(value.toByteArray());
    buffer.open(QIODevice::ReadOnly | QIODevice::Text);
    QXmlStreamReader xmlReader(&buffer);
    xmlReader.readNextStartElement();

    qDebug() << "Data to process:" << value.toString();

    switch(action)
    {
        case IOAddUniverse:
        {
            if (objID >= m_doc->inputOutputMap()->universesCount())
            {
                m_doc->inputOutputMap()->addUniverse(objID);
                m_doc->inputOutputMap()->startUniverses();
            }

            QList<Universe *> uniList = m_doc->inputOutputMap()->universes();
            Universe *universe = qobject_cast<Universe *>(uniList.at(int(objID)));
            universe->loadXML(xmlReader, int(objID), m_doc->inputOutputMap());
        }
        break;

        case IORemoveUniverse:
        {
            m_doc->inputOutputMap()->removeUniverse(int(objID));
        }
        break;

        case FixtureCreate:
        {
            Fixture::loader(xmlReader, m_doc);
        }
        break;
        case FixtureDelete:
        {
            m_fixtureManager->deleteFixtures(QVariantList() << objID);
        }
        break;
        case FixtureGroupCreate:
        {
            FixtureGroup::loader(xmlReader, m_doc);
        }
        break;
        case FixtureGroupDelete:
        {
            m_fixtureManager->deleteFixtureGroups(QVariantList() << objID);
        }
        break;
        case FixtureGroupSetData:
        {
            m_fixtureManager->restoreFixtureGroup(objID, xmlReader);
        }
        break;
        case PaletteCreate:
        {
            QLCPalette::loader(xmlReader, m_doc);
        }
        break;
        case PaletteDelete:
        {
            m_doc->deletePalette(objID);
        }
        break;
        case PaletteSetData:
        {
            QLCPalette *palette = m_doc->palette(objID);
            QLCPalette data(QLCPalette::Undefined);

            if (palette == nullptr || data.loadXML(xmlReader) == false)
                break;

            palette->setName(data.name());
            palette->setValues(data.values());
            // the fanning properties are not saved when the type is Flat,
            // in which case the defaults of $data apply
            palette->setFanningType(data.fanningType());
            palette->setFanningLayout(data.fanningLayout());
            palette->setFanningAmount(data.fanningAmount());
            palette->setFanningValue(data.fanningValue());
        }
        break;
        case FunctionCreate:
        {
            Function::loader(xmlReader, m_doc);
        }
        break;
        case FunctionDelete:
        {
            m_functionManager->deleteFunction(objID);
        }
        break;
        case ChaserAddStep:
        {
            Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(objID));
            Sequence *sequence = qobject_cast<Sequence *>(chaser);
            ChaserStep step;
            int stepNumber = -1;

            // Sequence steps are saved without their bound Scene ID and zero values,
            // so restore them like Sequence::loadXML and Sequence::postLoad do
            Scene *scene = sequence ? qobject_cast<Scene *>(m_doc->function(sequence->boundSceneID())) : nullptr;
            if (scene != nullptr)
            {
                step.values = scene->values();
                std::sort(step.values.begin(), step.values.end());
                for (SceneValue &scv : step.values)
                    scv.value = 0;
            }

            if (step.loadXML(xmlReader, stepNumber, m_doc) == true)
            {
                if (sequence != nullptr)
                    step.fid = sequence->boundSceneID();
                chaser->addStep(step, stepNumber);
            }
        }
        break;
        case ChaserRemoveStep:
        {
            Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(objID));
            QXmlStreamAttributes attrs = xmlReader.attributes();
            if (attrs.hasAttribute(KXMLQLCFunctionNumber))
                chaser->removeStep(attrs.value(KXMLQLCFunctionNumber).toUInt());
        }
        break;
        case EFXAddFixture:
        {
            EFX *efx = qobject_cast<EFX *>(m_doc->function(objID));
            EFXFixture *ef = new EFXFixture(efx);

            ef->loadXML(xmlReader);
            efx->addFixture(ef);
        }
        break;
        case EFXRemoveFixture:
        {
            EFX *efx = qobject_cast<EFX *>(m_doc->function(objID));
            EFXFixture *ef = new EFXFixture(efx);

            ef->loadXML(xmlReader);
            efx->removeFixture(ef->head().fxi, ef->head().head);
            delete ef;
        }
        break;
        case ShowManagerAddTrack:
        {
            Show *show = qobject_cast<Show *>(m_doc->function(objID));
            Track *track = new Track();
            track->loadXML(xmlReader);
            show->addTrack(track, track->id());
            // Tracks carry their Show items, so the timeline must be rebuilt
            m_showManager->refreshView();
        }
        break;
        case ShowManagerDeleteTrack:
        {
            QXmlStreamAttributes attrs = xmlReader.attributes();
            Show *show = qobject_cast<Show *>(m_doc->function(objID));
            if (attrs.hasAttribute(KXMLQLCTrackID))
                show->removeTrack(attrs.value(KXMLQLCTrackID).toUInt());
            m_showManager->refreshView();
        }
        break;
        case ShowManagerAddFunction:
        {
            QXmlStreamAttributes attrs = xmlReader.attributes();
            Show *show = qobject_cast<Show *>(m_doc->function(objID));
            // restore the original UID, so that a following redo can
            // find this very item again by its ID
            quint32 sfUID = attrs.hasAttribute(KXMLShowFunctionUid) ?
                        attrs.value(KXMLShowFunctionUid).toUInt() :
                        show->getLatestShowFunctionId();
            ShowFunction *sf = new ShowFunction(sfUID);
            sf->loadXML(xmlReader);
            quint32 trackId = attrs.value(KXMLShowFunctionTrackId).toUInt();
            Track *track = show->track(trackId);
            if (track == nullptr)
                break;
            track->addShowFunction(sf);
            m_showManager->addShowItem(sf, trackId);
        }
        break;
        case ShowManagerDeleteFunction:
        {
            QXmlStreamAttributes attrs = xmlReader.attributes();
            Show *show = qobject_cast<Show *>(m_doc->function(objID));
            if (attrs.hasAttribute(KXMLShowFunctionUid))
            {
                quint32 sfUID = attrs.value(KXMLShowFunctionUid).toUInt();
                Track *track = show->getTrackFromShowFunctionID(sfUID);
                if (track != nullptr)
                {
                    ShowFunction *sf = track->showFunction(sfUID);
                    m_showManager->deleteShowItem(sf);
                    track->removeShowFunction(sf);
                }
            }
        }
        break;
        case VCWidgetCreate:
        {
            VCFrame *frame = qobject_cast<VCFrame *>(m_virtualConsole->widget(objID));
            if (frame)
                frame->loadWidgetXML(xmlReader, true);
        }
        break;
        case VCWidgetDelete:
        {
            QXmlStreamAttributes attrs = xmlReader.attributes();

            if (attrs.hasAttribute(KXMLQLCVCWidgetID))
                m_virtualConsole->deleteVCWidgets(QVariantList() << attrs.value(KXMLQLCVCWidgetID).toUInt());
        }
        break;

        default:
            // This action was either not buffered or not implemented
            return false;
    }

    return true;
}

void Tardis::slotProcessNetworkAction(int code, quint32 id, QVariant value)
{
    // Handle creation cases, where an XML fragment is provided
    if (processBufferedAction(code, id, value))
        return;

    TardisAction action;
    action.m_action = code;
    action.m_objID = id;
    action.m_newValue = value;

    // process the action
    m_busy = true;
    processAction(action, false);
    m_busy = false;
}

int Tardis::processAction(TardisAction &action, bool undo)
{
    QVariant *value = undo ? &action.m_oldValue : &action.m_newValue;

    /* Actions on a Virtual Console widget are dispatched straight onto the
     * looked up pointer, so a widget that no longer exists would crash the
     * whole application. This happens routinely over the network: actions
     * created before a project change can be delivered after the local
     * contents have been cleared */
    if (((action.m_action > VCWidgetDelete && action.m_action < LIVE_ACTIONS_START_CODE) ||
         action.m_action >= VCButtonSetPressed) &&
        m_virtualConsole->widget(action.m_objID) == nullptr)
    {
        qWarning() << "[Tardis] Widget" << action.m_objID << "not found. Skipping action"
                   << actionToString(action.m_action);
        return action.m_action;
    }

    switch(action.m_action)
    {
        /* *********************** Preview settings actions ************************ */
        case EnvironmentSetSize:
        {
            m_contextManager->setEnvironmentSize(value->value<QVector3D>());
        }
        break;
        case EnvironmentBackgroundImage:
        {
            m_contextManager->get2DView()->setBackgroundImage(value->toString());
        }
        break;
        case FixtureSetPosition:
        {
            QVector3D pos = value->value<QVector3D>();
            m_contextManager->setFixturePosition(action.m_objID, pos.x(), pos.y(), pos.z());
        }
        break;
        case FixtureSetRotation:
        {
            QVector3D rotation = value->value<QVector3D>();
            m_contextManager->setFixtureRotation(action.m_objID, rotation);
        }
        break;
        case GenericItemSetPosition:
        {
            m_contextManager->get3DView()->updateGenericItemPosition(action.m_objID, value->value<QVector3D>());
        }
        break;
        case GenericItemSetRotation:
        {
            m_contextManager->get3DView()->updateGenericItemRotation(action.m_objID, value->value<QVector3D>());
        }
        break;
        case GenericItemSetScale:
        {
            m_contextManager->get3DView()->updateGenericItemScale(action.m_objID, value->value<QVector3D>());
        }
        break;
        case GenericItemSetName:
        {
            m_contextManager->get3DView()->updateGenericItemName(action.m_objID, value->toString());
        }
        break;
        case GenericItemSetColor:
        {
            m_contextManager->get3DView()->updateGenericItemColor(action.m_objID, value->value<QColor>());
        }
        break;

        /* *********************** Input/Output manager actions ************************ */
        case IOAddUniverse:
            processBufferedAction(undo ? IORemoveUniverse : IOAddUniverse, action.m_objID, action.m_newValue);
            return undo ? IORemoveUniverse : IOAddUniverse;

        case IORemoveUniverse:
            processBufferedAction(undo ? IOAddUniverse : IORemoveUniverse, action.m_objID, action.m_oldValue);
            return undo ? IOAddUniverse : IORemoveUniverse;

        /* *********************** Fixture editing actions ************************ */
        case FixtureCreate:
            processBufferedAction(undo ? FixtureDelete : FixtureCreate, action.m_objID, action.m_newValue);
            return undo ? FixtureDelete : FixtureCreate;

        case FixtureDelete:
            processBufferedAction(undo ? FixtureCreate : FixtureDelete, action.m_objID, action.m_oldValue);
            return undo ? FixtureCreate : FixtureDelete;

        case FixtureMove:
        {
            m_fixtureManager->moveFixture(action.m_objID, value->toUInt());
        }
        break;
        case FixtureSetName:
        {
            m_fixtureManager->renameFixture(action.m_objID, value->toString());
        }
        break;
        case FixtureSetDumpValue:
        {
            SceneValue scv = value->value<SceneValue>();
            m_contextManager->setDumpValue(scv.fxi, scv.channel, scv.value);
        }
        break;
        case FixtureResetDumpValues:
        {
            m_contextManager->resetDumpValues();

            QVariantList dumpValues;
            if (value->canConvert<QVariantList>())
            {
                dumpValues = value->toList();
            }
            else if (value->canConvert<SceneValue>())
            {
                dumpValues.append(*value);
            }

            for (const QVariant &dumpVal : dumpValues)
            {
                SceneValue scv = dumpVal.value<SceneValue>();
                m_contextManager->setDumpValue(scv.fxi, scv.channel, scv.value);
            }
        }
        break;
        case FixtureSetChannelModifier:
        {
            QVariantMap modifierMap = value->toMap();
            m_fixtureManager->setChannelModifierByName(action.m_objID,
                                                       modifierMap.value("channelIndex").toUInt(),
                                                       modifierMap.value("modifierName").toString());
        }
        break;

        /* ********************* Fixture group editing actions ******************** */
        case FixtureGroupCreate:
            processBufferedAction(undo ? FixtureGroupDelete : FixtureGroupCreate, action.m_objID, action.m_newValue);
            return undo ? FixtureGroupDelete : FixtureGroupCreate;

        case FixtureGroupDelete:
            processBufferedAction(undo ? FixtureGroupCreate : FixtureGroupDelete, action.m_objID, action.m_oldValue);
            return undo ? FixtureGroupCreate : FixtureGroupDelete;

        /* ************************ Palette editing actions *********************** */
        case PaletteCreate:
            processBufferedAction(undo ? PaletteDelete : PaletteCreate, action.m_objID, action.m_newValue);
            return undo ? PaletteDelete : PaletteCreate;

        case PaletteDelete:
            processBufferedAction(undo ? PaletteCreate : PaletteDelete, action.m_objID, action.m_oldValue);
            return undo ? PaletteCreate : PaletteDelete;

        case FixtureGroupSetData:
        case PaletteSetData:
            processBufferedAction(action.m_action, action.m_objID, *value);
        break;

        /* *********************** Function editing actions *********************** */
        case FunctionCreate:
            processBufferedAction(undo ? FunctionDelete : FunctionCreate, action.m_objID, action.m_newValue);
            return undo ? FunctionDelete : FunctionCreate;

        case FunctionDelete:
            processBufferedAction(undo ? FunctionCreate : FunctionDelete, action.m_objID, action.m_oldValue);
            return undo ? FunctionCreate : FunctionDelete;

        case FunctionSetName:
        {
            auto member = std::mem_fn(&Function::setName);
            member(qobject_cast<Function *>(m_doc->function(action.m_objID)), value->toString());
        }
        break;
        case FunctionSetPath:
        {
            auto member = std::mem_fn(&Function::setPath);
            member(qobject_cast<Function *>(m_doc->function(action.m_objID)), value->toString());
        }
        break;
        case FunctionSetTempoType:
        {
            Function *function = m_doc->function(action.m_objID);
            if (function == nullptr)
                break;

            // setTempoType converts the speeds with the local BPM, which might differ
            // from the peers one. The converted speeds come with their own actions
            uint fadeIn = function->fadeInSpeed();
            uint fadeOut = function->fadeOutSpeed();
            uint duration = function->duration();

            function->setTempoType(Function::TempoType(value->toInt()));
            function->setFadeInSpeed(fadeIn);
            function->setFadeOutSpeed(fadeOut);
            function->setDuration(duration);
        }
        break;
        case FunctionSetRunOrder:
        {
            auto member = std::mem_fn(&Function::setRunOrder);
            member(qobject_cast<Function *>(m_doc->function(action.m_objID)), Function::RunOrder(value->toInt()));
        }
        break;
        case FunctionSetDirection:
        {
            auto member = std::mem_fn(&Function::setDirection);
            member(qobject_cast<Function *>(m_doc->function(action.m_objID)), Function::Direction(value->toInt()));
        }
        break;
        case FunctionSetFadeIn:
        {
            auto member = std::mem_fn(&Function::setFadeInSpeed);
            member(qobject_cast<Function *>(m_doc->function(action.m_objID)), value->toUInt());
        }
        break;
        case FunctionSetFadeOut:
        {
            auto member = std::mem_fn(&Function::setFadeOutSpeed);
            member(qobject_cast<Function *>(m_doc->function(action.m_objID)), value->toUInt());
        }
        break;
        case FunctionSetDuration:
        {
            auto member = std::mem_fn(&Function::setDuration);
            member(qobject_cast<Function *>(m_doc->function(action.m_objID)), value->toUInt());
        }
        break;
        case FunctionSetAutostart:
        {
            // setStartupFunctionID toggles, so call it only on an actual change
            if (m_functionManager->startupFunctionID() != value->toUInt())
                m_functionManager->setStartupFunctionID(value->toUInt());
        }
        break;

        /* *********************** Scene editing actions *********************** */

        case SceneSetChannelValue:
        case SceneUnsetChannelValue:
        {
            SceneValue scv = value->value<SceneValue>();
            Scene *scene = qobject_cast<Scene *>(m_doc->function(action.m_objID));

            if (scene)
            {
                if (value->isNull())
                {
                    SceneValue otherValue = undo ? action.m_newValue.value<SceneValue>() : action.m_oldValue.value<SceneValue>();
                    scene->unsetValue(otherValue.fxi, otherValue.channel);
                }
                else if (action.m_action == SceneUnsetChannelValue && undo == false)
                {
                    // removal received from the network, with the removed value
                    scene->unsetValue(scv.fxi, scv.channel);
                }
                else
                {
                    // like FunctionManager::setChannelValue, replace the value of a running
                    // Scene (preview), otherwise HTP would never let a channel go down
                    scene->setValue(scv, false, false);
                }
            }
        }
        break;

        case SceneAddFixture:
        {
            Scene *scene = qobject_cast<Scene *>(m_doc->function(action.m_objID));

            if (undo)
                scene->removeFixture(value->toUInt());
            else
                scene->addFixture(value->toUInt());
        }
        return undo ? SceneRemoveFixture : SceneAddFixture;

        case SceneRemoveFixture:
        {
            Scene *scene = qobject_cast<Scene *>(m_doc->function(action.m_objID));

            if (undo)
                scene->addFixture(value->toUInt());
            else
                scene->removeFixture(value->toUInt());
        }
        return undo ? SceneAddFixture : SceneRemoveFixture;

        case SceneAddFixtureGroup:
        {
            Scene *scene = qobject_cast<Scene *>(m_doc->function(action.m_objID));
            if (undo)
                scene->removeFixtureGroup(value->toUInt());
            else
                scene->addFixtureGroup(value->toUInt());
        }
        return undo ? SceneRemoveFixtureGroup : SceneAddFixtureGroup;

        case SceneRemoveFixtureGroup:
        {
            Scene *scene = qobject_cast<Scene *>(m_doc->function(action.m_objID));
            if (undo)
                scene->addFixtureGroup(value->toUInt());
            else
                scene->removeFixtureGroup(value->toUInt());
        }
        return undo ? SceneAddFixtureGroup : SceneRemoveFixtureGroup;

        case SceneAddPalette:
        {
            Scene *scene = qobject_cast<Scene *>(m_doc->function(action.m_objID));
            if (undo)
                scene->removePalette(value->toUInt());
            else
                scene->addPalette(value->toUInt());
        }
        return undo ? SceneRemovePalette : SceneAddPalette;

        case SceneRemovePalette:
        {
            Scene *scene = qobject_cast<Scene *>(m_doc->function(action.m_objID));
            if (undo)
                scene->addPalette(value->toUInt());
            else
                scene->removePalette(value->toUInt());
        }
        return undo ? SceneAddPalette : SceneRemovePalette;

        /* *********************** Chaser editing actions *********************** */

        case ChaserAddStep:
            processBufferedAction(undo ? ChaserRemoveStep : ChaserAddStep, action.m_objID, action.m_newValue);
            return undo ? ChaserRemoveStep : ChaserAddStep;

        case ChaserRemoveStep:
            processBufferedAction(undo ? ChaserAddStep : ChaserRemoveStep, action.m_objID, action.m_oldValue);
            return undo ? ChaserAddStep : ChaserRemoveStep;

        case ChaserMoveStep:
        {
            Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(action.m_objID));
            UIntPair pairValue = value->value<UIntPair>(); // source index on first, destination index on second
            chaser->moveStep(int(pairValue.first), int(pairValue.second));
        }
        break;

        case ChaserSetStepFadeIn:
        {
            Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(action.m_objID));
            UIntPair pairValue = value->value<UIntPair>(); // index on first, time on second
            ChaserStep step = chaser->steps().at(int(pairValue.first));
            step.fadeIn = pairValue.second;
            chaser->replaceStep(step, int(pairValue.first));
        }
        break;
        case ChaserSetStepHold:
        {
            Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(action.m_objID));
            UIntPair pairValue = value->value<UIntPair>(); // index on first, time on second
            ChaserStep step = chaser->steps().at(int(pairValue.first));
            step.hold = pairValue.second;
            chaser->replaceStep(step, int(pairValue.first));
        }
        break;
        case ChaserSetStepFadeOut:
        {
            Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(action.m_objID));
            UIntPair pairValue = value->value<UIntPair>(); // index on first, time on second
            ChaserStep step = chaser->steps().at(int(pairValue.first));
            step.fadeOut = pairValue.second;
            chaser->replaceStep(step, int(pairValue.first));
        }
        break;
        case ChaserSetStepDuration:
        {
            Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(action.m_objID));
            UIntPair pairValue = value->value<UIntPair>(); // index on first, time on second
            ChaserStep step = chaser->steps().at(int(pairValue.first));
            step.duration = pairValue.second;
            chaser->replaceStep(step, int(pairValue.first));
        }
        break;
        case ChaserSetFadeInMode:
        {
            auto member = std::mem_fn(&Chaser::setFadeInMode);
            member(qobject_cast<Chaser *>(m_doc->function(action.m_objID)), Chaser::SpeedMode(value->toInt()));
        }
        break;
        case ChaserSetFadeOutMode:
        {
            auto member = std::mem_fn(&Chaser::setFadeOutMode);
            member(qobject_cast<Chaser *>(m_doc->function(action.m_objID)), Chaser::SpeedMode(value->toInt()));
        }
        break;
        case ChaserSetDurationMode:
        {
            auto member = std::mem_fn(&Chaser::setDurationMode);
            member(qobject_cast<Chaser *>(m_doc->function(action.m_objID)), Chaser::SpeedMode(value->toInt()));
        }
        break;
        case ChaserSetStepNote:
        {
            Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(action.m_objID));
            StringIntPair pairValue = value->value<StringIntPair>(); // note on first, index on second
            if (chaser == nullptr || pairValue.second < 0 || pairValue.second >= chaser->stepsCount())
                break;
            ChaserStep step = chaser->steps().at(pairValue.second);
            step.note = pairValue.first;
            chaser->replaceStep(step, pairValue.second);
        }
        break;
        case ChaserSetStepValue:
        case ChaserUnsetStepValue:
        {
            Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(action.m_objID));
            // a null value means the step value didn't exist, so take the step index
            // and channel from the other value
            QVariantList stepValue = value->isNull() ?
                        (undo ? action.m_newValue.toList() : action.m_oldValue.toList()) : value->toList();
            if (chaser == nullptr || stepValue.count() != 2)
                break;

            int index = stepValue.at(0).toInt(); // step index on first, SceneValue on second
            if (index < 0 || index >= chaser->stepsCount())
                break;

            ChaserStep step = chaser->steps().at(index);
            SceneValue scv = stepValue.at(1).value<SceneValue>();

            if (value->isNull() || (action.m_action == ChaserUnsetStepValue && undo == false))
                step.unSetValue(scv);
            else
                step.setValue(scv);

            chaser->replaceStep(step, index);
        }
        break;

        /* *********************** EFX editing actions *********************** */

        case EFXAddFixture:
            processBufferedAction(undo ? EFXRemoveFixture : EFXAddFixture, action.m_objID, action.m_newValue);
            return undo ? EFXRemoveFixture : EFXAddFixture;

        case EFXRemoveFixture:
            processBufferedAction(undo ? EFXAddFixture : EFXRemoveFixture, action.m_objID, action.m_oldValue);
            return undo ? EFXAddFixture : EFXRemoveFixture;

        case EFXFixturePropagation:
        {
            auto member = std::mem_fn(&EFX::setPropagationMode);
            member(qobject_cast<EFX *>(m_doc->function(action.m_objID)), EFX::PropagationMode(value->toInt()));
        }
        break;
        case EFXSetAlgorithmIndex:
        {
            auto member = std::mem_fn(&EFX::setAlgorithm);
            member(qobject_cast<EFX *>(m_doc->function(action.m_objID)), EFX::Algorithm(value->toInt()));
        }
        break;
        case EFXSetRelative:
        {
            auto member = std::mem_fn(&EFX::setIsRelative);
            member(qobject_cast<EFX *>(m_doc->function(action.m_objID)), value->toBool());
        }
        break;
        case EFXSetWidth:
        {
            auto member = std::mem_fn(&EFX::setWidth);
            member(qobject_cast<EFX *>(m_doc->function(action.m_objID)), value->toInt());
        }
        break;
        case EFXSetHeight:
        {
            auto member = std::mem_fn(&EFX::setHeight);
            member(qobject_cast<EFX *>(m_doc->function(action.m_objID)), value->toInt());
        }
        break;
        case EFXSetXOffset:
        {
            auto member = std::mem_fn(&EFX::setXOffset);
            member(qobject_cast<EFX *>(m_doc->function(action.m_objID)), value->toInt());
        }
        break;
        case EFXSetYOffset:
        {
            auto member = std::mem_fn(&EFX::setYOffset);
            member(qobject_cast<EFX *>(m_doc->function(action.m_objID)), value->toInt());
        }
        break;
        case EFXSetRotation:
        {
            auto member = std::mem_fn(&EFX::setRotation);
            member(qobject_cast<EFX *>(m_doc->function(action.m_objID)), value->toInt());
        }
        break;
        case EFXSetStartOffset:
        {
            auto member = std::mem_fn(&EFX::setStartOffset);
            member(qobject_cast<EFX *>(m_doc->function(action.m_objID)), value->toInt());
        }
        break;
        case EFXSetXFrequency:
        {
            auto member = std::mem_fn(&EFX::setXFrequency);
            member(qobject_cast<EFX *>(m_doc->function(action.m_objID)), value->toInt());
        }
        break;
        case EFXSetYFrequency:
        {
            auto member = std::mem_fn(&EFX::setYFrequency);
            member(qobject_cast<EFX *>(m_doc->function(action.m_objID)), value->toInt());
        }
        break;
        case EFXSetXPhase:
        {
            auto member = std::mem_fn(&EFX::setXPhase);
            member(qobject_cast<EFX *>(m_doc->function(action.m_objID)), value->toInt());
        }
        break;
        case EFXSetYPhase:
        {
            auto member = std::mem_fn(&EFX::setYPhase);
            member(qobject_cast<EFX *>(m_doc->function(action.m_objID)), value->toInt());
        }
        break;
        case EFXSetDimmerControl:
        {
            auto member = std::mem_fn(&EFX::setDimmerControlEnabled);
            member(qobject_cast<EFX *>(m_doc->function(action.m_objID)), value->toBool());
        }
        break;
        case EFXSetFixtureMode:
        case EFXSetFixtureReversed:
        case EFXSetFixtureOffset:
        {
            EFX *efx = qobject_cast<EFX *>(m_doc->function(action.m_objID));
            QVariantList fxValue = value->toList(); // fixture ID, head index, value
            if (efx == nullptr || fxValue.count() != 3)
                break;

            EFXFixture *ef = efx->fixture(fxValue.at(0).toUInt(), fxValue.at(1).toInt());
            if (ef == nullptr)
                break;

            if (action.m_action == EFXSetFixtureMode)
                ef->setMode(EFXFixture::Mode(fxValue.at(2).toInt()));
            else if (action.m_action == EFXSetFixtureReversed)
                ef->setDirection(fxValue.at(2).toInt() ? Function::Backward : Function::Forward);
            else
                ef->setStartOffset(fxValue.at(2).toInt());
        }
        break;

        /* *********************** Collection editing actions *********************** */

        case CollectionAddFunction:
        {
            Collection *collection = qobject_cast<Collection *>(m_doc->function(action.m_objID));
            UIntPair pairValue = value->value<UIntPair>(); // Function ID on first, insert index on second
            if (collection == nullptr)
                break;
            if (undo)
                collection->removeFunction(pairValue.first);
            else
                collection->addFunction(pairValue.first, int(pairValue.second));
        }
        return undo ? CollectionRemoveFunction : CollectionAddFunction;
        case CollectionRemoveFunction:
        {
            Collection *collection = qobject_cast<Collection *>(m_doc->function(action.m_objID));
            UIntPair pairValue = value->value<UIntPair>(); // Function ID on first, insert index on second
            if (collection == nullptr)
                break;
            if (undo)
                collection->addFunction(pairValue.first, int(pairValue.second));
            else
                collection->removeFunction(pairValue.first);
        }
        return undo ? CollectionAddFunction : CollectionRemoveFunction;

        /* *********************** RGBMatrix editing actions *********************** */

        case RGBMatrixSetFixtureGroup:
        {
            auto member = std::mem_fn(&RGBMatrix::setFixtureGroup);
            member(qobject_cast<RGBMatrix *>(m_doc->function(action.m_objID)), value->toUInt());
        }
        break;
        case RGBMatrixSetAlgorithmIndex:
        {
            // the algorithm is identified by name, since the list of
            // available scripts might differ between the network peers
            RGBAlgorithm* algo = RGBAlgorithm::algorithm(m_doc, value->toString());
            RGBMatrix *matrix = qobject_cast<RGBMatrix *>(m_doc->function(action.m_objID));
            if (matrix == nullptr)
            {
                delete algo;
                break;
            }
            // like RGBMatrixEditor does, keep the current colors instead of the algorithm defaults
            if (algo != nullptr)
            {
                QVector<QColor> colors;
                for (int i = 0; i < RGBAlgorithmColorDisplayCount; i++)
                    colors.append(matrix->getColor(i));
                algo->setColors(colors);
            }
            matrix->setAlgorithm(algo);
        }
        break;
        case RGBMatrixSetColor1:
        {
            auto member = std::mem_fn(&RGBMatrix::setColor);
            member(qobject_cast<RGBMatrix *>(m_doc->function(action.m_objID)), 0, value->value<QColor>());
        }
        break;
        case RGBMatrixSetColor2:
        {
            auto member = std::mem_fn(&RGBMatrix::setColor);
            member(qobject_cast<RGBMatrix *>(m_doc->function(action.m_objID)), 1, value->value<QColor>());
        }
        break;
        case RGBMatrixSetColor3:
        {
            auto member = std::mem_fn(&RGBMatrix::setColor);
            member(qobject_cast<RGBMatrix *>(m_doc->function(action.m_objID)), 2, value->value<QColor>());
        }
        break;
        case RGBMatrixSetColor4:
        {
            auto member = std::mem_fn(&RGBMatrix::setColor);
            member(qobject_cast<RGBMatrix *>(m_doc->function(action.m_objID)), 3, value->value<QColor>());
        }
        break;
        case RGBMatrixSetColor5:
        {
            auto member = std::mem_fn(&RGBMatrix::setColor);
            member(qobject_cast<RGBMatrix *>(m_doc->function(action.m_objID)), 4, value->value<QColor>());
        }
        break;
        case RGBMatrixSetScriptIntValue:
        {
            RGBMatrix *matrix = qobject_cast<RGBMatrix *>(m_doc->function(action.m_objID));
            StringIntPair pairValue = value->value<StringIntPair>(); // param name on first, value on second
            matrix->setProperty(pairValue.first, QString::number(pairValue.second));
        }
        break;
        case RGBMatrixSetScriptDoubleValue:
        {
            RGBMatrix *matrix = qobject_cast<RGBMatrix *>(m_doc->function(action.m_objID));
            StringDoublePair pairValue = value->value<StringDoublePair>(); // param name on first, value on second
            matrix->setProperty(pairValue.first, QString::number(pairValue.second));
        }
        break;
        case RGBMatrixSetScriptStringValue:
        {
            RGBMatrix *matrix = qobject_cast<RGBMatrix *>(m_doc->function(action.m_objID));
            StringStringPair pairValue = value->value<StringStringPair>(); // param name on first, value on second
            matrix->setProperty(pairValue.first, pairValue.second);
        }
        break;
        case RGBMatrixSetText:
        {
            RGBMatrix *matrix = qobject_cast<RGBMatrix *>(m_doc->function(action.m_objID));
            RGBText* algo = static_cast<RGBText*> (matrix->algorithm());
            algo->setText(value->toString());
        }
        break;
        case RGBMatrixSetTextFont:
        {
            RGBMatrix *matrix = qobject_cast<RGBMatrix *>(m_doc->function(action.m_objID));
            RGBText* algo = static_cast<RGBText*> (matrix->algorithm());
            QFont font;
            font.fromString(value->toString());
            algo->setFont(font);
        }
        break;
        case RGBMatrixSetImage:
        {
            RGBMatrix *matrix = qobject_cast<RGBMatrix *>(m_doc->function(action.m_objID));
            RGBImage* algo = static_cast<RGBImage*> (matrix->algorithm());
            algo->setFilename(value->toString());
        }
        break;
        case RGBMatrixSetOffset:
        {
            RGBMatrix *matrix = qobject_cast<RGBMatrix *>(m_doc->function(action.m_objID));
            if (matrix->algorithm()->type() == RGBAlgorithm::Image)
            {
                RGBImage* algo = static_cast<RGBImage*> (matrix->algorithm());
                algo->setXOffset(value->toSize().width());
                algo->setYOffset(value->toSize().height());
            }
            else if (matrix->algorithm()->type() == RGBAlgorithm::Text)
            {
                RGBText* algo = static_cast<RGBText*> (matrix->algorithm());
                algo->setXOffset(value->toSize().width());
                algo->setYOffset(value->toSize().height());
            }
        }
        break;
        case RGBMatrixSetAnimationStyle:
        {
            RGBMatrix *matrix = qobject_cast<RGBMatrix *>(m_doc->function(action.m_objID));
            if (matrix->algorithm()->type() == RGBAlgorithm::Image)
            {
                RGBImage* algo = static_cast<RGBImage*> (matrix->algorithm());
                algo->setAnimationStyle(RGBImage::AnimationStyle(value->toInt()));
            }
            else if (matrix->algorithm()->type() == RGBAlgorithm::Text)
            {
                RGBText* algo = static_cast<RGBText*> (matrix->algorithm());
                algo->setAnimationStyle(RGBText::AnimationStyle(value->toInt()));
            }
        }
        break;
        case RGBMatrixSetBlendMode:
        {
            auto member = std::mem_fn(&RGBMatrix::setBlendMode);
            member(qobject_cast<RGBMatrix *>(m_doc->function(action.m_objID)), Universe::BlendMode(value->toInt()));
        }
        break;
        case RGBMatrixSetControlMode:
        {
            auto member = std::mem_fn(&RGBMatrix::setControlMode);
            member(qobject_cast<RGBMatrix *>(m_doc->function(action.m_objID)), RGBMatrix::ControlMode(value->toInt()));
        }
        break;

        /* *********************** Audio editing actions *********************** */

        case AudioSetSource:
        {
            auto member = std::mem_fn(&Audio::setSourceFileName);
            member(qobject_cast<Audio *>(m_doc->function(action.m_objID)), value->toString());
        }
        break;

        case AudioSetVolume:
        {
            auto member = std::mem_fn(&Audio::setVolume);
            member(qobject_cast<Audio *>(m_doc->function(action.m_objID)), value->toDouble());
        }
        break;

        case AudioSetDevice:
        {
            auto member = std::mem_fn(&Audio::setAudioDevice);
            member(qobject_cast<Audio *>(m_doc->function(action.m_objID)), value->toString());
        }
        break;

        /* *********************** Video editing actions *********************** */

        case VideoSetSource:
        {
            auto member = std::mem_fn(&Video::setSourceUrl);
            member(qobject_cast<Video *>(m_doc->function(action.m_objID)), value->toString());
        }
        break;
        case VideoSetScreenIndex:
        {
            auto member = std::mem_fn(&Video::setScreen);
            member(qobject_cast<Video *>(m_doc->function(action.m_objID)), value->toInt());
        }
        break;
        case VideoSetFullscreen:
        {
            auto member = std::mem_fn(&Video::setFullscreen);
            member(qobject_cast<Video *>(m_doc->function(action.m_objID)), value->toBool());
        }
        break;
        case VideoSetGeometry:
        {
            auto member = std::mem_fn(&Video::setCustomGeometry);
            member(qobject_cast<Video *>(m_doc->function(action.m_objID)), value->toRect());
        }
        break;
        case VideoSetRotation:
        {
            QVector3D rotation = value->value<QVector3D>();
            auto member = std::mem_fn(&Video::setRotation);
            member(qobject_cast<Video *>(m_doc->function(action.m_objID)), rotation);
        }
        break;
        case VideoSetLayer:
        {
            auto member = std::mem_fn(&Video::setZIndex);
            member(qobject_cast<Video *>(m_doc->function(action.m_objID)), value->toInt());
        }
        break;

        /* *********************** Script editing actions *********************** */

        case ScriptSetContent:
        {
            auto member = std::mem_fn(&Script::setData);
            member(qobject_cast<Script *>(m_doc->function(action.m_objID)), value->toString());
        }
        break;

        /* ************************ Show Manager actions ************************** */

        case ShowManagerAddTrack:
            processBufferedAction(undo ? ShowManagerDeleteTrack : ShowManagerAddTrack, action.m_objID, action.m_newValue);
            return undo ? ShowManagerDeleteTrack : ShowManagerAddTrack;

        case ShowManagerDeleteTrack:
            processBufferedAction(undo ? ShowManagerAddTrack : ShowManagerDeleteTrack, action.m_objID, action.m_oldValue);
            return undo ? ShowManagerAddTrack : ShowManagerDeleteTrack;

        case ShowManagerAddFunction:
            processBufferedAction(undo ? ShowManagerDeleteFunction : ShowManagerAddFunction, action.m_objID, action.m_newValue);
            return undo ? ShowManagerDeleteFunction : ShowManagerAddFunction;

        case ShowManagerDeleteFunction:
            processBufferedAction(undo ? ShowManagerAddFunction : ShowManagerDeleteFunction, action.m_objID, action.m_oldValue);
            return undo ? ShowManagerAddFunction : ShowManagerDeleteFunction;

        case ShowManagerItemSetStartTime:
        {
            Show *show = m_showManager->currentShow();
            if (show != nullptr)
            {
                ShowFunction *sf = show->showFunction(action.m_objID);
                if (sf != nullptr)
                    sf->setStartTime(undo ? action.m_oldValue.toUInt() : action.m_newValue.toUInt());
            }
        }
        break;

        case ShowManagerItemSetDuration:
        {
            Show *show = m_showManager->currentShow();
            if (show != nullptr)
            {
                ShowFunction *sf = show->showFunction(action.m_objID);
                if (sf != nullptr)
                    sf->setDuration(undo ? action.m_oldValue.toUInt() : action.m_newValue.toUInt());
            }
        }
        break;

        case ShowManagerItemSetLock:
        {
            Show *show = m_showManager->currentShow();
            if (show != nullptr)
            {
                ShowFunction *sf = show->showFunction(action.m_objID);
                if (sf != nullptr)
                    sf->setLocked(value->toBool());
            }
        }
        break;

        case ShowManagerSetTimeDivision:
        {
            Show *show = qobject_cast<Show *>(m_doc->function(action.m_objID));
            Show::TimeDivision division = Show::TimeDivision(value->toInt());
            if (show == nullptr)
                break;

            if (show == m_showManager->currentShow())
            {
                m_showManager->setTimeDivision(division);
            }
            else
            {
                show->setTimeDivisionType(division);
                show->setTempoType(division == Show::Time ? Function::Time : Function::Beats);
            }
        }
        break;

        case ShowManagerTrackSetMute:
        {
            Show *show = qobject_cast<Show *>(m_doc->function(action.m_objID));
            UIntPair pairValue = value->value<UIntPair>(); // track ID on first, mute flag on second
            Track *track = show ? show->track(pairValue.first) : nullptr;
            if (track != nullptr)
                track->setMute(pairValue.second ? true : false);
        }
        break;

        case ShowManagerMoveTrack:
        {
            Show *show = qobject_cast<Show *>(m_doc->function(action.m_objID));
            UIntPair pairValue = value->value<UIntPair>(); // track ID on first, direction on second
            Track *track = show ? show->track(pairValue.first) : nullptr;
            if (track == nullptr)
                break;

            show->moveTrack(track, int(pairValue.second));
            if (show == m_showManager->currentShow())
                m_showManager->refreshView();
        }
        break;

        case ShowManagerItemSetTrack:
        {
            Show *show = m_showManager->currentShow();
            if (show != nullptr)
            {
                ShowFunction *sf = show->showFunction(action.m_objID);
                if (sf != nullptr)
                    m_showManager->moveShowItemToTrack(sf, value->toInt());
            }
        }
        break;

        /* ************************* Simple Desk actions ************************** */

        case SimpleDeskSetChannel:
        {
            SceneValue scv = value->value<SceneValue>();
            if (scv.channel == QLCChannel::invalid())
            {
                SceneValue newVal = action.m_newValue.value<SceneValue>();
                m_simpleDesk->resetAbsoluteChannel(newVal.channel);
            }
            else
                m_simpleDesk->setAbsoluteChannelValue(scv.channel, scv.value);
        }
        break;
        case SimpleDeskResetChannel:
        {
            SceneValue scv = value->value<SceneValue>();
            if (undo)
                m_simpleDesk->setAbsoluteChannelValue(scv.channel, scv.value);
            else
                m_simpleDesk->resetAbsoluteChannel(scv.channel);
        }
        break;
        case SimpleDeskResetUniverse:
        {
            if (undo)
            {
                for (const QVariant &val : value->toList())
                {
                    SceneValue scv = val.value<SceneValue>();
                    m_simpleDesk->setAbsoluteChannelValue(scv.channel, scv.value);
                }
            }
            else
                m_simpleDesk->resetUniverse(value->toInt());
        }
        break;

        /* ******************* Virtual console editing actions ******************** */

        case VCWidgetCreate:
            processBufferedAction(undo ? VCWidgetDelete : VCWidgetCreate, action.m_objID, action.m_newValue);
            return undo ? VCWidgetDelete : VCWidgetCreate;

        case VCWidgetDelete:
            processBufferedAction(undo ? VCWidgetCreate : VCWidgetDelete, action.m_objID, action.m_oldValue);
            return undo ? VCWidgetCreate : VCWidgetDelete;

        case VCWidgetGeometry:
        {
            auto member = std::mem_fn(&VCWidget::setGeometry);
            member(qobject_cast<VCWidget *>(m_virtualConsole->widget(action.m_objID)), value->toRectF());
        }
        break;
        case VCWidgetReparent:
        {
            VCWidget *widget = qobject_cast<VCWidget *>(m_virtualConsole->widget(action.m_objID));
            VCFrame *targetFrame = qobject_cast<VCFrame *>(m_virtualConsole->widget(value->toUInt()));
            m_virtualConsole->reparentWidget(widget, targetFrame);
        }
        break;
        case VCWidgetCaption:
        {
            auto member = std::mem_fn(&VCWidget::setCaption);
            member(qobject_cast<VCWidget *>(m_virtualConsole->widget(action.m_objID)), value->toString());
        }
        break;
        case VCWidgetBackgroundColor:
        {
            auto member = std::mem_fn(&VCWidget::setBackgroundColor);
            member(qobject_cast<VCWidget *>(m_virtualConsole->widget(action.m_objID)), value->value<QColor>());
        }
        break;
        case VCWidgetBackgroundImage:
        {
            auto member = std::mem_fn(&VCWidget::setBackgroundImage);
            member(qobject_cast<VCWidget *>(m_virtualConsole->widget(action.m_objID)), value->toString());
        }
        break;
        case VCWidgetForegroundColor:
        {
            auto member = std::mem_fn(&VCWidget::setForegroundColor);
            member(qobject_cast<VCWidget *>(m_virtualConsole->widget(action.m_objID)), value->value<QColor>());
        }
        break;
        case VCWidgetFont:
        {
            auto member = std::mem_fn(&VCWidget::setFont);
            member(qobject_cast<VCWidget *>(m_virtualConsole->widget(action.m_objID)), value->value<QFont>());
        }
        break;
        case VCWidgetZIndex:
        {
            auto member = std::mem_fn(&VCWidget::setZIndex);
            member(qobject_cast<VCWidget *>(m_virtualConsole->widget(action.m_objID)), value->toInt());
        }
        break;

        case VCButtonSetActionType:
        {
            auto member = std::mem_fn(&VCButton::setActionType);
            member(qobject_cast<VCButton *>(m_virtualConsole->widget(action.m_objID)), VCButton::ButtonAction(value->toInt()));
        }
        break;
        case VCButtonSetFunctionID:
        {
            auto member = std::mem_fn(&VCButton::setFunctionID);
            member(qobject_cast<VCButton *>(m_virtualConsole->widget(action.m_objID)), value->toUInt());
        }
        break;
        case VCButtonEnableStartupIntensity:
        {
            auto member = std::mem_fn(&VCButton::setStartupIntensityEnabled);
            member(qobject_cast<VCButton *>(m_virtualConsole->widget(action.m_objID)), value->toBool());
        }
        break;
        case VCButtonSetStartupIntensity:
        {
            auto member = std::mem_fn(&VCButton::setStartupIntensity);
            member(qobject_cast<VCButton *>(m_virtualConsole->widget(action.m_objID)), value->toReal());
        }
        break;

        case VCSliderSetMode:
        {
            auto member = std::mem_fn(&VCSlider::setSliderMode);
            member(qobject_cast<VCSlider *>(m_virtualConsole->widget(action.m_objID)), VCSlider::SliderMode(value->toInt()));
        }
        break;
        case VCSliderSetWidgetStyle:
        {
            auto member = std::mem_fn(&VCSlider::setWidgetStyle);
            member(qobject_cast<VCSlider *>(m_virtualConsole->widget(action.m_objID)),
                   VCSlider::SliderWidgetStyle(value->toInt()));
        }
        break;
        case VCSliderSetDisplayStyle:
        {
            auto member = std::mem_fn(&VCSlider::setValueDisplayStyle);
            member(qobject_cast<VCSlider *>(m_virtualConsole->widget(action.m_objID)), VCSlider::ValueDisplayStyle(value->toInt()));
        }
        break;
        case VCSliderSetInverted:
        {
            auto member = std::mem_fn(&VCSlider::setInvertedAppearance);
            member(qobject_cast<VCSlider *>(m_virtualConsole->widget(action.m_objID)), value->toBool());
        }
        break;
        case VCSliderSetFunctionID:
        {
            auto member = std::mem_fn(&VCSlider::setControlledFunction);
            member(qobject_cast<VCSlider *>(m_virtualConsole->widget(action.m_objID)), value->toUInt());
        }
        break;
        case VCSliderSetControlledAttribute:
        {
            auto member = std::mem_fn(&VCSlider::setControlledAttribute);
            member(qobject_cast<VCSlider *>(m_virtualConsole->widget(action.m_objID)), value->toInt());
        }
        break;
        case VCSliderSetLowLimit:
        {
            auto member = std::mem_fn(&VCSlider::setRangeLowLimit);
            member(qobject_cast<VCSlider *>(m_virtualConsole->widget(action.m_objID)), value->toReal());
        }
        break;
        case VCSliderSetHighLimit:
        {
            auto member = std::mem_fn(&VCSlider::setRangeHighLimit);
            member(qobject_cast<VCSlider *>(m_virtualConsole->widget(action.m_objID)), value->toReal());
        }
        break;

        case VCCueListSetChaserID:
        {
            auto member = std::mem_fn(&VCCueList::setChaserID);
            member(qobject_cast<VCCueList *>(m_virtualConsole->widget(action.m_objID)), value->toUInt());
        }
        break;

        /* ******************* Virtual Console live actions ******************* */
        case VCButtonSetPressed:
        {
            auto member = std::mem_fn(&VCButton::requestStateChange);
            member(qobject_cast<VCButton *>(m_virtualConsole->widget(action.m_objID)), action.m_newValue.toBool());
        }
        break;
        case VCSliderSetValue:
        {
            VCSlider *slider = qobject_cast<VCSlider *>(m_virtualConsole->widget(action.m_objID));
            if (slider)
                slider->setValue(value->toInt());
        }
        break;
        case VCSliderButtonPress:
        {
            VCSlider *slider = qobject_cast<VCSlider *>(m_virtualConsole->widget(action.m_objID));
            if (slider)
                slider->flashFunction(value->toBool());
        }
        break;
        case FunctionStart:
        {
            Function *function = m_doc->function(action.m_objID);
            if (function != nullptr)
                function->start(m_doc->masterTimer(), FunctionParent::master());
        }
        break;
        case FunctionStop:
        {
            Function *function = m_doc->function(action.m_objID);
            if (function != nullptr)
                function->stop(FunctionParent::master());
        }
        break;
        case ChaserSetAction:
        {
            Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(action.m_objID));
            UIntPair pairValue = value->value<UIntPair>(); // action type on first, step index on second
            if (chaser == nullptr)
                break;

            // the same action built by ChaserEditor
            ChaserAction chAction;
            chAction.m_action = ChaserActionType(pairValue.first);
            chAction.m_stepIndex = int(pairValue.second);
            chAction.m_masterIntensity = 1.0;
            chAction.m_stepIntensity = 1.0;
            chAction.m_fadeMode = Chaser::FromFunction;
            chaser->setAction(chAction);
        }
        break;
        case SequenceSetPlaybackIndex:
        {
            UIntPair pairValue = value->value<UIntPair>(); // previous index on first, new index on second
            ChaserEditor::loadSequenceStep(m_doc, qobject_cast<Chaser *>(m_doc->function(action.m_objID)),
                                           int(pairValue.first), int(pairValue.second));
        }
        break;
        case SceneEditorSetHighlight:
        {
            // a single value is not received as a list
            QVariantList values;
            if (value->metaType().id() == QMetaType::QVariantList)
                values = value->toList();
            else if (value->canConvert<SceneValue>())
                values.append(*value);

            if (m_highlightSource == nullptr)
                m_highlightSource = new GenericDMXSource(m_doc);

            if (values.isEmpty())
            {
                m_highlightSource->setOutputEnabled(false);
                m_highlightSource->unsetAll();
                break;
            }

            for (const QVariant &val : values)
            {
                SceneValue scv = val.value<SceneValue>();
                m_highlightSource->set(scv.fxi, scv.channel, scv.value);
            }
            m_highlightSource->setOutputEnabled(true);
        }
        break;
        case VCCueListPlayClicked:
        {
            VCCueList *cueList = qobject_cast<VCCueList *>(m_virtualConsole->widget(action.m_objID));
            if (cueList)
                cueList->playClicked();
        }
        break;
        case VCCueListStopClicked:
        {
            VCCueList *cueList = qobject_cast<VCCueList *>(m_virtualConsole->widget(action.m_objID));
            if (cueList)
                cueList->stopClicked();
        }
        break;
        case VCCueListNextClicked:
        {
            VCCueList *cueList = qobject_cast<VCCueList *>(m_virtualConsole->widget(action.m_objID));
            if (cueList)
                cueList->nextClicked();
        }
        break;
        case VCCueListPreviousClicked:
        {
            VCCueList *cueList = qobject_cast<VCCueList *>(m_virtualConsole->widget(action.m_objID));
            if (cueList)
                cueList->previousClicked();
        }
        break;
        case VCCueListSetIndex:
        {
            VCCueList *cueList = qobject_cast<VCCueList *>(m_virtualConsole->widget(action.m_objID));
            if (cueList)
                cueList->setPlaybackIndex(value->toInt());
        }
        break;
        case VCCueListSideFaderLevel:
        {
            VCCueList *cueList = qobject_cast<VCCueList *>(m_virtualConsole->widget(action.m_objID));
            if (cueList)
                cueList->setSideFaderLevel(value->toInt());
        }
        break;
        case VCSpeedDialSetTime:
        {
            VCSpeedDial *speedDial = qobject_cast<VCSpeedDial *>(m_virtualConsole->widget(action.m_objID));
            if (speedDial)
                speedDial->setCurrentTime(value->toUInt());
        }
        break;
        case VCSpeedDialSetFactor:
        {
            VCSpeedDial *speedDial = qobject_cast<VCSpeedDial *>(m_virtualConsole->widget(action.m_objID));
            if (speedDial)
                speedDial->setCurrentFactor(VCSpeedDial::SpeedMultiplier(value->toInt()));
        }
        break;
        case VCSpeedDialApply:
        {
            VCSpeedDial *speedDial = qobject_cast<VCSpeedDial *>(m_virtualConsole->widget(action.m_objID));
            if (speedDial)
                speedDial->applyFunctionsTime();
        }
        break;
        case VCXYPadSetPosition:
        {
            VCXYPad *xyPad = qobject_cast<VCXYPad *>(m_virtualConsole->widget(action.m_objID));
            if (xyPad)
                xyPad->setCurrentPosition(value->toPointF());
        }
        break;
        case VCXYPadSetGeometry:
        {
            VCXYPad *xyPad = qobject_cast<VCXYPad *>(m_virtualConsole->widget(action.m_objID));
            if (xyPad)
            {
                // QRectF carries the rubber band ranges: horizontal on x/width, vertical on y/height
                QRectF range = value->toRectF();
                xyPad->setHorizontalRange(QPointF(range.x(), range.width()));
                xyPad->setVerticalRange(QPointF(range.y(), range.height()));
            }
        }
        break;
        case VCXYPadActivatePreset:
        {
            VCXYPad *xyPad = qobject_cast<VCXYPad *>(m_virtualConsole->widget(action.m_objID));
            if (xyPad)
                xyPad->applyPreset(value->toUInt());
        }
        break;
        case VCXYPadSetFloorPosition:
        {
            VCXYPad *xyPad = qobject_cast<VCXYPad *>(m_virtualConsole->widget(action.m_objID));
            if (xyPad)
                xyPad->setFloorPosition(value->value<QVector3D>());
        }
        break;
        case VCAudioTriggersSetCaptureEnabled:
        {
            VCAudioTriggers *audioTriggers = qobject_cast<VCAudioTriggers *>(m_virtualConsole->widget(action.m_objID));
            if (audioTriggers)
                audioTriggers->setCaptureEnabled(value->toBool());
        }
        break;
        case VCAudioTriggersSetLevel:
        {
            VCAudioTriggers *audioTriggers = qobject_cast<VCAudioTriggers *>(m_virtualConsole->widget(action.m_objID));
            if (audioTriggers)
                audioTriggers->setVolumeLevel(uchar(value->toUInt()));
        }
        break;
        case VCClockSetEnabled:
        {
            VCClock *clock = qobject_cast<VCClock *>(m_virtualConsole->widget(action.m_objID));
            // playPauseTimer toggles the running state and manages the underlying
            // timer, so only trigger it when the requested state actually differs
            if (clock && clock->timerRunning() != value->toBool())
                clock->playPauseTimer();
        }
        break;
        case VCClockReset:
        {
            VCClock *clock = qobject_cast<VCClock *>(m_virtualConsole->widget(action.m_objID));
            if (clock)
                clock->resetTimer();
        }
        break;
        case VCAnimationSetFaderLevel:
        {
            VCAnimation *animation = qobject_cast<VCAnimation *>(m_virtualConsole->widget(action.m_objID));
            if (animation)
                animation->setFaderLevel(value->toInt());
        }
        break;
        case VCAnimationSetAlgorithmIndex:
        {
            VCAnimation *animation = qobject_cast<VCAnimation *>(m_virtualConsole->widget(action.m_objID));
            if (animation)
                animation->setAlgorithmIndex(value->toInt());
        }
        break;
        case VCAnimationSetColor1:
        {
            VCAnimation *animation = qobject_cast<VCAnimation *>(m_virtualConsole->widget(action.m_objID));
            if (animation)
                animation->setColor1(value->value<QColor>());
        }
        break;
        case VCAnimationSetColor2:
        {
            VCAnimation *animation = qobject_cast<VCAnimation *>(m_virtualConsole->widget(action.m_objID));
            if (animation)
                animation->setColor2(value->value<QColor>());
        }
        break;
        case VCAnimationSetColor3:
        {
            VCAnimation *animation = qobject_cast<VCAnimation *>(m_virtualConsole->widget(action.m_objID));
            if (animation)
                animation->setColor3(value->value<QColor>());
        }
        break;
        case VCAnimationSetColor4:
        {
            VCAnimation *animation = qobject_cast<VCAnimation *>(m_virtualConsole->widget(action.m_objID));
            if (animation)
                animation->setColor4(value->value<QColor>());
        }
        break;
        case VCAnimationSetColor5:
        {
            VCAnimation *animation = qobject_cast<VCAnimation *>(m_virtualConsole->widget(action.m_objID));
            if (animation)
                animation->setColor5(value->value<QColor>());
        }
        break;
        case VCAnimationActivatePreset:
        {
            VCAnimation *animation = qobject_cast<VCAnimation *>(m_virtualConsole->widget(action.m_objID));
            if (animation)
                animation->applyPreset(value->toUInt());
        }
        break;
        case VCFrameSetDisabled:
        {
            VCFrame *frame = qobject_cast<VCFrame *>(m_virtualConsole->widget(action.m_objID));
            if (frame)
                frame->setDisabled(value->toBool());
        }
        break;
        case VCSliderSetClickAndGoColors:
        {
            VCSlider *slider = qobject_cast<VCSlider *>(m_virtualConsole->widget(action.m_objID));
            QVariantList colors = value->toList();
            if (slider && colors.count() == 2)
                slider->setClickAndGoColors(colors.at(0).value<QColor>(), colors.at(1).value<QColor>());
        }
        break;

        default:
            qWarning() << "Action" << action.m_action << "not implemented!";
        break;
    }

    return action.m_action;
}
