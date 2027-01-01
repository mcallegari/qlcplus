/*
  Q Light Controller Plus
  treelistmodel.h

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

#ifndef TREELISTMODEL_H
#define TREELISTMODEL_H

#include <QAbstractListModel>
#include <QVariantMap>
#include <QHash>
#include <QList>

#include <functional>

#define SEARCH_MIN_CHARS    3

/** An item of a TreeListModel. It can be modified only through the model */
class TreeListNode final
{
    Q_DISABLE_COPY(TreeListNode)
    friend class TreeListModel;

public:
    int type() const { return m_type; }
    quint32 id() const { return m_id; }
    QString label() const { return m_label; }
    QString icon() const { return m_icon; }
    /** Additional data specific of the item, by name. See TreeListModel::setNodeData */
    QVariant value(const QString &name) const { return m_data.value(name); }
    bool isContainer() const { return m_container; }
    bool isExpanded() const { return m_expanded; }
    bool isSelected() const { return m_selected; }

    /** The checkbox status. For an item with children, it depends only on them */
    Qt::CheckState checkState() const;

    /** The parent of this item, or nullptr for a first level item */
    TreeListNode *parent() const;

    /** The labels of this item and its ancestors, separated by '/' */
    QString path() const;

    const QList<TreeListNode *> &children() const { return m_children; }

private:
    TreeListNode(int type, quint32 id, const QString &label, const QString &icon, bool container);
    ~TreeListNode();

private:
    int m_type;
    quint32 m_id;
    QString m_label;
    /** An image path or a single FontAwesome character */
    QString m_icon;
    QVariantMap m_data;
    bool m_container;
    bool m_expanded;
    bool m_selected;
    bool m_checked;
    TreeListNode *m_parent;
    QList<TreeListNode *> m_children;
};

/**
 * A tree exposed to QML as a flat list of the currently visible items,
 * each one with its own depth. Expanding and collapsing an item inserts
 * and removes rows, so a single ListView can display the whole tree.
 *
 * Items are identified by their type and ID. Labels are for display only,
 * and there can be duplicates. The same item can appear in several places.
 *
 * The model is the only owner of the items selection.
 */
class TreeListModel final : public QAbstractListModel
{
    Q_OBJECT
    Q_DISABLE_COPY(TreeListModel)

    Q_PROPERTY(int selectedCount READ selectedCount NOTIFY selectionChanged)
    Q_PROPERTY(bool checkable READ isCheckable NOTIFY checkableChanged)

public:
    enum Roles
    {
        LabelRole = Qt::UserRole + 1,
        IconRole,
        TypeRole,
        IDRole,
        DepthRole,
        IsContainerRole,
        IsExpandedRole,
        IsSelectedRole,
        CheckStateRole,
        DataRole
    };

    explicit TreeListModel(QObject *parent = nullptr);
    ~TreeListModel();

    /** The ID of the items that don't have one, like folders */
    static quint32 invalidId() { return UINT_MAX; }

    /** Keep the items sorted: containers first, then by label */
    void enableSorting(bool enable);

    /*********************************************************************
     * Items
     *********************************************************************/
public:
    /** Group several changes into a single model reset */
    void beginUpdate();
    void endUpdate();

    /** Remove all the items */
    void clear();

    /** Add an item to $parent, or to the first level if nullptr */
    TreeListNode *addNode(TreeListNode *parent, int type, quint32 id, const QString &label,
                          const QString &icon = QString(), bool container = false);

    /** Remove $node and all its children */
    void removeNode(TreeListNode *node);

    /** Move $node and all its children to $parent, or to the first level if nullptr.
     *  Returns false if $parent is $node itself or one of its children */
    bool moveNode(TreeListNode *node, TreeListNode *parent);

    /** Change the label of $node */
    void renameNode(TreeListNode *node, const QString &label);

    /** Set additional data of $node, available to QML as nodeData.<name> */
    void setNodeData(TreeListNode *node, const QString &name, const QVariant &value);

    /** Get the item with the given $type and $id */
    TreeListNode *findNode(int type, quint32 id) const;

    /** Get all the items with the given $type and $id, in no particular order */
    QList<TreeListNode *> findNodes(int type, quint32 id) const;

    /** Get the container with the given $label among the children of $parent,
     *  or among the first level items if nullptr */
    TreeListNode *findContainer(const TreeListNode *parent, const QString &label) const;

    /** Get the children of $parent, or the first level items if nullptr */
    const QList<TreeListNode *> &children(const TreeListNode *parent = nullptr) const;

