/*
  Q Light Controller Plus - Test Unit
  treelistmodel_test.cpp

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

#include <QtTest>
#include <QAbstractItemModelTester>

#include "treelistmodel_test.h"
#include "treelistmodel.h"

#define FOLDER  1
#define LEAF    2

#define NO_ID   TreeListModel::invalidId()

void TreeListModel_Test::init()
{
    m_model = new TreeListModel();
    m_model->enableSorting(true);

    // checks the consistency of all the rows inserted/removed by the tests
    new QAbstractItemModelTester(m_model, QAbstractItemModelTester::FailureReportingMode::QtTest, m_model);
}

void TreeListModel_Test::cleanup()
{
    delete m_model;
}

QStringList TreeListModel_Test::rowLabels() const
{
    QStringList labels;
    for (int i = 0; i < m_model->rowCount(); i++)
    {
        const QVariantMap row = m_model->get(i);
        labels.append(QString(row["depth"].toInt(), '-') + row["label"].toString());
    }
    return labels;
}

void TreeListModel_Test::initial()
{
    QCOMPARE(m_model->rowCount(), 0);
    QCOMPARE(m_model->selectedCount(), 0);
    QVERIFY(m_model->findNode(LEAF, 0) == nullptr);
    QVERIFY(m_model->findContainer(nullptr, "Foo") == nullptr);
    QVERIFY(m_model->get(0).isEmpty());

    // none of these should crash
    m_model->select(3);
    m_model->selectAll();
    m_model->setExpanded(-1, true);
    m_model->removeNode(nullptr);
    m_model->renameNode(nullptr, "Foo");
    m_model->revealNode(nullptr);
    QVERIFY(m_model->moveNode(nullptr, nullptr) == false);
    QCOMPARE(m_model->parentRow(0), -1);
}

void TreeListModel_Test::expandCollapse()
{
    TreeListNode *folder = m_model->addNode(nullptr, FOLDER, NO_ID, "Folder", "icon", true);
    m_model->addNode(folder, LEAF, 1, "A");
    m_model->addNode(folder, LEAF, 2, "B");
    m_model->addNode(nullptr, LEAF, 3, "C");
    QCOMPARE(rowLabels(), QStringList({ "Folder", "C" }));

    QSignalSpy inserted(m_model, &QAbstractItemModel::rowsInserted);
    QSignalSpy removed(m_model, &QAbstractItemModel::rowsRemoved);

    m_model->setExpanded(0, true);
    QCOMPARE(rowLabels(), QStringList({ "Folder", "-A", "-B", "C" }));
    QCOMPARE(inserted.count(), 1);

    // add an item to an expanded folder
    m_model->addNode(folder, LEAF, 4, "AA");
    QCOMPARE(rowLabels(), QStringList({ "Folder", "-A", "-AA", "-B", "C" }));

    m_model->setExpanded(0, false);
    QCOMPARE(rowLabels(), QStringList({ "Folder", "C" }));
    QCOMPARE(removed.count(), 1);

    // items without children cannot be expanded
    m_model->setExpanded(1, true);
    QCOMPARE(m_model->get(1)["isExpanded"].toBool(), false);
}

void TreeListModel_Test::nestedExpand()
{
    TreeListNode *outer = m_model->addNode(nullptr, FOLDER, NO_ID, "Outer", "", true);
    TreeListNode *inner = m_model->addNode(outer, FOLDER, NO_ID, "Inner", "", true);
    m_model->addNode(inner, LEAF, 1, "A");

    // not visible yet, but the state is kept
    m_model->setNodeExpanded(inner, true);
    QCOMPARE(m_model->rowCount(), 1);

    m_model->setNodeExpanded(outer, true);
    QCOMPARE(rowLabels(), QStringList({ "Outer", "-Inner", "--A" }));
    QCOMPARE(m_model->get(2)["path"].toString(), QString("Outer/Inner/A"));

    // this goes after everything that is below Outer
    m_model->addNode(nullptr, LEAF, 2, "B");
    QCOMPARE(rowLabels(), QStringList({ "Outer", "-Inner", "--A", "B" }));
    m_model->addNode(outer, LEAF, 3, "C");
    QCOMPARE(rowLabels(), QStringList({ "Outer", "-Inner", "--A", "-C", "B" }));

    m_model->setNodeExpanded(outer, false);
    m_model->setNodeExpanded(outer, true);
    QCOMPARE(rowLabels(), QStringList({ "Outer", "-Inner", "--A", "-C", "B" }));
}

void TreeListModel_Test::sorting()
{
    m_model->addNode(nullptr, LEAF, 1, "b");
    m_model->addNode(nullptr, LEAF, 2, "A");
    m_model->addNode(nullptr, LEAF, 3, "C");
    m_model->addNode(nullptr, FOLDER, NO_ID, "z", "", true);
    QCOMPARE(rowLabels(), QStringList({ "z", "A", "b", "C" }));

    TreeListModel unsorted;
    unsorted.addNode(nullptr, LEAF, 1, "b");
    unsorted.addNode(nullptr, LEAF, 2, "a");
    QCOMPARE(unsorted.get(0)["label"].toString(), QString("b"));
}

void TreeListModel_Test::duplicates()
{
    // a folder and two items sharing the same name
    TreeListNode *folder = m_model->addNode(nullptr, FOLDER, NO_ID, "Front", "", true);
    m_model->addNode(folder, LEAF, 1, "Foo");
    m_model->addNode(nullptr, LEAF, 2, "Front");
    m_model->addNode(nullptr, LEAF, 3, "Front");
    QCOMPARE(rowLabels(), QStringList({ "Front", "Front", "Front" }));

    QCOMPARE(m_model->findContainer(nullptr, "Front"), folder);
    QCOMPARE(m_model->findNode(LEAF, 3)->id(), quint32(3));

    m_model->removeNode(m_model->findNode(LEAF, 3));
    QCOMPARE(m_model->rowCount(), 2);
    QCOMPARE(m_model->findContainer(nullptr, "Front"), folder);
    QVERIFY(m_model->findNode(LEAF, 1) != nullptr);
    QVERIFY(m_model->findNode(LEAF, 2) != nullptr);
    QVERIFY(m_model->findNode(LEAF, 3) == nullptr);
}

void TreeListModel_Test::rename()
{
    TreeListNode *a = m_model->addNode(nullptr, LEAF, 1, "A");
    m_model->addNode(nullptr, LEAF, 2, "C");
    m_model->addNode(nullptr, LEAF, 3, "E");
    m_model->setSelection({ a });

    QSignalSpy removed(m_model, &QAbstractItemModel::rowsRemoved);

    // same position
    m_model->renameNode(a, "B");
    QCOMPARE(rowLabels(), QStringList({ "B", "C", "E" }));
    QCOMPARE(removed.count(), 0);

    // different position
    m_model->renameNode(a, "D");
    QCOMPARE(rowLabels(), QStringList({ "C", "D", "E" }));
    QCOMPARE(removed.count(), 1);
    QVERIFY(m_model->isSelected(1));
}

void TreeListModel_Test::move()
{
    TreeListNode *one = m_model->addNode(nullptr, FOLDER, NO_ID, "One", "", true);
    TreeListNode *two = m_model->addNode(nullptr, FOLDER, NO_ID, "Two", "", true);
    TreeListNode *leaf = m_model->addNode(one, LEAF, 1, "A");
    m_model->setNodeExpanded(one, true);

    QVERIFY(m_model->moveNode(one, two));
    QCOMPARE(rowLabels(), QStringList({ "Two" }));
    m_model->setNodeExpanded(two, true);
    QCOMPARE(rowLabels(), QStringList({ "Two", "-One", "--A" }));
    QCOMPARE(leaf->path(), QString("Two/One/A"));

    // a folder cannot be moved into itself
    QVERIFY(m_model->moveNode(two, two) == false);
    QVERIFY(m_model->moveNode(two, one) == false);
    QCOMPARE(m_model->rowCount(), 3);

    QVERIFY(m_model->moveNode(leaf, nullptr));
    QCOMPARE(rowLabels(), QStringList({ "Two", "-One", "A" }));
}

void TreeListModel_Test::remove()
{
    TreeListNode *folder = m_model->addNode(nullptr, FOLDER, NO_ID, "Folder", "", true);
    m_model->addNode(folder, LEAF, 1, "A");
    m_model->addNode(nullptr, LEAF, 2, "B");
    m_model->setNodeExpanded(folder, true);

    m_model->removeNode(folder);
    QCOMPARE(rowLabels(), QStringList({ "B" }));
    QVERIFY(m_model->findNode(LEAF, 1) == nullptr);

    m_model->clear();
    QCOMPARE(m_model->rowCount(), 0);
    QVERIFY(m_model->findNode(LEAF, 2) == nullptr);
}

void TreeListModel_Test::update()
{
    m_model->addNode(nullptr, LEAF, 1, "A");
    m_model->select(0);

    QSignalSpy reset(m_model, &QAbstractItemModel::modelReset);
    QSignalSpy inserted(m_model, &QAbstractItemModel::rowsInserted);
    QSignalSpy selection(m_model, &TreeListModel::selectionChanged);

    m_model->beginUpdate();
    m_model->clear();
    TreeListNode *folder = m_model->addNode(nullptr, FOLDER, NO_ID, "Folder", "", true);
    m_model->addNode(folder, LEAF, 1, "A");
    m_model->setNodeExpanded(folder, true);
    m_model->setSelection({ m_model->findNode(LEAF, 1) });
    QCOMPARE(selection.count(), 0);
    m_model->endUpdate();

    QCOMPARE(rowLabels(), QStringList({ "Folder", "-A" }));
    QCOMPARE(reset.count(), 1);
    QCOMPARE(inserted.count(), 0);
    QCOMPARE(selection.count(), 1);
    QVERIFY(m_model->isSelected(1));
}

void TreeListModel_Test::reveal()
{
    TreeListNode *outer = m_model->addNode(nullptr, FOLDER, NO_ID, "Outer", "", true);
    TreeListNode *inner = m_model->addNode(outer, FOLDER, NO_ID, "Inner", "", true);
    TreeListNode *leaf = m_model->addNode(inner, LEAF, 1, "A");

    QSignalSpy spy(m_model, &TreeListModel::revealRequested);
    m_model->revealNode(leaf);
    QCOMPARE(m_model->rowCount(), 3);
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(0).toInt(), 2);
}

void TreeListModel_Test::rows()
{
    TreeListNode *folder = m_model->addNode(nullptr, FOLDER, NO_ID, "Folder", "folder.svg", true);
    m_model->addNode(folder, LEAF, 42, "A", "leaf.svg");
    m_model->setNodeExpanded(folder, true);

    QCOMPARE(m_model->parentRow(1), 0);
    QCOMPARE(m_model->parentRow(0), -1);

    const QVariantMap row = m_model->get(1);
    QCOMPARE(row["type"].toInt(), LEAF);
    QCOMPARE(row["nodeID"].toUInt(), quint32(42));
    QCOMPARE(row["icon"].toString(), QString("leaf.svg"));
    QCOMPARE(row["isContainer"].toBool(), false);
    QCOMPARE(m_model->get(0)["isContainer"].toBool(), true);
    QCOMPARE(m_model->get(0)["isExpanded"].toBool(), true);
}

void TreeListModel_Test::selectSingle()
{
    for (int i = 0; i < 3; i++)
        m_model->addNode(nullptr, LEAF, i, QString::number(i));

    QSignalSpy spy(m_model, &TreeListModel::selectionChanged);

    m_model->select(1);
    m_model->select(2);
    QCOMPARE(m_model->selectedCount(), 1);
    QVERIFY(m_model->isSelected(2));
    QCOMPARE(spy.count(), 2);

    // nothing changes
    m_model->select(2);
    QCOMPARE(spy.count(), 2);

    // empty area
    m_model->select(-1, Qt::ControlModifier);
    QCOMPARE(m_model->selectedCount(), 1);
    m_model->select(-1);
    QCOMPARE(m_model->selectedCount(), 0);
    QVERIFY(m_model->isSelected(2) == false);
}

void TreeListModel_Test::selectToggle()
{
    for (int i = 0; i < 3; i++)
        m_model->addNode(nullptr, LEAF, i, QString::number(i));

    m_model->select(2);
    m_model->select(0, Qt::ControlModifier);

    // items are in the order of selection
    QCOMPARE(m_model->selectedCount(), 2);
    QCOMPARE(m_model->selectedNodes().at(0)->id(), quint32(2));
    QCOMPARE(m_model->selectedNodes().at(1)->id(), quint32(0));

    m_model->select(2, Qt::ControlModifier);
    QCOMPARE(m_model->selectedCount(), 1);
    QVERIFY(m_model->isSelected(2) == false);
    QVERIFY(m_model->isSelected(0));
}

void TreeListModel_Test::selectRange()
{
    for (int i = 0; i < 6; i++)
        m_model->addNode(nullptr, LEAF, i, QString::number(i));

    // no starting point: same as a single selection
    m_model->select(2, Qt::ShiftModifier);
    QCOMPARE(m_model->selectedCount(), 1);

    m_model->select(4, Qt::ShiftModifier);
    QCOMPARE(m_model->selectedCount(), 3);

    // the starting point doesn't change
    m_model->select(0, Qt::ShiftModifier);
    QCOMPARE(m_model->selectedCount(), 3);
    QVERIFY(m_model->isSelected(0));
    QVERIFY(m_model->isSelected(2));
    QVERIFY(m_model->isSelected(3) == false);
    QCOMPARE(m_model->selectedNodes().first()->id(), quint32(2));

    // add another range
    m_model->select(4, Qt::ControlModifier);
    m_model->select(5, Qt::ControlModifier | Qt::ShiftModifier);
    QCOMPARE(m_model->selectedCount(), 5);
    QVERIFY(m_model->isSelected(3) == false);

    // the starting point is gone
    m_model->removeNode(m_model->findNode(LEAF, 4));
    m_model->select(0, Qt::ShiftModifier);
    QCOMPARE(m_model->selectedCount(), 1);
}

void TreeListModel_Test::selectAll()
{
    TreeListNode *folder = m_model->addNode(nullptr, FOLDER, NO_ID, "Folder", "", true);
    m_model->addNode(folder, LEAF, 1, "A");
    m_model->addNode(nullptr, LEAF, 2, "B");

    m_model->selectAll();
    QCOMPARE(m_model->selectedCount(), 2);

    m_model->setNodeExpanded(folder, true);
    m_model->selectAll();
    QCOMPARE(m_model->selectedCount(), 3);
}

void TreeListModel_Test::selectionSurvivesMove()
{
    TreeListNode *folder = m_model->addNode(nullptr, FOLDER, NO_ID, "Folder", "", true);
    TreeListNode *leaf = m_model->addNode(nullptr, LEAF, 1, "A");
    m_model->setSelection({ leaf });

    QSignalSpy spy(m_model, &TreeListModel::selectionChanged);
    m_model->moveNode(leaf, folder);
    m_model->setNodeExpanded(folder, true);
    QVERIFY(m_model->isSelected(1));
    QCOMPARE(m_model->selectedRow(), 1);
    m_model->setNodeExpanded(folder, false);
    QCOMPARE(m_model->selectedRow(), -1);
    QCOMPARE(m_model->selectedCount(), 1);
    QCOMPARE(spy.count(), 0);
}

void TreeListModel_Test::removeSelected()
{
    TreeListNode *folder = m_model->addNode(nullptr, FOLDER, NO_ID, "Folder", "", true);
    m_model->addNode(folder, LEAF, 1, "A");
    m_model->addNode(folder, LEAF, 2, "B");
    m_model->addNode(nullptr, LEAF, 3, "C");
    m_model->setNodeExpanded(folder, true);
    m_model->selectAll();

    QSignalSpy spy(m_model, &TreeListModel::selectionChanged);
    m_model->removeNode(folder);
    QCOMPARE(spy.count(), 1);
    QCOMPARE(m_model->selectedCount(), 1);

    m_model->clear();
    QCOMPARE(spy.count(), 2);
    QCOMPARE(m_model->selectedCount(), 0);
}

void TreeListModel_Test::sameItemTwice()
{
    TreeListNode *first = m_model->addNode(nullptr, FOLDER, 1, "First");
    TreeListNode *second = m_model->addNode(nullptr, FOLDER, 2, "Second");
    TreeListNode *a = m_model->addNode(first, LEAF, 5, "A");
    TreeListNode *b = m_model->addNode(second, LEAF, 5, "A");
    QCOMPARE(m_model->findNodes(LEAF, 5).count(), 2);

    // removing one doesn't affect the other
    m_model->removeNode(a);
    QCOMPARE(m_model->findNodes(LEAF, 5), QList<TreeListNode *>({ b }));
    QCOMPARE(m_model->findNode(LEAF, 5), b);

    m_model->removeNode(second);
    QVERIFY(m_model->findNodes(LEAF, 5).isEmpty());
}

void TreeListModel_Test::nodeData()
{
    TreeListNode *node = m_model->addNode(nullptr, LEAF, 1, "A");
    QVERIFY(node->value("foo").isNull());

    QSignalSpy changed(m_model, &QAbstractItemModel::dataChanged);
    m_model->setNodeData(node, "foo", 10);
    QCOMPARE(changed.count(), 1);
    QCOMPARE(node->value("foo").toInt(), 10);
    QCOMPARE(m_model->get(0)["nodeData"].toMap()["foo"].toInt(), 10);

    // same value
    m_model->setNodeData(node, "foo", 10);
    QCOMPARE(changed.count(), 1);

    m_model->setNodeData(nullptr, "foo", 10);
}

void TreeListModel_Test::selectNode()
{
    TreeListNode *a = m_model->addNode(nullptr, LEAF, 1, "A");
    TreeListNode *b = m_model->addNode(nullptr, LEAF, 2, "B");

    QSignalSpy changed(m_model, &TreeListModel::selectionChanged);
    m_model->setNodeSelected(b, true);
    m_model->setNodeSelected(a, true);
    m_model->setNodeSelected(a, true);
    m_model->setNodeSelected(nullptr, true);
    QCOMPARE(changed.count(), 2);

    const QVariantList items = m_model->selectedItems();
    QCOMPARE(items.count(), 2);
    QCOMPARE(items.at(0).toMap()["label"].toString(), QString("B"));
    QCOMPARE(items.at(1).toMap()["path"].toString(), QString("A"));

    m_model->setNodeSelected(b, false);
    QCOMPARE(m_model->selectedNodes(), QList<TreeListNode *>({ a }));
}

void TreeListModel_Test::checkboxes()
{
    TreeListNode *folder = m_model->addNode(nullptr, FOLDER, NO_ID, "Folder");
    TreeListNode *inner = m_model->addNode(folder, FOLDER, NO_ID, "Inner");
    TreeListNode *a = m_model->addNode(inner, LEAF, 1, "A");
    TreeListNode *b = m_model->addNode(inner, LEAF, 2, "B");
    TreeListNode *c = m_model->addNode(folder, LEAF, 3, "C");
    QCOMPARE(folder->checkState(), Qt::Unchecked);
    QCOMPARE(TreeListModel::leaves(folder), QList<TreeListNode *>({ a, b, c }));
    QCOMPARE(TreeListModel::leaves(a), QList<TreeListNode *>({ a }));

    m_model->setNodeChecked(a, true);
    QCOMPARE(a->checkState(), Qt::Checked);
    QCOMPARE(inner->checkState(), Qt::PartiallyChecked);
    QCOMPARE(folder->checkState(), Qt::PartiallyChecked);

    m_model->setNodeChecked(b, true);
    QCOMPARE(inner->checkState(), Qt::Checked);
    QCOMPARE(folder->checkState(), Qt::PartiallyChecked);

    // everything below follows
    m_model->setNodeChecked(folder, true);
    QCOMPARE(c->checkState(), Qt::Checked);
    QCOMPARE(folder->checkState(), Qt::Checked);

    m_model->updateChecked([](const TreeListNode *node) { return node->id() == 3; });
    QCOMPARE(inner->checkState(), Qt::Unchecked);
    QCOMPARE(c->checkState(), Qt::Checked);
    QCOMPARE(m_model->get(0)["checkState"].toInt(), int(Qt::PartiallyChecked));
}

void TreeListModel_Test::toggleChecked()
{
    TreeListNode *folder = m_model->addNode(nullptr, FOLDER, NO_ID, "Folder");
    TreeListNode *a = m_model->addNode(folder, LEAF, 1, "A");
    m_model->addNode(folder, LEAF, 2, "B");
    m_model->setExpanded(0, true);

    QSignalSpy toggled(m_model, &TreeListModel::nodeToggled);

    // not enabled
    m_model->toggleChecked(1);
    QCOMPARE(toggled.count(), 0);

    m_model->setCheckable(true);
    m_model->toggleChecked(1);
    QCOMPARE(a->checkState(), Qt::Checked);
    QCOMPARE(toggled.count(), 1);

    // from partial to checked, then to unchecked
    m_model->toggleChecked(0);
    QCOMPARE(folder->checkState(), Qt::Checked);
    m_model->toggleChecked(0);
    QCOMPARE(folder->checkState(), Qt::Unchecked);
    QCOMPARE(toggled.count(), 3);
    QCOMPARE(toggled.last().at(1).toBool(), false);

    m_model->toggleChecked(-1);
    QCOMPARE(toggled.count(), 3);
}

QTEST_MAIN(TreeListModel_Test)
