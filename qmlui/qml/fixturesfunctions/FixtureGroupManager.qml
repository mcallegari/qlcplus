/*
  Q Light Controller Plus
  FixtureGroupManager.qml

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
import QtQuick.Layouts
import QtQuick.Controls

import org.qlcplus.classes 1.0
import "."

Rectangle
{
    id: fgmContainer
    objectName: "fixtureGroupManager"
    anchors.fill: parent
    color: "transparent"

    /** By default, fixtureManager is the model provider, unless a
      * specific provider is set here. In that case, modelProvider
      * must provide a 'groupsTreeModel' method */
    property var modelProvider: null
    property bool allowEditing: true
    property string previousView: ""
    property int currentItemType: -1

    readonly property bool editingProperties: !modelProvider && fixtureManager.propertyEditEnabled

    signal doubleClicked(int ID, int type)

    /** Update the items to drag and to edit from the ones selected in the tree */
    function updateItems()
    {
        var items = []
        var nodes = groupsTree.model ? groupsTree.model.selectedItems() : []

        for (var i = 0; i < nodes.length; i++)
        {
            var node = nodes[i]
            var ref = node.type === App.ChannelDragItem ? null : fixtureManager.itemReference(node.type, node.nodeID)
            if (!ref)
                continue

            items.push({
                itemType: node.type,
                itemID: node.nodeID,
                cRef: ref,
                fixtureID: ref.id,
                headIndex: node.nodeData.headIndex,
                subID: node.nodeData.groupID,
                inGroup: node.nodeData.groupID !== undefined,
                textLabel: node.label
            })
        }
        gfhcDragItem.itemsList = items
    }

    function updateButtons(itemType, itemID)
    {
        if (itemType === App.ChannelDragItem || itemType === App.HeadDragItem)
            return

        // update info button
        infoButton.enabled = itemType !== App.HeadDragItem ? true : false
        updateInfoView(infoButton.checked)
        updateEditingView(editButton.checked)

        // update rename button
        renameButton.enabled = true

        // update linked button
        if (fixtureManager.propertyEditEnabled === false)
            return

        linkedButton.enabled = itemType === App.FixtureDragItem ? true : false
        var linkedIndex = fixtureManager.fixtureLinkedIndex(itemID)
        linkedButton.faSource = linkedIndex ? FontAwesome.fa_link_slash : FontAwesome.fa_link
    }

    function updateInfoView(checked)
    {
        if (editButton.checked)
            return

        if (checked)
        {
            if (gfhcDragItem.itemsList.length === 0)
                return

            currentItemType = gfhcDragItem.itemsList[0].itemType
            if (previousView == "")
                previousView = fixtureAndFunctions.currentViewQML

            switch (currentItemType)
            {
                case App.UniverseDragItem:
                    fixtureManager.itemID = (gfhcDragItem.itemsList[0].cRef.id | (App.UniverseDragItem << 16))
                    fixtureAndFunctions.currentViewQML = "qrc:/UniverseSummary.qml"
                break
                case App.FixtureGroupDragItem:
                    fixtureManager.itemID = (gfhcDragItem.itemsList[0].cRef.id | (App.FixtureGroupDragItem << 16))
                    fixtureAndFunctions.currentViewQML = "qrc:/UniverseSummary.qml"
                break
                case App.FixtureDragItem:
                    fixtureManager.itemID = gfhcDragItem.itemsList[0].itemID
                    fixtureAndFunctions.currentViewQML = "qrc:/FixtureSummary.qml"
                break
            }
        }
        else
        {
            if (previousView != "")
            {
                fixtureAndFunctions.currentViewQML = previousView
                currentItemType = -1
                previousView = ""
            }
        }
    }

    function updateEditingView(checked)
    {
        if (infoButton.checked)
            return

        if (checked && gfhcDragItem.itemsList.length === 0)
            return

        if (checked)
            currentItemType = gfhcDragItem.itemsList[0].itemType

        switch(currentItemType)
        {
            case App.UniverseDragItem:
            case App.FixtureDragItem:
            {
                if (previousView != "")
                {
                    fixtureAndFunctions.currentViewQML = previousView
                    previousView = ""
                }

                if (fixtureManager.propertyEditEnabled !== checked)
                {
                    if (checked)
                        leftSidePanel.width += UISettings.sidePanelWidth
                    else
                        leftSidePanel.width -= UISettings.sidePanelWidth

                    fixtureManager.propertyEditEnabled = checked
                }
            }
            break
            case App.FixtureGroupDragItem:
            {
                if (checked)
                {
                    if (previousView == "")
                        previousView = fixtureAndFunctions.currentViewQML
                    fixtureGroupEditor.setEditGroup(gfhcDragItem.itemsList[0].cRef)
                    fixtureAndFunctions.currentViewQML = "qrc:/FixtureGroupEditor.qml"
                }
                else
                {
                    fixtureGroupEditor.setEditGroup(null)
                    fixtureAndFunctions.currentViewQML = previousView
                }
            }
            break
        }

        if (!checked)
            currentItemType = -1
    }

    function showNameError()
    {
        fmGenericPopup.message = qsTr("An item with the same name already exists.\nPlease provide a different name.")
        fmGenericPopup.open()
    }

    function showModeError(name, mode)
    {
        fmGenericPopup.message = name + " <" + mode + "> " + qsTr("mode overlaps with another fixture!")
        fmGenericPopup.open()
    }

    function showChannelModifierEditor(itemID, channelIndex, modifierName)
    {
        chModifierEditor.itemID = itemID
        chModifierEditor.chIndex = channelIndex
        chModifierEditor.modName = modifierName
        chModifierEditor.open()
    }

    CustomPopupDialog
    {
        id: fmGenericPopup
        visible: false
        title: qsTr("Error")
        message: ""
        onAccepted: {}
    }

    PopupChannelModifiers
    {
        id: chModifierEditor
        visible: false

        onAccepted: fixtureManager.setChannelModifier(itemID, chIndex)
    }

    ColumnLayout
    {
        anchors.fill: parent
        spacing: 0

        Rectangle
        {
            id: topBar
            implicitWidth: fgmContainer.width
            implicitHeight: UISettings.iconSizeMedium
            z: 5
            gradient: Gradient
            {
                GradientStop { position: 0; color: UISettings.toolbarStartSub }
                GradientStop { position: 1; color: UISettings.toolbarEnd }
            }

            RowLayout
            {
                id: topBarRowLayout
                width: parent.width
                y: 1

                spacing: 4

                IconButton
                {
                    id: addGrpButton
                    visible: allowEditing
                    z: 2
                    width: height
                    height: topBar.height - 2
                    faSource: FontAwesome.fa_plus
                    faColor: "limegreen"
                    tooltip: qsTr("Add a new fixture group")
                    onClicked: contextManager.createFixtureGroup()
                }

                IconButton
                {
                    id: delItemButton
                    visible: allowEditing
                    z: 2
                    width: height
                    height: topBar.height - 2
                    faSource: FontAwesome.fa_minus
                    faColor: "crimson"
                    tooltip: qsTr("Remove the selected items")
                    onClicked:
                    {
                        updateItems()

                        // a copy, since it gets updated along with the tree
                        var items = gfhcDragItem.itemsList
                        var fxDeleteList = []
                        var fxGroupDeleteList = []

                        for (var i = 0; i < items.length; i++)
                        {
                            var item = items[i]

                            switch (item.itemType)
                            {
                                case App.UniverseDragItem:
                                break
                                case App.FixtureGroupDragItem:
                                    fxGroupDeleteList.push(item.cRef.id)
                                break
                                case App.FixtureDragItem:
                                    if (item.inGroup)
                                        fixtureManager.deleteFixtureInGroup(item.subID, item.itemID)
                                    else
                                        fxDeleteList.push(item.itemID)
                                break
                            }
                        }

                        if (fxDeleteList.length)
                        {
                            contextManager.resetFixtureSelection()
                            fixtureManager.deleteFixtures(fxDeleteList)
                        }

                        if (fxGroupDeleteList.length)
                            fixtureManager.deleteFixtureGroups(fxGroupDeleteList)
                    }
                }

                IconButton
                {
                    visible: !allowEditing || editingProperties
                    z: 2
                    width: height
                    height: topBar.height - 2
                    faSource: FontAwesome.fa_check_double
                    //faColor: UISettings.fgMain
                    tooltip: qsTr("Apply changes to fixtures of the same type")
                    checkable: true

                    onToggled: modelProvider ? modelProvider.applyToSameType(checked) :
                                               fixtureManager.applyToSameType(checked)
                }

                // Spacer
                Rectangle { Layout.fillWidth: true }

                IconButton
                {
                    id: searchItem
                    z: 2
                    width: height
                    height: topBar.height - 2
                    bgColor: UISettings.bgMedium
                    faColor: checked ? "white" : "gray"
                    faSource: FontAwesome.fa_magnifying_glass
                    checkable: true
                    tooltip: qsTr("Set a Group/Fixture/Channel search filter")
                    Component.onCompleted: checked = (modelProvider ? modelProvider.searchFilter : fixtureManager.searchFilter).length > 0
                    onToggled:
                    {
                        fixtureManager.searchFilter = ""
                        sTextInput.clear()
                        if (checked)
                            sTextInput.forceActiveFocus()
                    }
                }

                // replacement of the Ctrl key on touch screens
                IconButton
                {
                    z: 2
                    width: height
                    height: topBar.height - 2
                    visible: mainView.isAndroid || groupsTree.touchMode || checked
                    bgColor: UISettings.bgMedium
                    faColor: checked ? "white" : "gray"
                    faSource: FontAwesome.fa_list_check
                    checkable: true
                    tooltip: qsTr("Select multiple items")
                    onToggled: groupsTree.multiSelection = checked
                }

                IconButton
                {
                    id: renameButton
                    visible: allowEditing
                    z: 2
                    width: height
                    height: topBar.height - 2
                    imgSource: "qrc:/rename.svg"
                    tooltip: qsTr("Rename the selected items")
                    enabled: false

                    onClicked:
                    {
                        updateItems()
                        if (gfhcDragItem.itemsList.length === 0)
                            return
                        renamePopup.showNumbering = gfhcDragItem.itemsList.length > 1 ? true : false
                        renamePopup.editText = gfhcDragItem.itemsList[0].textLabel
                        renamePopup.open()
                    }

                    PopupRenameItems
                    {
                        id: renamePopup
                        title: qsTr("Rename items")
                        onAccepted:
                        {
                            // a copy, since it gets updated along with the tree
                            var items = gfhcDragItem.itemsList
                            var item
                            var ret

                            if (numberingEnabled)
                            {
                                var currNum = startNumber
                                var i, zeroes = ""

                                for (i = 0; i < digits; i++)
                                    zeroes += '0'

                                for (i = 0; i < items.length; i++)
                                {
                                    item = items[i]
                                    var zerofilled = (zeroes + currNum).slice(-digits);
                                    var finalName = editText + " " + zerofilled
                                    currNum++

                                    if (item.itemType === App.FixtureDragItem)
                                        ret = fixtureManager.renameFixture(item.itemID, finalName)
                                    else if (item.itemType === App.FixtureGroupDragItem)
                                        ret = fixtureManager.renameFixtureGroup(item.itemID, finalName)

                                    if (ret === false)
                                        break
                                }
                            }
                            else
                            {
                                item = items[0]

                                if (item.itemType === App.FixtureDragItem)
                                    ret = fixtureManager.renameFixture(item.itemID, editText)
                                else if (item.itemType === App.FixtureGroupDragItem)
                                    ret = fixtureManager.renameFixtureGroup(item.itemID, editText)
                            }

                            if (ret === false)
                                showNameError()
                        }
                    }
                }

                IconButton
                {
                    id: infoButton
                    visible: allowEditing
                    z: 2
                    width: height
                    height: topBar.height - 2
                    faSource: FontAwesome.fa_circle_info
                    faColor: "skyblue"
                    tooltip: qsTr("Inspect the selected item")
                    enabled: false
                    checkable: true

                    onToggled: updateInfoView(checked)
                }

                IconButton
                {
                    id: editButton
                    visible: allowEditing
                    width: height
                    height: topBar.height - 2
                    imgSource: "qrc:/edit.svg"
                    tooltip: qsTr("Toggle selected item editing")
                    checkable: true

                    onToggled: updateEditingView(checked)
                }

                IconButton
                {
                    id: linkedButton
                    visible: editingProperties
                    enabled: false
                    width: height
                    height: topBar.height - 2
                    faSource: FontAwesome.fa_link
                    faColor: "white"
                    tooltip: qsTr("Add/Remove a linked fixture")
                    onClicked: contextManager.setLinkedFixture(gfhcDragItem.itemsList[0].itemID)
                }
            }
        } // RowLayout

        Rectangle
        {
            id: propertiesHeader
            visible: editingProperties
            implicitHeight: UISettings.iconSizeMedium
            implicitWidth: groupsTree.rowsWidth
            z: 5
            color: UISettings.bgMedium

            RobotoText { label: qsTr("Name"); height: parent.height }

            // same positions as the columns of FixtureTreeExtras
            Row
            {
                anchors.right: parent.right
                height: parent.height

                Rectangle { width: 1; height: parent.height }
                RobotoText { label: qsTr("Mode"); width: UISettings.chPropsModesWidth; height: parent.height }
                Rectangle { width: 1; height: parent.height }
                RobotoText { label: qsTr("Flags"); width: UISettings.chPropsFlagsWidth; height: parent.height }
                Rectangle { width: 1; height: parent.height }
                RobotoText { label: qsTr("Can fade"); width: UISettings.chPropsCanFadeWidth; height: parent.height }
                Rectangle { width: 1; height: parent.height }
                RobotoText { label: qsTr("Behaviour"); width: UISettings.chPropsPrecedenceWidth; height: parent.height }
                Rectangle { width: 1; height: parent.height }
                RobotoText { label: qsTr("Modifier"); width: UISettings.chPropsModifierWidth; height: parent.height }
            }
        }

        Rectangle
        {
            id: searchBox
            visible: searchItem.checked
            width: fgmContainer.width
            implicitHeight: UISettings.iconSizeMedium
            z: 5
            color: UISettings.bgMedium
            radius: 5
            border.width: 2
            border.color: UISettings.borderColorDark

            TextInput
            {
                id: sTextInput
                y: 3
                height: parent.height - 6
                width: parent.width - height - 6
                color: UISettings.fgMain
                Component.onCompleted: text = modelProvider ? modelProvider.searchFilter : fixtureManager.searchFilter
                font.family: "Roboto Condensed"
                font.pixelSize: parent.height - 6
                selectionColor: UISettings.highlightPressed
                selectByMouse: true

                onDisplayTextChanged: modelProvider ? modelProvider.searchFilter = displayText.trim() : fixtureManager.searchFilter = displayText.trim()
            }

            MouseArea
            {
                anchors.right: parent.right
                anchors.rightMargin: 3
                anchors.verticalCenter: parent.verticalCenter
                width: height
                height: parent.height - 6
                visible: sTextInput.displayText.length > 0
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: sTextInput.clear()

                Text
                {
                    anchors.centerIn: parent
                    color: parent.pressed ? UISettings.highlight : parent.containsMouse ? UISettings.hover : "gray"
                    font.family: UISettings.fontAwesomeFontName
                    font.pixelSize: parent.height - 6
                    text: FontAwesome.fa_xmark
                }
            }
        }

        CustomTreeView
        {
            id: groupsTree
            Layout.fillWidth: true
            Layout.fillHeight: true
            z: 4

            model: modelProvider ? modelProvider.groupsTreeModel : fixtureManager.groupsTreeModel
            iconBackground: true
            allowRename: allowEditing && !modelProvider && gfhcDragItem.itemsList.length === 1 &&
                         (gfhcDragItem.itemsList[0].itemType === App.FixtureDragItem ||
                          gfhcDragItem.itemsList[0].itemType === App.FixtureGroupDragItem)
            // there is nothing to drag when picking channels
            dragItem: model && model.checkable ? null : gfhcDragItem

            trailingDelegate:
                FixtureTreeExtras
                {
                    editing: editingProperties
                    onModeRejected: (name, mode) => showModeError(name, mode)
                }


            onUserSelection: (node, modifiers) =>
            {
                contextManager.selectTreeItems(model)
                updateItems()

                // when editing a group, clicking a fixture/head that belongs to it
                // selects its heads on the grid instead of switching to the fixture editor
                if (editButton.checked && currentItemType === App.FixtureGroupDragItem &&
                    (node.type === App.FixtureDragItem || node.type === App.HeadDragItem) &&
                    fixtureGroupEditor.selectFixtureHeads(node.nodeID, node.type === App.HeadDragItem ? node.nodeData.headIndex : -1,
                                                          modifiers))
                    return

                updateButtons(node.type, node.nodeID)
            }

            onItemActivated: (node) =>
            {
                if (allowEditing === false && node.type === App.FixtureDragItem)
                    fgmContainer.doubleClicked(node.nodeID, node.type)
            }

            onItemRenamed: (node, name) =>
            {
                var success = node.type === App.FixtureDragItem ? fixtureManager.renameFixture(node.nodeID, name)
                                                                : fixtureManager.renameFixtureGroup(node.nodeID, name)
                if (!success)
                    showNameError()
            }

            onDragStarted: (node) =>
            {
                updateItems()
                gfhcDragItem.itemLabel = node.label
                gfhcDragItem.itemIcon = node.icon.length > 1 ? node.icon : ""
            }

            // items can be selected already. Also, modelProvider is set after loading this component
            onModelChanged: Qt.callLater(updateItems)

            Connections
            {
                target: groupsTree.model
                ignoreUnknownSignals: true
                // selecting many fixtures at once changes the selection several times
                function onSelectionChanged() { Qt.callLater(updateItems) }
            }

            // Group / Fixture / Head draggable item
            GenericMultiDragItem
            {
                id: gfhcDragItem

                visible: groupsTree.dragActive && itemsList.length > 0

                Drag.active: groupsTree.dragActive
                Drag.source: gfhcDragItem
                Drag.keys: [ "fixture" ]
            }
        } // CustomTreeView
    } // ColumnLayout
}
