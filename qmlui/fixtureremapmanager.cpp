/*
  Q Light Controller Plus
  fixtureremapmanager.cpp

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
#include <QDebug>

#include "fixtureremapmanager.h"
#include "fixtureremapper.h"
#include "qlcfixturedefcache.h"
#include "qlcfixturemode.h"
#include "qlcfixturedef.h"
#include "qlcchannel.h"
#include "treelistmodel.h"
#include "fixturemanager.h"
#include "fixtureutils.h"
#include "virtualconsole.h"
#include "vcwidget.h"
#include "fixture.h"
#include "app.h"
#include "doc.h"

FixtureRemapManager::FixtureRemapManager(QQuickView *view, Doc *doc, QObject *parent)
    : QObject(parent)
    , m_view(view)
    , m_doc(doc)
    , m_targetDoc(nullptr)
    , m_sourceTree(new TreeListModel(this))
    , m_targetTree(new TreeListModel(this))
{
    m_view->rootContext()->setContextProperty("fixtureRemapManager", this);

    m_targetDoc = new Doc(this);
    m_targetDoc->fixtureDefCache()->load(QLCFixtureDefCache::userDefinitionDirectory());
    m_targetDoc->fixtureDefCache()->loadMap(QLCFixtureDefCache::systemDefinitionDirectory());

    m_targetDoc->inputOutputMap()->removeAllUniverses();
    int index = 0;
    foreach (Universe *uni, m_doc->inputOutputMap()->universes())
    {
        m_targetDoc->inputOutputMap()->addUniverse(uni->id());
        m_targetDoc->inputOutputMap()->setUniverseName(index, uni->name());
        m_targetDoc->inputOutputMap()->startUniverses();
        index++;
    }

    connect(m_sourceTree, &TreeListModel::selectionChanged, this, &FixtureRemapManager::pendingSourceChanged);
    connect(this, &FixtureRemapManager::connectionsChanged, this, &FixtureRemapManager::updateConnectedItems);

    FixtureManager::updateGroupsTree(m_doc, m_sourceTree, "", FixtureManager::ShowChannels);
}

FixtureRemapManager::~FixtureRemapManager()
{
    m_view->rootContext()->setContextProperty("fixtureRemapManager", nullptr);
    delete m_targetDoc;
}

/* -------------------------------------------------------------------------
 * Property getters
 * ------------------------------------------------------------------------- */

QVariant FixtureRemapManager::sourceTreeModel() const
{
    return QVariant::fromValue(m_sourceTree);
}

QVariant FixtureRemapManager::targetTreeModel() const
{
    return QVariant::fromValue(m_targetTree);
}

QVariantList FixtureRemapManager::connections() const
{
    return m_connections;
}

bool FixtureRemapManager::hasPendingSource() const
{
    return !selectedSourceFixtures().isEmpty();
}

QVariantList FixtureRemapManager::selectedSourceFixtures() const
{
    QVariantList list;
    for (const TreeListNode *uniNode : m_sourceTree->children())
        for (const TreeListNode *fxNode : uniNode->children())
            if (uniNode->isSelected() || fxNode->isSelected())
                list.append(FixtureUtils::itemFixtureID(fxNode->id()));
    return list;
}

/* -------------------------------------------------------------------------
 * Private helpers
 * ------------------------------------------------------------------------- */

/** Get the fixture channel represented by $node */
static SceneValue nodeChannel(const TreeListNode *node)
{
    return SceneValue(FixtureUtils::itemFixtureID(node->id()), node->value("chIdx").toUInt());
}

void FixtureRemapManager::rebuildTargetModel()
{
    FixtureManager::updateGroupsTree(m_targetDoc, m_targetTree, "", FixtureManager::ShowChannels);
    updateConnectedItems();
}

