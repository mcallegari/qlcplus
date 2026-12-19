/*
  Q Light Controller Plus
  mainviewdmx.cpp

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

#include <QDebug>
#include <QSettings>
#include <QByteArray>
#include <QQuickItem>
#include <QQmlContext>
#include <QQmlComponent>

#include "mainviewdmx.h"
#include "fixtureutils.h"
#include "qlcfixturemode.h"
#include "monitorproperties.h"
#include "doc.h"

#define SETTINGS_DMX_SHOWADDRESSES     "dmxview/showaddresses"
#define SETTINGS_DMX_RELATIVEADDRESSES "dmxview/relativeaddresses"

MainViewDMX::MainViewDMX(QQuickView *view, Doc *doc, QObject *parent)
    : PreviewContext(view, doc, "DMX", parent)
    , m_showAddresses(false)
    , m_relativeAddresses(false)
{
    setContextResource("qrc:/DMXView.qml");
    setContextTitle(tr("DMX View"));

    QSettings settings;
    m_showAddresses = settings.value(SETTINGS_DMX_SHOWADDRESSES, false).toBool();
    m_relativeAddresses = settings.value(SETTINGS_DMX_RELATIVEADDRESSES, false).toBool();

    fixtureComponent = new QQmlComponent(m_view->engine(), QUrl("qrc:/FixtureDMXItem.qml"));
    if (fixtureComponent->isError())
        qDebug() << fixtureComponent->errors();
}

MainViewDMX::~MainViewDMX()
{
    reset();
}

void MainViewDMX::enableContext(bool enable)
{
    PreviewContext::enableContext(enable);
    if (enable == true)
        slotRefreshView();
}

void MainViewDMX::setUniverseFilter(quint32 universeFilter)
{
    PreviewContext::setUniverseFilter(universeFilter);

    if (!isEnabled())
        return;

    QMapIterator<quint32, QPointer<QQuickItem>> it(m_itemsMap);
    while (it.hasNext())
    {
        it.next();
        quint32 fxID = it.key();
        QQuickItem *fxItem = it.value();
        Fixture *fixture = m_doc->fixture(fxID);
        if (fixture == nullptr || fxItem == nullptr)
            continue;

        if (universeFilter == Universe::invalid() || fixture->universe() == universeFilter)
            fxItem->setProperty("visible", true);
        else
            fxItem->setProperty("visible", false);
    }
}

void MainViewDMX::reset()
{
    QMapIterator<quint32, QPointer<QQuickItem>> it(m_itemsMap);
    while (it.hasNext())
    {
        it.next();
        Fixture *fixture = m_doc->fixture(it.key());
        if (fixture)
            disconnect(fixture, SIGNAL(aliasChanged()), this, SLOT(slotAliasChanged()));
        delete it.value().data();
    }
    m_itemsMap.clear();
}

void MainViewDMX::createFixtureItem(quint32 fxID)
{
    if (isEnabled() == false)
        return;

    qDebug() << "[MainViewDMX] Creating fixture with ID" << fxID;

    Fixture *fixture = m_doc->fixture(fxID);
    if (fixture == nullptr)
        return;

    QQuickItem *newFixtureItem = qobject_cast<QQuickItem*>(fixtureComponent->create());
    MonitorProperties *monProps = m_doc->monitorProperties();
    quint32 itemFlags = monProps->fixtureFlags(fxID, 0, 0);

    if (monProps->containsFixture(fxID) == false)
        monProps->setFixturePosition(fxID, 0, 0, QVector3D(0, 0, 0));

    newFixtureItem->setParentItem(contextItem());

    // keep the items sorted by universe and DMX address
    quint64 newKey = (quint64(fixture->universe()) << 32) | fixture->address();
    for (QQuickItem *child : contextItem()->childItems())
    {
        if (child == newFixtureItem)
            continue;
        Fixture *other = child->property("fixtureObj").value<Fixture *>();
        if (other == nullptr)
            continue;
        quint64 otherKey = (quint64(other->universe()) << 32) | other->address();
        if (otherKey > newKey)
        {
            newFixtureItem->stackBefore(child);
            break;
        }
    }
    newFixtureItem->setProperty("fixtureObj", QVariant::fromValue(fixture));
    bool isVisible = !(itemFlags & MonitorProperties::HiddenFlag) &&
                     (m_universeFilter == Universe::invalid() || fixture->universe() == m_universeFilter);
    newFixtureItem->setProperty("visible", isVisible);

    // and finally add the new item to the items map
    m_itemsMap[fxID] = newFixtureItem;

    updateFixture(fixture);

    connect(fixture, SIGNAL(aliasChanged()), this, SLOT(slotAliasChanged()));
}

void MainViewDMX::setFixtureFlags(quint32 itemID, quint32 flags)
{
    quint32 fixtureID = FixtureUtils::itemFixtureID(itemID);
    quint16 headIndex = FixtureUtils::itemHeadIndex(itemID);
    quint16 linkedIndex = FixtureUtils::itemLinkedIndex(itemID);

    if (headIndex || linkedIndex)
        return;

    QQuickItem *fxItem = m_itemsMap.value(fixtureID);
    if (fxItem == nullptr)
        return;

    fxItem->setProperty("visible", (flags & MonitorProperties::HiddenFlag) ? false : true);
}

void MainViewDMX::updateFixture(Fixture *fixture)
{
    if (isEnabled() == false || fixture == nullptr)
        return;

    QQuickItem *fxItem = m_itemsMap.value(fixture->id());
    if (fxItem == nullptr)
        return;

    QByteArray fxValues = fixture->channelValues();
    QVariantList dmxValues;

    int channelsCount = (int)fixture->channels();
    int valuesCount = fxValues.size();

    for (int i = 0; i < channelsCount; i++)
    {
        uchar value = i < valuesCount ? (uchar)fxValues.at(i) : 0;
        dmxValues.append(QString::number(value));
    }

    fxItem->setProperty("values", QVariant::fromValue(dmxValues));
}

void MainViewDMX::updateFixtureSelection(QList<quint32>fixtures)
{
    QMapIterator<quint32, QPointer<QQuickItem>> it(m_itemsMap);
    while (it.hasNext())
    {
        it.next();
        quint32 itemID = FixtureUtils::fixtureItemID(it.key(), 0, 0);
        QQuickItem *fxItem = it.value();
        if (fxItem == nullptr)
            continue;

        if (fixtures.contains(itemID))
            fxItem->setProperty("isSelected", true);
        else
            fxItem->setProperty("isSelected", false);
    }
}

void MainViewDMX::updateFixtureSelection(quint32 fxID, bool enable)
{
    if (isEnabled() == false || m_itemsMap.contains(fxID) == false)
        return;

    QQuickItem *fxItem = m_itemsMap.value(fxID);
    if (fxItem)
        fxItem->setProperty("isSelected", enable);
}

void MainViewDMX::removeFixtureItem(quint32 fxID)
{
    if (isEnabled() == false || m_itemsMap.contains(fxID) == false)
        return;

    delete m_itemsMap.take(fxID).data();
}

bool MainViewDMX::showAddresses() const
{
    return m_showAddresses;
}

void MainViewDMX::setShowAddresses(bool showAddresses)
{
    if (m_showAddresses == showAddresses)
        return;

    m_showAddresses = showAddresses;
    QSettings settings;
    settings.setValue(SETTINGS_DMX_SHOWADDRESSES, m_showAddresses);
    emit showAddressesChanged(m_showAddresses);
}

bool MainViewDMX::relativeAddresses() const
{
    return m_relativeAddresses;
}

void MainViewDMX::setRelativeAddresses(bool relativeAddresses)
{
    if (m_relativeAddresses == relativeAddresses)
        return;

    m_relativeAddresses = relativeAddresses;
    QSettings settings;
    settings.setValue(SETTINGS_DMX_RELATIVEADDRESSES, m_relativeAddresses);
    emit relativeAddressesChanged(m_relativeAddresses);
}

void MainViewDMX::slotRefreshView()
{
    if (isEnabled() == false)
        return;

    reset();

    for (Fixture *fixture : m_doc->fixtures())
        createFixtureItem(fixture->id());
}

void MainViewDMX::slotAliasChanged()
{
    if (isEnabled() == false)
        return;

    Fixture *fixture = qobject_cast<Fixture *>(sender());
    if (fixture == nullptr)
        return;

    QQuickItem *fxItem = m_itemsMap.value(fixture->id());
    if (fxItem)
        QMetaObject::invokeMethod(fxItem, "updateChannels");
}
