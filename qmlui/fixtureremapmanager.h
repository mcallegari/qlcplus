/*
  Q Light Controller Plus
  fixtureremapmanager.h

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

#ifndef FIXTUREREMAPMANAGER_H
#define FIXTUREREMAPMANAGER_H

#include <QObject>
#include <QVariant>
#include <QQuickView>

#include "fixtureremapper.h"

class Doc;
class Fixture;
class TreeListModel;

/** @addtogroup qmlui QML UI
 * @{
 */

/**
 * FixtureRemapManager is the QML-facing backend for the fixture remap tool.
 *
 * It owns a temporary target Doc, exposes the source and target
 * fixture/channel trees, manages the channel-level connection
 * table used to draw the bezier curves, and ultimately delegates the apply
 * step to the engine-level FixtureRemapManagerper.
 *
 * Registered as QML context property "FixtureRemapManager".
 */
class FixtureRemapManager final : public QObject
{
    Q_OBJECT

    /** The trees of the source (left) and target (right) fixtures, with their channels.
     *  The items to connect are the ones selected in the source tree.
     *  Target fixtures and channels with at least one connection have a "connected" data */
    Q_PROPERTY(QVariant sourceTreeModel READ sourceTreeModel CONSTANT)
    Q_PROPERTY(QVariant targetTreeModel READ targetTreeModel CONSTANT)

    /** List of active connections for bezier curve rendering.
     *  Each entry is a QVariantMap with keys:
     *    "srcFxId"  uint — source fixture ID
     *    "srcCh"    uint — source channel index
     *    "tgtFxId"  uint — target fixture ID
     *    "tgtCh"    uint — target channel index
     */
    Q_PROPERTY(QVariantList connections READ connections NOTIFY connectionsChanged)

    /** True when at least one source fixture is selected (fixture-level, not channel-level).
     *  In this state clicking a target fixture header auto-connects all channels. */
    Q_PROPERTY(bool hasPendingSource READ hasPendingSource NOTIFY pendingSourceChanged)

    /** IDs of the selected source fixtures, in source tree order. */
    Q_PROPERTY(QVariantList selectedSourceFixtures READ selectedSourceFixtures NOTIFY pendingSourceChanged)

public:
    explicit FixtureRemapManager(QQuickView *view, Doc *doc, QObject *parent = nullptr);
    ~FixtureRemapManager() override;

    // ---- property getters ----
    QVariant sourceTreeModel() const;
    QVariant targetTreeModel() const;
    QVariantList connections() const;
    bool hasPendingSource() const;
    QVariantList selectedSourceFixtures() const;

    // ---- QML-invokable methods ----

    /** Add one or more fixtures to the target doc.
     *  @p universe and @p address are 0-based.
     *  When @p quantity > 1 each fixture is placed @p gap channels apart. */
    Q_INVOKABLE void addTargetFixture(const QString &manufacturer, const QString &model,
                                      const QString &mode, const QString &name,
                                      int universe, int address,
                                      int quantity = 1, int gap = 0);

    /** Remove a target fixture and all its connections. */
    Q_INVOKABLE void removeTargetFixture(quint32 fxiId);

    /** Automatically create channel-level connections between srcFxiId and
     *  tgtFxiId using semantic matching.
     *  Returns the number of connections created. */
    Q_INVOKABLE int autoConnect(quint32 srcFxiId, quint32 tgtFxiId);

    /** Connect the selected source channels to @p tgtCh and the ones following it
     *  in the fixture @p tgtFxiId. Clears the selection on completion. */
    Q_INVOKABLE void connectToTarget(quint32 tgtFxiId, int tgtCh);

    /** Auto-connect the selected source fixtures to @p tgtFxiId and the target
     *  fixtures following it (in list order) using semantic channel matching.
     *  Only valid when hasPendingSource() is true.
     *  Clears the selection on completion. */
    Q_INVOKABLE void connectFixtureToFixture(quint32 tgtFxiId);

    /** Manually add a single channel connection. */
    Q_INVOKABLE void addConnection(quint32 srcFxiId, quint32 srcCh,
                                   quint32 tgtFxiId, quint32 tgtCh);

    /** Remove the connection at index @p idx in the connections list. */
    Q_INVOKABLE void removeConnection(int idx);

    /** Remove all connections where the TARGET fixture is @p fxiId.
     *  Called when a target fixture is deleted from the right panel. */
    Q_INVOKABLE void removeConnectionsForFixture(quint32 fxiId);

    /** Get the lines to draw for the current connections. Each entry has the "source"
     *  and "target" rows of the two trees and the "icon" of the source channel.
     *  Channels that are not visible are on the row of their closest visible parent. */
    Q_INVOKABLE QVariantList connectionLines() const;

    /** Clone the source fixtures @p srcFxiIds into the target doc (same address/universe/
     *  definition) and immediately auto-connect all their channels.
     *  Fixtures whose address range is already occupied in the target doc are skipped.
     *  Returns false if at least one fixture could not be cloned. */
    Q_INVOKABLE bool cloneAndAutoRemap(const QVariantList &srcFxiIds);

    /** Apply the remap to the project (engine remapper + save). */
    Q_INVOKABLE void applyRemap();

    /** Discard all target fixtures and connections. */
    Q_INVOKABLE void reset();

signals:
    void connectionsChanged();
    void pendingSourceChanged();

    /** Emitted when applyRemap() succeeds or reset() is called from the view,
     *  so FixturesAndFunctions.qml can switch back to the previous view. */
    void remapApplied();

private:
    void removeConnectionsForSourceFixture(quint32 srcFxiId);
    /** Rebuild the target tree from m_targetDoc. */
    void rebuildTargetModel();
    /** Update the "connected" data of the target tree. */
    void updateConnectedItems();

    QQuickView *m_view;
    Doc        *m_doc;
    Doc        *m_targetDoc;

    FixtureRemapper m_remapper;

    TreeListModel *m_sourceTree;
    TreeListModel *m_targetTree;

    /** Connection list mirrors m_remapper source/target lists as QVariantMaps. */
    QVariantList m_connections;
};

/** @} */

#endif // FIXTUREREMAPMANAGER_H