void FixtureRemapManager::updateConnectedItems()
{
    QMap<SceneValue, bool> channels;
    for (const QVariant &v : m_connections)
    {
        QVariantMap c = v.toMap();
        channels.insert(SceneValue(c.value("tgtFxId").toUInt(), c.value("tgtCh").toUInt()), true);
    }

    for (const TreeListNode *uniNode : m_targetTree->children())
    {
        for (TreeListNode *fxNode : uniNode->children())
        {
            bool fxConnected = false;
            for (TreeListNode *chNode : fxNode->children())
            {
                bool connected = channels.contains(nodeChannel(chNode));
                m_targetTree->setNodeData(chNode, "connected", connected);
                fxConnected |= connected;
            }
            m_targetTree->setNodeData(fxNode, "connected", fxConnected);
        }
    }
}

/** Get the row of each channel of $tree or, if not visible, the row of its closest visible parent */
static QMap<SceneValue, int> channelRows(const TreeListModel *tree)
{
    QMap<SceneValue, int> rows;
    int row = 0;

    for (const TreeListNode *uniNode : tree->children())
    {
        const int uniRow = row++;
        for (const TreeListNode *fxNode : uniNode->children())
        {
            const int fxRow = uniNode->isExpanded() ? row++ : uniRow;
            for (const TreeListNode *chNode : fxNode->children())
                rows.insert(nodeChannel(chNode), uniNode->isExpanded() && fxNode->isExpanded() ? row++ : fxRow);
        }
    }

    return rows;
}

QVariantList FixtureRemapManager::connectionLines() const
{
    const QMap<SceneValue, int> sourceRows = channelRows(m_sourceTree);
    const QMap<SceneValue, int> targetRows = channelRows(m_targetTree);
    // the channels of collapsed fixtures share the same line
    QMap<QPair<int, int>, QString> lines;

    for (const QVariant &v : m_connections)
    {
        QVariantMap c = v.toMap();
        const SceneValue source(c.value("srcFxId").toUInt(), c.value("srcCh").toUInt());
        const SceneValue target(c.value("tgtFxId").toUInt(), c.value("tgtCh").toUInt());
        const Fixture *fixture = m_doc->fixture(source.fxi);
        const QLCChannel *channel = fixture ? fixture->channel(source.channel) : nullptr;

        if (channel != nullptr && sourceRows.contains(source) && targetRows.contains(target))
            lines.insert({ sourceRows.value(source), targetRows.value(target) },
                         channel->getIconNameFromGroup(channel->group(), true));
    }

    QVariantList list;
    for (auto it = lines.constBegin(); it != lines.constEnd(); ++it)
        list.append(QVariantMap({ { "source", it.key().first }, { "target", it.key().second }, { "icon", it.value() } }));
    return list;
}

/* -------------------------------------------------------------------------
 * QML-invokable methods
 * ------------------------------------------------------------------------- */

void FixtureRemapManager::addTargetFixture(const QString &manufacturer,
                                         const QString &model,
                                         const QString &mode,
                                         const QString &name,
                                         int universe,
                                         int address,
                                         int quantity,
                                         int gap)
{
    QLCFixtureDef  *fxiDef  = m_targetDoc->fixtureDefCache()->fixtureDef(manufacturer, model);
    QLCFixtureMode *fxiMode = fxiDef ? fxiDef->mode(mode) : nullptr;

    int channels = fxiMode ? fxiMode->channels().count() : 1;
    int currentAddress = address;

    for (int i = 0; i < qMax(1, quantity); i++)
    {
        Fixture *fxi = new Fixture(m_targetDoc);
        fxi->setUniverse(universe);
        fxi->setAddress(currentAddress);

        QString fxiName = name.isEmpty() ? model : name;
        if (quantity > 1)
            fxiName = QString("%1 #%2").arg(fxiName).arg(i + 1);
        fxi->setName(fxiName);

        if (fxiDef && fxiMode)
        {
            fxi->setFixtureDefinition(fxiDef, fxiMode);
        }
        else
        {
            QLCFixtureDef  *gDef  = fxi->genericDimmerDef(1);
            QLCFixtureMode *gMode = fxi->genericDimmerMode(gDef, 1);
            fxi->setFixtureDefinition(gDef, gMode);
        }

        if (!m_targetDoc->addFixture(fxi))
        {
            qWarning() << "[FixtureRemapManager] Could not add target fixture" << fxiName;
            delete fxi;
        }

        currentAddress += channels + gap;
    }

    rebuildTargetModel();
}

