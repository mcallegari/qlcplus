/*
  Q Light Controller Plus
  treelistmodel.cpp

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

#include <algorithm>

#include "treelistmodel.h"

/*********************************************************************
 * TreeListNode
 *********************************************************************/

TreeListNode::TreeListNode(int type, quint32 id, const QString &label, const QString &icon, bool container)
    : m_type(type)
    , m_id(id)
    , m_label(label)
    , m_icon(icon)
    , m_container(container)
    , m_expanded(false)
    , m_selected(false)
    , m_checked(false)
    , m_parent(nullptr)
{
}

TreeListNode::~TreeListNode()
{
    // qDeleteAll can't access a private destructor
    for (TreeListNode *child : m_children)
        delete child;
}

TreeListNode *TreeListNode::parent() const
{
    // do not expose the root node
    return (m_parent != nullptr && m_parent->m_parent != nullptr) ? m_parent : nullptr;
}

QString TreeListNode::path() const
{
    const TreeListNode *parentNode = parent();
    return parentNode == nullptr ? m_label : parentNode->path() + '/' + m_label;
}

Qt::CheckState TreeListNode::checkState() const
{
    if (m_children.isEmpty())
        return m_checked ? Qt::Checked : Qt::Unchecked;

    const Qt::CheckState state = m_children.first()->checkState();
    for (const TreeListNode *child : m_children)
    {
        if (child->checkState() != state)
            return Qt::PartiallyChecked;
    }

    return state;
}

/*********************************************************************
 * TreeListModel
 *********************************************************************/

TreeListModel::TreeListModel(QObject *parent)
    : QAbstractListModel(parent)
    , m_root(new TreeListNode(0, invalidId(), QString(), QString(), true))
    , m_anchor(nullptr)
    , m_sorting(false)
    , m_checkable(false)
    , m_updating(false)
    , m_selectionPending(false)
{
    m_root->m_expanded = true;
}

TreeListModel::~TreeListModel()
{
    delete m_root;
}

void TreeListModel::enableSorting(bool enable)
{
    m_sorting = enable;
}

/*********************************************************************
 * Items
 *********************************************************************/

void TreeListModel::beginUpdate()
{
    if (m_updating)
        return;

    beginResetModel();
    m_updating = true;
}

void TreeListModel::endUpdate()
{
    if (m_updating == false)
        return;

    m_rows.clear();
    appendVisible(m_root, m_rows);
    m_updating = false;
    endResetModel();

    if (m_selectionPending)
    {
        m_selectionPending = false;
        emit selectionChanged();
    }
}

void TreeListModel::clear()
{
    const bool nested = m_updating;
    beginUpdate();

    if (m_selection.isEmpty() == false)
        m_selectionPending = true;

    m_rows.clear();
    m_nodesMap.clear();
    m_selection.clear();
    m_anchor = nullptr;
    for (TreeListNode *node : m_root->m_children)
        delete node;
    m_root->m_children.clear();

    if (nested == false)
        endUpdate();
}

TreeListNode *TreeListModel::addNode(TreeListNode *parent, int type, quint32 id, const QString &label,
                                     const QString &icon, bool container)
{
    TreeListNode *node = new TreeListNode(type, id, label, icon, container);
    if (id != invalidId())
        m_nodesMap.insert(nodeKey(type, id), node);

    attachNode(node, parent);

    return node;
}

void TreeListModel::removeNode(TreeListNode *node)
{
    if (node == nullptr)
        return;

    detachNode(node);
    const bool changed = forgetNode(node);
    delete node;

    if (changed)
        notifySelection();
}

bool TreeListModel::moveNode(TreeListNode *node, TreeListNode *parent)
{
    if (node == nullptr)
        return false;

    for (const TreeListNode *n = parent; n != nullptr; n = n->m_parent)
    {
        if (n == node)
            return false;
    }

    if (node->parent() != parent)
    {
        detachNode(node);
        attachNode(node, parent);
    }

    return true;
}

void TreeListModel::renameNode(TreeListNode *node, const QString &label)
{
    if (node == nullptr || node->m_label == label)
        return;

    node->m_label = label;
    notifyNode(node, LabelRole);

    if (m_sorting == false)
        return;

    // move the item only if it is no longer in the right position
    const QList<TreeListNode *> &siblings = node->m_parent->m_children;
    const int index = siblings.indexOf(node);

    if ((index > 0 && lessThan(node, siblings.at(index - 1))) ||
        (index < siblings.count() - 1 && lessThan(siblings.at(index + 1), node)))
    {
        TreeListNode *parent = node->parent();
        detachNode(node);
        attachNode(node, parent);
    }
}

