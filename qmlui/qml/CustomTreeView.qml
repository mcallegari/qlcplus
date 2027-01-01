/*
  Q Light Controller Plus
  CustomTreeView.qml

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

import QtQuick
import QtQuick.Controls.Basic

import "."

/** Tree view displaying a C++ TreeListModel.
  * It handles selection, expansion, keyboard navigation, inline rename and
  * drag & drop. What to do with the items is up to the parent component,
  * through the signals below. The "node" parameter is a copy of the item
  * data: type, nodeID, label, icon, path, etc. See TreeListModel::get */
FocusScope
{
    id: treeRoot
    clip: true

    property alias model: treeList.model
    /** The number of visible items */
    property alias count: treeList.count

    /** The scroll position. Rows inserted/removed above the
      * visible ones change the origin of the ListView contents */
    readonly property real scrollPos: treeList.contentY - treeList.originY

    /** Allow to rename an item with F2 or by clicking it when already selected */
    property bool allowRename: false

    /** When enabled, each click adds/removes an item to/from the selection.
      * Meant for touch screens, where there is no Ctrl key */
    property bool multiSelection: false

    /** Allow to select only one item at a time */
    property bool singleSelection: false

    /** True if the last press came from a touch screen */
    property bool touchMode: false

    /** The GenericMultiDragItem to drag around. Dragging is disabled if null */
    property Item dragItem: null
    readonly property bool dragActive: treeMouseArea.drag.active

    /** Display a light background behind the icons, for the dark ones */
    property bool iconBackground: false

    /** Display the scroll bar on the left side */
    property bool leftScrollBar: false

    /** Optional component displayed on the right side of each row. The item data
      * is available as parent.nodeID, parent.nodeType, parent.nodeLabel, parent.nodeData */
    property Component trailingDelegate: null

    /** The keys of the drag items that can be dropped here */
    property alias dropKeys: dropArea.keys

    /** Returns if $drag can be dropped on $node. To be overridden.
      * $node is null when dragging over the empty area below the items */
    property var acceptsDrop: function(node, drag) { return false }

    /** The user selected some items */
    signal userSelection(var node, int modifiers)
    /** The user clicked an item, which is already selected */
    signal itemClicked(var node)
    signal itemActivated(var node)
    signal itemRenamed(var node, string name)
    signal menuRequested(var node)
    /** Fill the drag item with the selected items */
    signal dragStarted(var node)
    signal itemDropped(var node, var drag)

    /** The horizontal position and size of the rows, that don't include the scroll bar */
    readonly property real rowsX: leftScrollBar && treeScrollBar.visible ? treeScrollBar.width : 0
    readonly property real rowsWidth: treeList.width - (treeScrollBar.visible ? treeScrollBar.width : 0)

    /** An integer, since ListView rounds the average height of its rows */
    readonly property int rowHeight: Math.round(UISettings.listItemHeight)

    /** Moving an item to another folder leaves the current row
      * behind. In that case, continue from the selected item */
    function syncCurrentRow()
    {
        if (!model.isSelected(treeList.currentIndex) && model.selectedRow() >= 0)
            treeList.currentIndex = model.selectedRow()
    }

    /** Rename the current item */
    function startEditing()
    {
        syncCurrentRow()
        if (!allowRename || !model || model.selectedCount !== 1 || !model.isSelected(treeList.currentIndex))
            return
        treeList.positionViewAtIndex(treeList.currentIndex, ListView.Contain)
        treeList.editing = true
    }

    /** Get the position of the last press, relative to $item */
    function cursorPosition(item)
    {
        return treeMouseArea.mapToItem(item, treeMouseArea.mouseX, treeMouseArea.mouseY)
    }

    /** Scroll to $pos as soon as the rows are available */
    function restoreScroll(pos)
    {
        treeList.forceLayout()
        treeList.contentY = treeList.originY + Math.max(0, Math.min(pos, treeList.contentHeight - treeList.height))
    }

    function selectRow(row, modifiers)
    {
        if (singleSelection)
            modifiers = Qt.NoModifier
        else if (multiSelection)
            modifiers |= Qt.ControlModifier
        model.select(row, modifiers)
        treeList.currentIndex = row
        if (row >= 0)
            userSelection(model.get(row), modifiers)
    }

    function activateRow(row)
    {
        var node = model.get(row)
        if (node.isContainer)
            model.setExpanded(row, !node.isExpanded)
        else
            itemActivated(node)
    }

    Keys.onPressed: (event) =>
    {
        if (!model || treeList.editing)
            return

        // no longer a click to rename
        renameTimer.stop()
        syncCurrentRow()
        var row = treeList.currentIndex
        var lastRow = treeList.count - 1
        var pageRows = Math.max(1, Math.floor(treeList.height / rowHeight) - 1)
        var target = -1

        switch (event.key)
        {
            case Qt.Key_Up: target = row - 1; break
            case Qt.Key_Down: target = row + 1; break
            case Qt.Key_PageUp: target = Math.max(row - pageRows, 0); break
            case Qt.Key_PageDown: target = Math.min(row + pageRows, lastRow); break
            case Qt.Key_Home: target = 0; break
            case Qt.Key_End: target = lastRow; break
            case Qt.Key_Left:
                if (model.get(row).isExpanded)
                    model.setExpanded(row, false)
                else
                    target = model.parentRow(row)
            break
            case Qt.Key_Right:
                if (model.get(row).isExpanded)
                    target = row + 1
                else
                    model.setExpanded(row, true)
            break
            case Qt.Key_Return:
            case Qt.Key_Enter:
                if (row >= 0)
                    activateRow(row)
            break
            case Qt.Key_F2:
                startEditing()
            break
            case Qt.Key_A:
                if (singleSelection || !(event.modifiers & Qt.ControlModifier))
                    return
                model.selectAll()
                if (row >= 0)
                    userSelection(model.get(row), 0)
            break
            case Qt.Key_Space:
                if (!model.checkable)
                    return
                model.toggleChecked(row)
            break
            default:
                return
        }

        event.accepted = true

        if (target >= 0 && target <= lastRow)
        {
            selectRow(target, event.modifiers & Qt.ShiftModifier)
            treeList.positionViewAtIndex(target, ListView.Contain)
        }
    }

    Connections
    {
        target: treeRoot.model
        ignoreUnknownSignals: true

        property real savedPos: 0

        function onRevealRequested(row)
        {
            treeList.forceLayout()
            treeList.currentIndex = row
            treeList.positionViewAtIndex(row, ListView.Contain)
        }

        // keep the scroll position when the tree is rebuilt
        function onModelAboutToBeReset() { savedPos = treeRoot.scrollPos }
        function onModelReset() { treeRoot.restoreScroll(savedPos) }
    }

    ListView
    {
        id: treeList
        anchors.fill: parent
        boundsBehavior: Flickable.StopAtBounds
        reuseItems: true
        currentIndex: -1
        // the current row is highlighted by the delegate
        highlightFollowsCurrentItem: false
        keyNavigationEnabled: false

        property bool editing: false
        property int hoveredRow: -1

        onCurrentItemChanged: editing = false

        delegate:
            // ListView decides the position of its rows, so leave space for a left scroll bar inside them
            Item
            {
                width: treeList.width
                height: treeRoot.rowHeight

                Item
                {
                    id: rowItem
                    x: treeRoot.rowsX
                    width: treeRoot.rowsWidth
                    height: parent.height

                    readonly property bool isCurrent: parent.ListView.isCurrentItem

                    Rectangle
                    {
                        anchors.fill: parent
                        radius: 3
                        color: model.isSelected || dropArea.row === index ? UISettings.highlight : UISettings.bgControl
                        opacity: model.isSelected || dropArea.row === index ? 1.0 : 0.5
                        visible: model.isSelected || dropArea.row === index || treeList.hoveredRow === index
                    }

                    // keyboard focus indicator
                    Rectangle
                    {
                        anchors.fill: parent
                        radius: 3
                        color: "transparent"
                        border.width: 1
                        border.color: UISettings.fgLight
                        visible: rowItem.isCurrent && model.isSelected && treeRoot.activeFocus
                    }

                    Row
                    {
                        id: rowLayout
                        x: model.depth * treeRoot.rowHeight * 0.6
                        height: parent.height
                        spacing: 2

                        Text
                        {
                            width: treeRoot.rowHeight * 0.6
                            height: parent.height
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                            color: UISettings.fgLight
                            font.family: UISettings.fontAwesomeFontName
                            font.pixelSize: parent.height * 0.45
                            text: !model.isContainer ? "" : model.isExpanded ? FontAwesome.fa_chevron_down
                                                                             : FontAwesome.fa_chevron_right
                        }

                        Item
                        {
                            visible: treeRoot.model.checkable === true
                            width: height
                            height: parent.height

                            Rectangle
                            {
                                anchors.fill: parent
                                anchors.margins: 2
                                radius: 5
                                color: UISettings.bgControl
                                border.width: 2
                                border.color: UISettings.bgStrong

                                Text
                                {
                                    anchors.centerIn: parent
                                    color: model.checkState === Qt.Checked ? "lime" : UISettings.fgMedium
                                    font.family: UISettings.fontAwesomeFontName
                                    font.pixelSize: parent.height * 0.8
                                    text: model.checkState === Qt.Checked ? FontAwesome.fa_check :
                                          model.checkState === Qt.PartiallyChecked ? FontAwesome.fa_minus : ""
                                }
                            }
                        }

                        Item
                        {
                            visible: model.icon !== ""
                            y: 1
                            width: height
                            height: parent.height - 2

                            // an icon is either an image or a single FontAwesome character
                            readonly property bool isImage: model.icon.length > 1

                            Rectangle
                            {
                                visible: treeRoot.iconBackground && parent.isImage
                                anchors.fill: parent
                                radius: height / 6
                                color: UISettings.bgControl
                                border.width: 1
                                border.color: UISettings.fgMedium
                            }

                            Image
                            {
                                anchors.fill: parent
                                anchors.margins: 1
                                source: parent.isImage ? model.icon : ""
                                sourceSize: Qt.size(width, height)
                            }

                            Text
                            {
                                anchors.centerIn: parent
                                color: UISettings.fgMain
                                font.family: UISettings.fontAwesomeFontName
                                font.pixelSize: parent.height * 0.7
                                text: parent.isImage ? "" : model.icon
                            }
                        }
                    }

                    Text
                    {
                        x: rowLayout.x + rowLayout.width + 4
                        width: trailingLoader.x - x
                        height: parent.height
                        visible: !editLoader.active
                        verticalAlignment: Text.AlignVCenter
                        elide: Text.ElideRight
                        textFormat: Text.PlainText
                        color: UISettings.fgMain
                        font.family: UISettings.robotoFontName
                        font.pixelSize: UISettings.textSizeDefault
                        text: model.label
                    }

                    Loader
                    {
                        id: trailingLoader
                        anchors.right: parent.right
                        height: parent.height
                        sourceComponent: treeRoot.trailingDelegate

                        property int nodeType: model.type
                        property var nodeID: model.nodeID
                        property string nodeLabel: model.label
                        property var nodeData: model.nodeData
                    }

                    Loader
                    {
                        id: editLoader
                        x: rowLayout.x + rowLayout.width + 2
                        width: parent.width - x
                        height: parent.height
                        active: treeList.editing && rowItem.isCurrent
                        sourceComponent: editorComponent
                    }

                    // separator line
                    Rectangle
                    {
                        width: parent.width
                        height: 1
                        y: parent.height - 1
                        color: UISettings.bgLight
                        opacity: 0.5
                    }
                }
            }

        // A single area for all the rows, since they are recycled while
        // scrolling, which can happen also during a drag. It always covers
        // the visible part of the list, and lies below the rows, so that
        // the controls they contain can be used
        MouseArea
        {
            id: treeMouseArea
            parent: treeList.contentItem
            z: -1
            y: treeList.contentY
            width: treeList.width
            height: treeList.height
            acceptedButtons: Qt.LeftButton | Qt.RightButton
            hoverEnabled: true
            // with a mouse, moving vertically drags an item. On a touch screen it scrolls
            preventStealing: !treeRoot.touchMode
            drag.axis: treeRoot.touchMode ? Drag.XAxis : Drag.XAndYAxis
            drag.target: pressedButton === Qt.LeftButton && pressedRow >= 0 ? treeRoot.dragItem : null

            property int pressedRow: -1
            property int pressedButton: Qt.NoButton
            property int pressedModifiers: 0
            property bool renameCandidate: false

            /** Get the row at $y, relative to the visible part of the list, or -1 */
            function rowAt(y)
            {
                return treeList.indexAt(treeList.width / 2, treeList.contentY + y)
            }

            function updateHover()
            {
                treeList.hoveredRow = containsMouse && !drag.active && !treeRoot.touchMode ? rowAt(mouseY) : -1
            }

            // the rows move below a still cursor while scrolling
            onYChanged: Qt.callLater(updateHover)

            /** Returns if $x is on the expand/collapse arrow of $node */
            function isOnArrow(node, x)
            {
                return node.isContainer === true && x - treeRoot.rowsX < (node.depth + 1) * treeRoot.rowHeight * 0.6
            }

            /** Returns if $x is on the checkbox of $node */
            function isOnCheckBox(node, x)
            {
                var start = treeRoot.rowsX + (node.depth + 1) * treeRoot.rowHeight * 0.6
                return treeRoot.model.checkable && x >= start && x < start + treeRoot.rowHeight + 4
            }

            /** Keep the drag item aligned to the cursor */
            function moveDragItem(mouse)
            {
                var pos = mapToItem(treeRoot.dragItem.parent, mouse.x, mouse.y)
                treeRoot.dragItem.x = pos.x - treeRoot.rowHeight / 2
                treeRoot.dragItem.y = pos.y - treeRoot.rowHeight / 2
            }

            onPressed: (mouse) =>
            {
                treeRoot.touchMode = mouse.source !== Qt.MouseEventNotSynthesized
                renameTimer.stop()

                // a click during a rename only confirms it. The items might
                // get sorted, so they are no longer where the user clicked
                var wasEditing = treeList.editing
                var hadFocus = treeRoot.activeFocus && !wasEditing
                // not the list, which is a focus scope and would keep the editor focused
                forceActiveFocus()

                pressedRow = wasEditing ? -1 : rowAt(mouse.y)
                pressedButton = mouse.button
                pressedModifiers = mouse.modifiers
                renameCandidate = hadFocus && treeRoot.allowRename && !treeRoot.touchMode &&
                        !treeRoot.multiSelection && mouse.button === Qt.LeftButton &&
                        mouse.modifiers === Qt.NoModifier && pressedRow >= 0 &&
                        treeRoot.model.selectedCount === 1 && treeRoot.model.isSelected(pressedRow)

                if (treeRoot.dragItem)
                {
                    treeRoot.dragItem.parent = mainView
                    treeRoot.dragItem.modifiers = mouse.modifiers
                    moveDragItem(mouse)
                }
            }

            onPositionChanged: (mouse) =>
            {
                updateHover()
                if (drag.active)
                    moveDragItem(mouse)
            }

            onExited: treeList.hoveredRow = -1

            onClicked: (mouse) =>
            {
                var row = rowAt(mouse.y)
                if (row !== pressedRow)
                    return

                if (mouse.button === Qt.RightButton)
                {
                    openMenu(row)
                    return
                }

                var node = treeRoot.model.get(row)
                if (isOnArrow(node, mouse.x))
                {
                    treeRoot.model.setExpanded(row, !node.isExpanded)
                    return
                }
                if (row >= 0 && isOnCheckBox(node, mouse.x))
                {
                    treeRoot.model.toggleChecked(row)
                    return
                }

                treeRoot.selectRow(row, mouse.modifiers)
                if (row >= 0)
                    treeRoot.itemClicked(node)
                if (renameCandidate)
                    renameTimer.start()
            }

            onDoubleClicked: (mouse) =>
            {
                renameTimer.stop()
                renameCandidate = false

                if (mouse.button !== Qt.LeftButton || pressedRow < 0)
                    return

                var node = treeRoot.model.get(pressedRow)
                if (isOnArrow(node, mouse.x))
                    treeRoot.model.setExpanded(pressedRow, !node.isExpanded)
                else if (isOnCheckBox(node, mouse.x))
                    treeRoot.model.toggleChecked(pressedRow)
                else if (mouse.modifiers !== Qt.NoModifier || treeRoot.multiSelection)
                    treeRoot.selectRow(pressedRow, mouse.modifiers)
                else
                    treeRoot.activateRow(pressedRow)
            }

            onPressAndHold: (mouse) =>
            {
                if (treeRoot.touchMode && !drag.active)
                    openMenu(pressedRow)
                else
                    mouse.accepted = false
            }

            function openMenu(row)
            {
                if (row >= 0 && !treeRoot.model.isSelected(row))
                {
                    treeRoot.model.select(row)
                    treeList.currentIndex = row
                    treeRoot.userSelection(treeRoot.model.get(row), 0)
                }
                treeRoot.menuRequested(row >= 0 ? treeRoot.model.get(row) : null)
            }

            drag.onActiveChanged:
            {
                if (drag.active)
                {
                    renameCandidate = false
                    treeList.hoveredRow = -1
                    if (!treeRoot.model.isSelected(pressedRow))
                    {
                        treeRoot.model.select(pressedRow)
                        treeList.currentIndex = pressedRow
                    }
                    treeRoot.dragStarted(treeRoot.model.get(pressedRow))
                    UISettings.internalDragActive = true
                }
                else
                {
                    treeRoot.dragItem.Drag.drop()
                    treeRoot.dragItem.parent = treeRoot
                    treeRoot.dragItem.x = 0
                    treeRoot.dragItem.y = 0
                    UISettings.internalDragActive = false
                }
            }
        }

        ScrollBar.vertical:
            CustomScrollBar
            {
                id: treeScrollBar
                LayoutMirroring.enabled: treeRoot.leftScrollBar
            }
    }

    // Wait for a possible double click before starting a rename
    Timer
    {
        id: renameTimer
        interval: Qt.styleHints.mouseDoubleClickInterval
        onTriggered:
        {
            // in the meantime, the user might have moved to something else
            if (treeMouseArea.containsMouse)
                treeRoot.startEditing()
        }
    }

    Component
    {
        id: editorComponent

        Rectangle
        {
            color: UISettings.bgStrong
            border.width: 1
            border.color: UISettings.highlight

            TextInput
            {
                id: editor
                anchors.fill: parent
                anchors.leftMargin: 2
                clip: true
                verticalAlignment: TextInput.AlignVCenter
                color: UISettings.fgMain
                font.family: UISettings.robotoFontName
                font.pixelSize: UISettings.textSizeDefault
                selectByMouse: true
                selectionColor: UISettings.highlightPressed
                selectedTextColor: UISettings.fgMain

                property var node

                Component.onCompleted:
                {
                    node = treeRoot.model.get(treeList.currentIndex)
                    text = node.label
                    selectAll()
                    forceActiveFocus()
                }

                function finish(confirm)
                {
                    if (!node)
                        return

                    // losing the focus gets here again
                    var renamed = node
                    var name = text.trim()
                    node = null
                    treeList.editing = false
                    treeMouseArea.forceActiveFocus()

                    if (confirm && name !== "" && name !== renamed.label)
                        treeRoot.itemRenamed(renamed, name)
                }

                onEditingFinished: finish(true)
                Keys.onEscapePressed: finish(false)
            }
        }
    }

    // This doesn't scroll with the items, so that the row below
    // the cursor can be updated also when only the view moves
    DropArea
    {
        id: dropArea
        anchors.fill: parent

        /** The row to drop on, or -1 */
        property int row: -1
        property bool accepted: false
        property var currentDrag: null

        function update()
        {
            if (!currentDrag)
                return

            var newRow = treeMouseArea.rowAt(currentDrag.y)
            accepted = treeRoot.acceptsDrop(newRow >= 0 ? treeRoot.model.get(newRow) : null, currentDrag)
            row = accepted ? newRow : -1
        }

        function reset()
        {
            currentDrag = null
            accepted = false
            row = -1
        }

        onEntered: (drag) => { currentDrag = { source: drag.source, keys: drag.keys, x: drag.x, y: drag.y }; update() }
        onPositionChanged: (drag) => { currentDrag = { source: drag.source, keys: drag.keys, x: drag.x, y: drag.y }; update() }
        onExited: reset()
        onDropped: (drop) =>
        {
            update()
            if (accepted)
                treeRoot.itemDropped(row >= 0 ? treeRoot.model.get(row) : null, drop)
            reset()
        }

        onRowChanged: expandTimer.restart()

        // dropping on the empty area below the items
        Rectangle
        {
            anchors.fill: parent
            visible: dropArea.accepted && dropArea.row < 0
            color: "transparent"
            border.width: 2
            border.color: UISettings.highlight
        }

        // open a closed folder when hovering it for a while
        Timer
        {
            id: expandTimer
            interval: 800
            onTriggered:
            {
                if (dropArea.row >= 0)
                    treeRoot.model.setExpanded(dropArea.row, true)
            }
        }

        // scroll when dragging close to the top/bottom
        Timer
        {
            running: dropArea.currentDrag !== null
            interval: 30
            repeat: true
            onTriggered:
            {
                var y = dropArea.currentDrag.y
                var step = y < treeRoot.rowHeight ? -1 : y > treeRoot.height - treeRoot.rowHeight ? 1 : 0
                if (step === 0)
                    return

                treeRoot.restoreScroll(treeRoot.scrollPos + step * treeRoot.rowHeight / 4)
                dropArea.update()
            }
        }
    }
}