bool FixtureRemapManager::cloneAndAutoRemap(const QVariantList &srcFxiIds)
{
    bool result = true;
    QList<QPair<quint32, quint32>> clonedPairs;

    for (const QVariant &vId : srcFxiIds)
    {
        quint32 srcFxiId = vId.toUInt();
        Fixture *srcFix = m_doc->fixture(srcFxiId);
        if (!srcFix)
        {
            result = false;
            continue;
        }

        // Check that the address range is free in the target doc
        bool addressFree = true;
        for (quint32 i = 0; i < srcFix->channels(); i++)
        {
            if (m_targetDoc->fixtureForAddress(srcFix->channelAddress(i)) != Fixture::invalidId())
            {
                qWarning() << "[FixtureRemapManager] Clone failed: address already in use for" << srcFix->name();
                addressFree = false;
                break;
            }
        }

        if (!addressFree)
        {
            result = false;
            continue;
        }

        Fixture *tgtFix = new Fixture(m_targetDoc);
        tgtFix->setAddress(srcFix->address());
        tgtFix->setUniverse(srcFix->universe());
        tgtFix->setCrossUniverse(srcFix->crossUniverse());
        tgtFix->setName(srcFix->name());

        const QLCFixtureDef *srcDef = srcFix->fixtureDef();
        if (srcDef && srcDef->manufacturer() == KXMLFixtureGeneric &&
            srcDef->model() == KXMLFixtureGeneric)
        {
            QLCFixtureDef  *gDef  = tgtFix->genericDimmerDef(srcFix->channels());
            QLCFixtureMode *gMode = tgtFix->genericDimmerMode(gDef, srcFix->channels());
            tgtFix->setFixtureDefinition(gDef, gMode);
        }
        else if (srcDef && srcFix->fixtureMode())
        {
            // Look up the definition from the target cache so ownership is correct
            QLCFixtureDef *tgtDef = m_targetDoc->fixtureDefCache()->fixtureDef(
                srcDef->manufacturer(), srcDef->model());
            QLCFixtureMode *tgtMode = tgtDef ? tgtDef->mode(srcFix->fixtureMode()->name()) : nullptr;
            if (tgtDef && tgtMode)
                tgtFix->setFixtureDefinition(tgtDef, tgtMode);
            else
            {
                // RGB panels and project-local definitions are not in the target cache:
                // share the source ones. Doc::replaceFixtures copies/looks them up on apply
                tgtFix->setFixtureDefinition(srcFix->fixtureDef(), srcFix->fixtureMode());
            }
        }

        if (!m_targetDoc->addFixture(tgtFix))
        {
            delete tgtFix;
            result = false;
            continue;
        }

        clonedPairs.append(QPair<quint32, quint32>(srcFxiId, tgtFix->id()));
    }

    if (clonedPairs.isEmpty())
        return result;

    rebuildTargetModel();
    for (const QPair<quint32, quint32> &p : clonedPairs)
        autoConnect(p.first, p.second);

    return result;
}

void FixtureRemapManager::removeTargetFixture(quint32 fxiId)
{
    removeConnectionsForFixture(fxiId);
    m_targetDoc->deleteFixture(fxiId);
    rebuildTargetModel();
}