void TreeListModel::setNodeData(TreeListNode *node, const QString &name, const QVariant &value)
{
    if (node == nullptr || (node->m_data.contains(name) && node->m_data.value(name) == value))
        return;

    node->m_data.insert(name, value);
    notifyNode(node, DataRole);
}

TreeListNode *TreeListModel::findNode(int type, quint32 id) const
{
    return m_nodesMap.value(nodeKey(type, id), nullptr);
}

QList<TreeListNode *> TreeListModel::findNodes(int type, quint32 id) const
{
    return m_nodesMap.values(nodeKey(type, id));
}

TreeListNode *TreeListModel::findContainer(const TreeListNode *parent, const QString &label) const
{
    for (TreeListNode *node : children(parent))
    {
        if (node->m_container && node->m_label == label)
            return node;
    }

    return nullptr;
}

const QList<TreeListNode *> &TreeListModel::children(const TreeListNode *parent) const
{
    return parent == nullptr ? m_root->m_children : parent->m_children;
}

void TreeListModel::setNodeExpanded(TreeListNode *node, bool expanded)
{
    if (node == nullptr || node->m_container == false || node->m_expanded == expanded)
        return;

    QList<TreeListNode *> nodes;

    if (expanded)
    {
        node->m_expanded = true;
        appendVisible(node, nodes);
    }
    else
    {
        appendVisible(node, nodes);
        node->m_expanded = false;
    }

    if (m_updating == false && isVisible(node))
    {
        const int row = m_rows.indexOf(node) + 1;
        if (expanded)
            insertNodeRows(row, nodes);
        else
            removeNodeRows(row, nodes.count());
    }

    notifyNode(node, IsExpandedRole);
}

void TreeListModel::revealNode(TreeListNode *node)
{
    if (node == nullptr)
        return;

    for (TreeListNode *parent = node->parent(); parent != nullptr; parent = parent->parent())
        setNodeExpanded(parent, true);

    emit revealRequested(m_rows.indexOf(node));
}

quint64 TreeListModel::nodeKey(int type, quint32 id)
{
    return (quint64(quint32(type)) << 32) | id;
}

bool TreeListModel::lessThan(const TreeListNode *left, const TreeListNode *right)
{
    if (left->m_container != right->m_container)
        return left->m_container;

    const int result = QString::localeAwareCompare(left->m_label.toCaseFolded(), right->m_label.toCaseFolded());

    return result == 0 ? left->m_id < right->m_id : result < 0;
}

void TreeListModel::appendVisible(const TreeListNode *parent, QList<TreeListNode *> &rows)
{
    if (parent->m_expanded == false)
        return;

    for (TreeListNode *node : parent->m_children)
    {
        rows.append(node);
        appendVisible(node, rows);
    }
}

bool TreeListModel::isVisible(const TreeListNode *node)
{
    for (const TreeListNode *parent = node->m_parent; parent != nullptr; parent = parent->m_parent)
    {
        if (parent->m_expanded == false)
            return false;
    }

    return true;
}

void TreeListModel::attachNode(TreeListNode *node, TreeListNode *parent)
{
    if (parent == nullptr)
        parent = m_root;

    QList<TreeListNode *> &siblings = parent->m_children;
    int index = siblings.count();
    if (m_sorting)
        index = std::upper_bound(siblings.begin(), siblings.end(), node, lessThan) - siblings.begin();

    siblings.insert(index, node);
    node->m_parent = parent;

    if (parent->m_container == false)
    {
        parent->m_container = true;
        notifyNode(parent, IsContainerRole);
    }

    if (m_updating || isVisible(node) == false)
        return;

    int row = 0;
    if (index > 0)
    {
        // skip the previous item and everything below it
        QList<TreeListNode *> previous;
        appendVisible(siblings.at(index - 1), previous);
        row = m_rows.indexOf(siblings.at(index - 1)) + previous.count() + 1;
    }
    else if (parent != m_root)
    {
        row = m_rows.indexOf(parent) + 1;
    }

    QList<TreeListNode *> nodes({ node });
    appendVisible(node, nodes);
    insertNodeRows(row, nodes);
}

