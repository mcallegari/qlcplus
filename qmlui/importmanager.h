/*
  Q Light Controller Plus
  importmanager.h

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

#ifndef IMPORTMANAGER_H
#define IMPORTMANAGER_H

#include <QQuickView>

#include "treelistmodel.h"

class QXmlStreamReader;
class Doc;

class ImportManager final : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QVariant groupsTreeModel READ groupsTreeModel NOTIFY groupsTreeModelChanged)
    Q_PROPERTY(QVariant functionsTreeModel READ functionsTreeModel NOTIFY functionsTreeModelChanged)
    Q_PROPERTY(QString fixtureSearchFilter READ fixtureSearchFilter WRITE setFixtureSearchFilter NOTIFY fixtureSearchFilterChanged)
    Q_PROPERTY(QString functionSearchFilter READ functionSearchFilter WRITE setFunctionSearchFilter NOTIFY functionSearchFilterChanged)

public:
    ImportManager(QQuickView *view, Doc *doc, QObject *parent = 0);
    ~ImportManager();

    bool loadWorkspace(const QString &fileName);

    void apply();

private:
    /**
     * Load workspace contents from the given XML document.
     *
     * @param doc The XML document to load from.
     */
    bool loadXML(QXmlStreamReader &doc);

    /** Get the first available fixture address with a space of $channels positions.
     *  This sets $universe and $address accordingly */
    void getAvailableFixtureAddress(int channels, int &universe, int &address);

    /** Perform the actual import of Fixtures */
    void importFixtures();

    /** Perform the actual import of Palettes */
    void importPalettes();

    /** Recursive method that imports a Function ID
     *  satisfying the Function dependecies first */
    void importFunctionID(quint32 funcID);

    /** Update the checked status of the items of both trees */
    void updateCheckedItems();

private:
    /** Reference to the QML view root */
    QQuickView *m_view;
    /** Reference to the project workspace */
    Doc *m_doc;
    /** Reference to the project where to import from */
    Doc *m_importDoc;

    /** The list of selected Palette IDs */
    QList<quint32> m_paletteIDList;
    /** A map of the Palette IDs that need to be remapped */
    QMap<quint32, quint32> m_paletteIDRemap;

    /*********************************************************************
     * Fixture tree
     *********************************************************************/
public:
    QVariant groupsTreeModel();

    /** Get/Set a string to filter Group/Fixture/Channel names */
    QString fixtureSearchFilter() const;
    void setFixtureSearchFilter(QString searchFilter);

private:
    /** Update a tree suitable to be displayed by the UI */
    void updateFixtureTree();

protected slots:
    /** The user has checked/unchecked an item of the fixture tree */
    void slotFixtureToggled(TreeListNode *node, bool checked);

private:
    /** Data model used by the QML UI to represent groups/fixtures/channels */
    TreeListModel *m_fixtureTree;
    /** A string to filter the displayed fixture tree items */
    QString m_fixtureSearchFilter;
    /** The list of selected Fixture IDs */
    QList<quint32> m_fixtureIDList;
    /** A list of item IDs holding basically linked fixtures */
    QList<quint32> m_itemIDList;
    /** A map of the Fixture IDs that need to be remapped */
    QMap<quint32, quint32> m_fixtureIDRemap;

    /** The list of selected Fixture group IDs */
    QList<quint32> m_fixtureGroupIDList;
    /** A map of the Fixture group IDs that need to be remapped */
    QMap<quint32, quint32> m_fixtureGroupIDRemap;

    /*********************************************************************
     * Function tree
     *********************************************************************/
public:
    QVariant functionsTreeModel();

    /** Get/Set a string to filter Group/Fixture/Channel names */
    QString functionSearchFilter() const;
    void setFunctionSearchFilter(QString searchFilter);

private:
    /** Update a tree suitable to be displayed by the UI */
    void updateFunctionsTree();

    /** Method called recursively to check all the Functions needed
     *  by the Function with the provided $id */
    void checkFunctionDependency(quint32 fid);

protected slots:
    /** The user has checked/unchecked an item of the function tree */
    void slotFunctionToggled(TreeListNode *node, bool checked);

signals:
    /** Notify the listeners that the fixture tree model has changed */
    void groupsTreeModelChanged();
    /** Notify the listeners that the fixture search filter has changed */
    void fixtureSearchFilterChanged();

    /** Notify the listeners that the function tree model has changed */
    void functionsTreeModelChanged();
    /** Notify the listeners that the function search filter has changed */
    void functionSearchFilterChanged();

private:
    /** Data model used by the QML UI to represent groups/fixtures/channels */
    TreeListModel *m_functionTree;
    /** A string to filter the displayed fixture tree items */
    QString m_functionSearchFilter;
    /** The list of selected Function IDs */
    QList<quint32> m_functionIDList;
    /** A map of the Function IDs that need to be remapped */
    QMap<quint32, quint32> m_functionIDRemap;
};
#endif /* IMPORTMANAGER_H */