int FixtureRemapManager::autoConnect(quint32 srcFxiId, quint32 tgtFxiId)
{
    Fixture *srcFxi = m_doc->fixture(srcFxiId);
    Fixture *tgtFxi = m_targetDoc->fixture(tgtFxiId);
    if (!srcFxi || !tgtFxi)
        return 0;

    // Remove only previous connections whose SOURCE matches srcFxiId.
    // Do NOT remove by target ID: source and target docs assign IDs
    // independently starting from 0, so a target fixture ID can equal
    // a source fixture ID numerically without being the same fixture.
    removeConnectionsForSourceFixture(srcFxiId);

    QList<QPair<quint32, quint32>> pairs = m_remapper.autoConnectFixtures(srcFxi, tgtFxi);

    for (const QPair<quint32, quint32> &p : pairs)
    {
        QVariantMap conn;
        conn.insert("srcFxId", srcFxiId);
        conn.insert("srcCh",   p.first);
        conn.insert("tgtFxId", tgtFxiId);
        conn.insert("tgtCh",   p.second);
        m_connections.append(conn);
    }

    emit connectionsChanged();
    return pairs.count();
}

void FixtureRemapManager::connectToTarget(quint32 tgtFxiId, int tgtCh)
{
    const Fixture *tgtFxi = m_targetDoc->fixture(tgtFxiId);
    if (tgtFxi == nullptr)
        return;

    // in the order the channels have been selected
    const QList<TreeListNode *> nodes = m_sourceTree->selectedNodes();
    for (const TreeListNode *node : nodes)
    {
        if (node->type() != App::ChannelDragItem || tgtCh >= (int)tgtFxi->channels())
            continue;

        const SceneValue source = nodeChannel(node);
        addConnection(source.fxi, source.channel, tgtFxiId, (quint32)tgtCh++);
    }

    m_sourceTree->setSelection({});
}

void FixtureRemapManager::connectFixtureToFixture(quint32 tgtFxiId)
{
    const QVariantList sources = selectedSourceFixtures();

    // pair the selected source fixtures with the clicked target fixture
    // and the ones following it, in tree order
    int srcIdx = 0;
    bool found = false;
    for (const TreeListNode *uniNode : m_targetTree->children())
    {
        for (const TreeListNode *fxNode : uniNode->children())
        {
            quint32 id = FixtureUtils::itemFixtureID(fxNode->id());
            if (id == tgtFxiId)
                found = true;

            if (found && srcIdx < sources.count())
                autoConnect(sources.at(srcIdx++).toUInt(), id);
        }
    }

    m_sourceTree->setSelection({});
}

void FixtureRemapManager::addConnection(quint32 srcFxiId, quint32 srcCh,
                                      quint32 tgtFxiId, quint32 tgtCh)
{
    // Avoid exact duplicates
    for (const QVariant &v : m_connections)
    {
        QVariantMap c = v.toMap();
        if (c.value("srcFxId").toUInt() == srcFxiId &&
            c.value("srcCh").toUInt()   == srcCh    &&
            c.value("tgtFxId").toUInt() == tgtFxiId &&
            c.value("tgtCh").toUInt()   == tgtCh)
            return;
    }

    m_remapper.addChannelRemap(srcFxiId, srcCh, tgtFxiId, tgtCh);

    QVariantMap conn;
    conn.insert("srcFxId", srcFxiId);
    conn.insert("srcCh",   srcCh);
    conn.insert("tgtFxId", tgtFxiId);
    conn.insert("tgtCh",   tgtCh);
    m_connections.append(conn);

    emit connectionsChanged();
}

void FixtureRemapManager::removeConnection(int idx)
{
    if (idx < 0 || idx >= m_connections.count())
        return;

    // Rebuild the remapper lists from scratch (simplest approach)
    m_connections.removeAt(idx);
    m_remapper.reset();
    for (const QVariant &v : m_connections)
    {
        QVariantMap c = v.toMap();
        m_remapper.addChannelRemap(c.value("srcFxId").toUInt(),
                                   c.value("srcCh").toUInt(),
                                   c.value("tgtFxId").toUInt(),
                                   c.value("tgtCh").toUInt());
    }

    emit connectionsChanged();
}