void TreeListModel::detachNode(TreeListNode *node)
{
    if (m_updating == false && isVisible(node))
    {
        QList<TreeListNode *> nodes({ node });
        appendVisible(node, nodes);
        removeNodeRows(m_rows.indexOf(node), nodes.count());
    }

    node->m_parent->m_children.removeOne(node);
    node->m_parent = nullptr;
}

bool TreeListModel::forgetNode(TreeListNode *node)
{
    bool changed = false;

    for (TreeListNode *child : node->m_children)
        changed |= forgetNode(child);

    if (node->m_selected)
    {
        m_selection.removeOne(node);
        changed = true;
    }

    if (m_anchor == node)
        m_anchor = nullptr;

    m_nodesMap.remove(nodeKey(node->m_type, node->m_id), node);

    return changed;
}

void TreeListModel::insertNodeRows(int row, const QList<TreeListNode *> &nodes)
{
    if (nodes.isEmpty())
        return;

    beginInsertRows(QModelIndex(), row, row + nodes.count() - 1);
    m_rows = m_rows.mid(0, row) + nodes + m_rows.mid(row);
    endInsertRows();
}

void TreeListModel::removeNodeRows(int row, int count)
{
    if (count == 0)
        return;

    beginRemoveRows(QModelIndex(), row, row + count - 1);
    m_rows.erase(m_rows.begin() + row, m_rows.begin() + row + count);
    endRemoveRows();
}

void TreeListModel::notifyNode(TreeListNode *node, int role)
{
    if (m_updating)
        return;

    const int row = m_rows.indexOf(node);
    if (row != -1)
        emit dataChanged(index(row), index(row), { role });
}

void TreeListModel::notifyAll(int role)
{
    if (m_updating == false && m_rows.isEmpty() == false)
        emit dataChanged(index(0), index(m_rows.count() - 1), { role });
}

/*********************************************************************
 * Selection
 *********************************************************************/

const QList<TreeListNode *> &TreeListModel::selectedNodes() const
{
    return m_selection;
}

int TreeListModel::selectedCount() const
{
    return m_selection.count();
}

void TreeListModel::setSelection(const QList<TreeListNode *> &nodes)
{
    if (nodes == m_selection)
        return;

    for (TreeListNode *node : m_selection)
        node->m_selected = false;

    m_selection = nodes;

    for (TreeListNode *node : m_selection)
        node->m_selected = true;

    notifyAll(IsSelectedRole);
    notifySelection();
}

void TreeListModel::setNodeSelected(TreeListNode *node, bool selected)
{
    if (node == nullptr || node->m_selected == selected)
        return;

    if (selected)
        m_selection.append(node);
    else
        m_selection.removeOne(node);

    node->m_selected = selected;
    notifyNode(node, IsSelectedRole);
    notifySelection();
}

void TreeListModel::notifySelection()
{
    if (m_updating)
        m_selectionPending = true;
    else
        emit selectionChanged();
}

/*********************************************************************
 * Checkboxes
 *********************************************************************/

void TreeListModel::setCheckable(bool enable)
{
    if (m_checkable == enable)
        return;

    m_checkable = enable;
    emit checkableChanged();
}

bool TreeListModel::isCheckable() const
{
    return m_checkable;
}

void TreeListModel::setNodeChecked(TreeListNode *node, bool checked)
{
    if (node == nullptr)
        return;

    for (TreeListNode *leaf : leaves(node))
        leaf->m_checked = checked;

    // this affects the items above and below
    notifyAll(CheckStateRole);
}

void TreeListModel::updateChecked(const std::function<bool(const TreeListNode *)> &isChecked)
{
    for (TreeListNode *node : m_root->m_children)
    {
        for (TreeListNode *leaf : leaves(node))
            leaf->m_checked = isChecked(leaf);
    }

    notifyAll(CheckStateRole);
}

QList<TreeListNode *> TreeListModel::leaves(TreeListNode *node)
{
    if (node->m_children.isEmpty())
        return { node };

    QList<TreeListNode *> nodes;
    for (TreeListNode *child : node->m_children)
        nodes.append(leaves(child));

    return nodes;
}