    void setNodeExpanded(TreeListNode *node, bool expanded);

    /** Expand all the ancestors of $node and ask the view to show it */
    void revealNode(TreeListNode *node);

signals:
    void revealRequested(int row);

    /*********************************************************************
     * Selection
     *********************************************************************/
public:
    /** Get the selected items, in the order they have been selected */
    const QList<TreeListNode *> &selectedNodes() const;
    int selectedCount() const;

    /** Replace the current selection */
    void setSelection(const QList<TreeListNode *> &nodes);

    /** Add/Remove a single item to/from the current selection */
    void setNodeSelected(TreeListNode *node, bool selected);

signals:
    void selectionChanged();

    /*********************************************************************
     * Checkboxes
     *********************************************************************/
public:
    /** Display a checkbox next to each item */
    void setCheckable(bool enable);
    bool isCheckable() const;

    /** Check/Uncheck $node and everything below it */
    void setNodeChecked(TreeListNode *node, bool checked);

    /** Set the status of all the items without children, according to $isChecked */
    void updateChecked(const std::function<bool(const TreeListNode *)> &isChecked);

    /** Get all the items without children below $node, or $node itself if it has none */
    static QList<TreeListNode *> leaves(TreeListNode *node);

signals:
    void checkableChanged();

    /** The user has checked/unchecked $node and, as a consequence, everything below it */
    void nodeToggled(TreeListNode *node, bool checked);

    /*********************************************************************
     * Rows (QML interface)
     *********************************************************************/
public:
    /** Select the item at $row, according to the keyboard $modifiers:
     *  none to select only this item, Ctrl to toggle it, Shift to select
     *  the range starting from the last item selected without Shift.
     *  An invalid row without modifiers clears the selection */
    Q_INVOKABLE void select(int row, int modifiers = 0);

    /** Select all the visible items */
    Q_INVOKABLE void selectAll();

    Q_INVOKABLE bool isSelected(int row) const;

    /** Get the row of the last selected item, or -1 if there is none or it is not visible */
    Q_INVOKABLE int selectedRow() const;
    Q_INVOKABLE void setExpanded(int row, bool expanded);
    Q_INVOKABLE void toggleChecked(int row);

    /** Get the row of the parent of the item at $row, or -1 */
    Q_INVOKABLE int parentRow(int row) const;

    /** Get all the roles of the item at $row by name, plus its "path" */
    Q_INVOKABLE QVariantMap get(int row) const;

    /** Same as above, for all the selected items */
    Q_INVOKABLE QVariantList selectedItems() const;

    /** @reimp */
    Q_INVOKABLE int rowCount(const QModelIndex &parent = QModelIndex()) const override;

    /** @reimp */
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;

protected:
    /** @reimp */
    QHash<int, QByteArray> roleNames() const override;

private:
    static quint64 nodeKey(int type, quint32 id);
    static QVariant nodeValue(const TreeListNode *node, int role);
    QVariantMap nodeMap(const TreeListNode *node) const;
    static bool lessThan(const TreeListNode *left, const TreeListNode *right);

    /** Append to $rows all the visible items below $parent */
    static void appendVisible(const TreeListNode *parent, QList<TreeListNode *> &rows);

    /** Returns if all the ancestors of $node are expanded */
    static bool isVisible(const TreeListNode *node);

    /** Attach/detach $node to/from a parent, updating the rows */
    void attachNode(TreeListNode *node, TreeListNode *parent);
    void detachNode(TreeListNode *node);

    /** Drop any reference to $node and its children.
     *  Returns true if the selection has changed */
    bool forgetNode(TreeListNode *node);

    void insertNodeRows(int row, const QList<TreeListNode *> &nodes);
    void removeNodeRows(int row, int count);
    void notifyNode(TreeListNode *node, int role);
    void notifyAll(int role);
    void notifySelection();

private:
    /** Invisible parent of the first level items */
    TreeListNode *m_root;
    /** The visible items */
    QList<TreeListNode *> m_rows;
    /** Map of the items that have a valid ID */
    QMultiHash<quint64, TreeListNode *> m_nodesMap;
    QList<TreeListNode *> m_selection;
    /** The item a range selection starts from */
    TreeListNode *m_anchor;
    bool m_sorting;
    bool m_checkable;
    /** Status of a beginUpdate/endUpdate block */
    bool m_updating;
    bool m_selectionPending;
};

#endif // TREELISTMODEL_H