void FixtureRemapManager::removeConnectionsForSourceFixture(quint32 srcFxiId)
{
    bool changed = false;
    for (int i = m_connections.count() - 1; i >= 0; i--)
    {
        if (m_connections.at(i).toMap().value("srcFxId").toUInt() == srcFxiId)
        {
            m_connections.removeAt(i);
            changed = true;
        }
    }

    if (changed)
    {
        m_remapper.reset();
        for (const QVariant &v : m_connections)
        {
            QVariantMap c = v.toMap();
            m_remapper.addChannelRemap(c.value("srcFxId").toUInt(),
                                       c.value("srcCh").toUInt(),
                                       c.value("tgtFxId").toUInt(),
                                       c.value("tgtCh").toUInt());
        }
        emit connectionsChanged();
    }
}

void FixtureRemapManager::removeConnectionsForFixture(quint32 fxiId)
{
    // Called when a TARGET fixture is removed from the right panel.
    // Only match the target side — source and target IDs are independent
    // numeric spaces (both start from 0 in their respective Doc instances).
    bool changed = false;
    for (int i = m_connections.count() - 1; i >= 0; i--)
    {
        QVariantMap c = m_connections.at(i).toMap();
        if (c.value("tgtFxId").toUInt() == fxiId)
        {
            m_connections.removeAt(i);
            changed = true;
        }
    }

    if (changed)
    {
        // Rebuild remapper lists
        m_remapper.reset();
        for (const QVariant &v : m_connections)
        {
            QVariantMap c = v.toMap();
            m_remapper.addChannelRemap(c.value("srcFxId").toUInt(),
                                       c.value("srcCh").toUInt(),
                                       c.value("tgtFxId").toUInt(),
                                       c.value("tgtCh").toUInt());
        }
        emit connectionsChanged();
    }
}


void FixtureRemapManager::applyRemap()
{
    if (m_targetDoc->fixtures().isEmpty())
    {
        qWarning() << "[FixtureRemapManager] No target fixtures defined — nothing to apply.";
        return;
    }

    const QList<SceneValue> &srcList = m_remapper.sourceList();
    const QList<SceneValue> &tgtList = m_remapper.targetList();

    QMultiMap<SceneValue, SceneValue> channelRemap;
    for (int i = 0; i < srcList.count(); i++)
        channelRemap.insert(srcList.at(i), tgtList.at(i));

    m_remapper.applyRemap(m_doc, m_targetDoc->fixtures());

    /* Remap Virtual Console widgets */
    VirtualConsole *vc = qobject_cast<App *>(m_view)->virtualConsole();
    if (vc != nullptr)
    {
        QVariantList widgets = vc->widgetsList();
        for (const QVariant &vWidget : widgets)
        {
            VCWidget *widget = vWidget.toMap().value("classRef").value<VCWidget *>();
            if (widget != nullptr)
                widget->remapChannels(channelRemap);
        }
    }

    emit remapApplied();
    reset();
}

void FixtureRemapManager::reset()
{
    m_remapper.reset();
    m_connections.clear();

    // Re-create target doc
    delete m_targetDoc;
    m_targetDoc = new Doc(this);
    m_targetDoc->fixtureDefCache()->load(QLCFixtureDefCache::userDefinitionDirectory());
    m_targetDoc->fixtureDefCache()->loadMap(QLCFixtureDefCache::systemDefinitionDirectory());

    m_targetDoc->inputOutputMap()->removeAllUniverses();
    int index = 0;
    foreach (Universe *uni, m_doc->inputOutputMap()->universes())
    {
        m_targetDoc->inputOutputMap()->addUniverse(uni->id());
        m_targetDoc->inputOutputMap()->setUniverseName(index, uni->name());
        m_targetDoc->inputOutputMap()->startUniverses();
        index++;
    }

    // do not keep the expanded and selected items
    m_sourceTree->clear();
    m_targetTree->clear();

    FixtureManager::updateGroupsTree(m_doc, m_sourceTree, "", FixtureManager::ShowChannels);

    emit connectionsChanged();
}