/*********************************************************************
 * Rows (QML interface)
 *********************************************************************/

void TreeListModel::select(int row, int modifiers)
{
    const bool toggle = modifiers & Qt::ControlModifier;
    const bool range = modifiers & Qt::ShiftModifier;
    TreeListNode *node = m_rows.value(row, nullptr);
    QList<TreeListNode *> nodes;

    if (node == nullptr)
    {
        if (toggle || range)
            return;
    }
    else if (range && m_rows.contains(m_anchor))
    {
        if (toggle)
            nodes = m_selection;

        const int start = m_rows.indexOf(m_anchor);
        const int step = row < start ? -1 : 1;

        for (int i = start; i != row + step; i += step)
        {
            if (toggle == false || m_rows.at(i)->m_selected == false)
                nodes.append(m_rows.at(i));
        }
    }
    else
    {
        if (toggle)
            nodes = m_selection;
        if (toggle == false || nodes.removeOne(node) == false)
            nodes.append(node);
        m_anchor = node;
    }

    setSelection(nodes);
}

void TreeListModel::selectAll()
{
    setSelection(m_rows);
}

bool TreeListModel::isSelected(int row) const
{
    const TreeListNode *node = m_rows.value(row, nullptr);
    return node != nullptr && node->m_selected;
}

int TreeListModel::selectedRow() const
{
    return m_selection.isEmpty() ? -1 : m_rows.indexOf(m_selection.last());
}

void TreeListModel::setExpanded(int row, bool expanded)
{
    setNodeExpanded(m_rows.value(row, nullptr), expanded);
}

void TreeListModel::toggleChecked(int row)
{
    TreeListNode *node = m_rows.value(row, nullptr);
    if (m_checkable == false || node == nullptr)
        return;

    const bool checked = node->checkState() != Qt::Checked;
    setNodeChecked(node, checked);
    emit nodeToggled(node, checked);
}

int TreeListModel::parentRow(int row) const
{
    const TreeListNode *node = m_rows.value(row, nullptr);
    return node == nullptr ? -1 : m_rows.indexOf(node->parent());
}

QVariantMap TreeListModel::get(int row) const
{
    const TreeListNode *node = m_rows.value(row, nullptr);
    return node == nullptr ? QVariantMap() : nodeMap(node);
}

QVariantList TreeListModel::selectedItems() const
{
    QVariantList list;
    for (const TreeListNode *node : m_selection)
        list.append(nodeMap(node));

    return list;
}

QVariantMap TreeListModel::nodeMap(const TreeListNode *node) const
{
    QVariantMap map;
    const QHash<int, QByteArray> roles = roleNames();
    for (auto it = roles.constBegin(); it != roles.constEnd(); ++it)
        map.insert(QString::fromLatin1(it.value()), nodeValue(node, it.key()));
    map.insert("path", node->path());

    return map;
}

int TreeListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.count();
}

QVariant TreeListModel::data(const QModelIndex &index, int role) const
{
    const TreeListNode *node = m_rows.value(index.row(), nullptr);
    return node == nullptr ? QVariant() : nodeValue(node, role);
}

QVariant TreeListModel::nodeValue(const TreeListNode *node, int role)
{
    switch (role)
    {
        case LabelRole: return node->m_label;
        case IconRole: return node->m_icon;
        case TypeRole: return node->m_type;
        case IDRole: return node->m_id;
        case DepthRole:
        {
            int depth = 0;
            for (const TreeListNode *parent = node->parent(); parent != nullptr; parent = parent->parent())
                depth++;
            return depth;
        }
        case IsContainerRole: return node->m_container;
        case IsExpandedRole: return node->m_expanded;
        case IsSelectedRole: return node->m_selected;
        case CheckStateRole: return int(node->checkState());
        case DataRole: return node->m_data;
        default: return QVariant();
    }
}

QHash<int, QByteArray> TreeListModel::roleNames() const
{
    return {
        { LabelRole, "label" },
        { IconRole, "icon" },
        { TypeRole, "type" },
        { IDRole, "nodeID" },
        { DepthRole, "depth" },
        { IsContainerRole, "isContainer" },
        { IsExpandedRole, "isExpanded" },
        { IsSelectedRole, "isSelected" },
        { CheckStateRole, "checkState" },
        { DataRole, "nodeData" }
    };
}
