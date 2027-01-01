/*
  Q Light Controller Plus - Test Unit
  treelistmodel_test.h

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

#ifndef TREELISTMODEL_TEST_H
#define TREELISTMODEL_TEST_H

#include <QObject>

class TreeListModel;

class TreeListModel_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void initial();
    void expandCollapse();
    void nestedExpand();
    void sorting();
    void duplicates();
    void rename();
    void move();
    void remove();
    void update();
    void reveal();
    void rows();
    void sameItemTwice();
    void nodeData();

    void selectSingle();
    void selectToggle();
    void selectRange();
    void selectAll();
    void selectionSurvivesMove();
    void removeSelected();
    void selectNode();

    void checkboxes();
    void toggleChecked();

private:
    /** The labels of the visible rows, indented by their depth */
    QStringList rowLabels() const;

private:
    TreeListModel *m_model;
};

#endif
