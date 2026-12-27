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

    signal doubleClicked(int ID, int type)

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
                    onClicked:
                    {
                        var groupID = contextManager.createFixtureGroup()
                        if (groupID < 0)
                            return

                        // ask for the name of the new group right away
                        newGroupPopup.groupID = groupID
                        newGroupPopup.defaultName = fixtureManager.fixtureGroupName(groupID)
                        newGroupPopup.editText = newGroupPopup.defaultName
                        newGroupPopup.open()
                    }

                    PopupRenameItems
                    {
                        id: newGroupPopup
                        title: qsTr("Name of the new group")
                        showNumbering: false

                        property int groupID: -1
                        property string defaultName: ""

                        onAccepted:
                        {
                            // name left unchanged: keep the default name
                            if (editText !== defaultName &&
                                fixtureManager.renameFixtureGroup(groupID, editText) === false)
                            {
                                fmGenericPopup.message = qsTr("A group with the same name already exists.")
                                fmGenericPopup.open()
                            }
                            groupID = -1
                        }

                        // creation cancelled: remove the new group
                        onRejected:
                        {
                            if (groupID >= 0)
                                fixtureManager.deleteFixtureGroups([groupID])
                            groupID = -1
                        }
                    }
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
                        if (gfhcDragItem.itemsList.length === 0)
                            return

                        var fxDeleteList = []
                        var fxGroupDeleteList = []

                        for (var i = 0; i < gfhcDragItem.itemsList.length; i++)
                        {
                            var item = gfhcDragItem.itemsList[i]

                            switch (item.itemType)
                            {
                                case App.UniverseDragItem:
                                break
                                case App.FixtureGroupDragItem:
                                    fxGroupDeleteList.push(item.cRef.id)
                                break
                                case App.FixtureDragItem:
                                    if (item.inGroup)
                                        fixtureManager.deleteFixtureInGroup(item.subID, item.itemID, item.nodePath)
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
                    visible: !allowEditing || fixtureManager.propertyEditEnabled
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
                            var item
                            var ret

                            if (numberingEnabled)
                            {
                                var currNum = startNumber
                                var i, zeroes = ""

                                for (i = 0; i < digits; i++)
                                    zeroes += '0'

                                for (i = 0; i < gfhcDragItem.itemsList.length; i++)
                                {
                                    item = gfhcDragItem.itemsList[i]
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
                                item = gfhcDragItem.itemsList[0];

                                if (item.itemType === App.FixtureDragItem)
                                    ret = fixtureManager.renameFixture(item.itemID, editText)
                                else if (item.itemType === App.FixtureGroupDragItem)
                                    ret = fixtureManager.renameFixtureGroup(item.itemID, editText)
                            }

                            if (ret === false)
                            {
                                fmGenericPopup.message = qsTr("An item with the same name already exists.\nPlease provide a different name.")
                                fmGenericPopup.open()
                            }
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
                    visible: fixtureManager.propertyEditEnabled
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
            visible: fixtureManager.propertyEditEnabled
            implicitHeight: UISettings.iconSizeMedium
            implicitWidth: fgmContainer.width - (gEditScrollBar.visible ? gEditScrollBar.width : 0)
            z: 5
            color: UISettings.bgMedium

            RowLayout
            {
                anchors.fill: parent

                RobotoText { label: qsTr("Name"); Layout.fillWidth: true; height: parent.height }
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

        ListView
        {
            id: groupListView
            //implicitWidth: fgmContainer.width
            Layout.fillWidth: true
            Layout.fillHeight: true
            //height: fgmContainer.height - topBar.height -
            //        (searchBox.visible ? searchBox.height : 0) -
            //        (propertiesHeader.visible ? propertiesHeader.height : 0)
            z: 4
            boundsBehavior: Flickable.StopAtBounds

            property bool dragActive: false

            model: modelProvider ? modelProvider.groupsTreeModel : fixtureManager.groupsTreeModel
            delegate:
              Component
              {
                Loader
                {
                    //width: groupListView.width - (gEditScrollBar.visible ? gEditScrollBar.width : 0)
                    source: hasChildren ? "qrc:/TreeNodeDelegate.qml" : ""
                    onLoaded:
                    {
                        //console.log("[groupEditor] Item " + label + " has children: " + hasChildren)
                        item.width = Qt.binding(function() { return fgmContainer.width - (gEditScrollBar.visible ? gEditScrollBar.width : 0) })
                        item.cRef = classRef
                        item.textLabel = Qt.binding(function() { return label })
                        item.isSelected = Qt.binding(function() { return isSelected })
                        item.dragItem = gfhcDragItem

                        if (hasChildren)
                        {
                            item.itemIcon = "qrc:/group.svg"
                            if (type)
                            {
                                item.itemType = type
                                if (type === App.UniverseDragItem)
                                    isExpanded = true
                            }
                            item.isExpanded = isExpanded
                            item.nodePath = path
                            item.subTreeDelegate = "qrc:/FixtureNodeDelegate.qml"
                            item.childrenDelegate = "qrc:/FixtureNodeDelegate.qml"
                            item.nodeChildren = childrenModel
                        }
                    }
                    Connections
                    {
                        target: item

                        function onMouseEvent(type, iID, iType, qItem, mouseMods)
                        {
                            switch (type)
                            {
                                case App.Pressed:
                                    var posnInWindow = qItem.mapToItem(mainView, qItem.x, qItem.y)
                                    gfhcDragItem.parent = mainView
                                    gfhcDragItem.x = posnInWindow.x - (gfhcDragItem.width / 4)
                                    gfhcDragItem.y = posnInWindow.y - (gfhcDragItem.height / 4)
                                    if (!qItem.isSelected || gfhcDragItem.itemsList.indexOf(qItem) === -1)
                                    {
                                        if ((mouseMods & Qt.ControlModifier) == 0)
                                            gfhcDragItem.itemsList = []

                                        gfhcDragItem.itemsList.push(qItem)
                                        //console.log("[TOP LEVEL] Got item press event: " + gfhcDragItem.itemsList.length)

                                        if (gfhcDragItem.itemsList.length === 1)
                                        {
                                            gfhcDragItem.itemLabel = qItem.textLabel
                                            if (qItem.hasOwnProperty("itemIcon"))
                                                gfhcDragItem.itemIcon = qItem.itemIcon
                                            else
                                                gfhcDragItem.itemIcon = ""
                                        }
                                    }
                                break;
                                case App.Clicked:
                                    if (qItem === item)
                                    {
                                        model.isSelected = (mouseMods & Qt.ControlModifier) ? 2 : 1
                                        if (model.hasChildren)
                                            model.isExpanded = item.isExpanded
                                    }

                                    if (!(mouseMods & Qt.ControlModifier))
                                        contextManager.resetFixtureSelection()

                                    console.log("Item clicked. Type: " + qItem.itemType + ", id: " + iID)

                                    var itemID = iID

                                    switch (qItem.itemType)
                                    {
                                        case App.FixtureDragItem:
                                            contextManager.setFixtureSelection(iID, -1, true)
                                        break
                                        case App.HeadDragItem:
                                            itemID = qItem.itemID
                                            contextManager.setFixtureSelection(qItem.itemID, iID, true)
                                        break
                                        case App.UniverseDragItem:
                                            contextManager.setFixtureGroupSelection(iID, true, true)
                                        break
                                        case App.FixtureGroupDragItem:
                                            contextManager.setFixtureGroupSelection(iID, true, false)
                                        break
                                    }

                                    // when editing a group, clicking a fixture/head that belongs to it
                                    // selects its heads on the grid instead of switching to the fixture editor
                                    if (editButton.checked && currentItemType === App.FixtureGroupDragItem &&
                                        (qItem.itemType === App.FixtureDragItem || qItem.itemType === App.HeadDragItem) &&
                                        fixtureGroupEditor.selectFixtureHeads(itemID, qItem.itemType === App.HeadDragItem ? iID : -1, mouseMods))
                                        break

                                    updateButtons(qItem.itemType, itemID)
                                break;
                                case App.DoubleClicked:
                                    if (qItem === item && model.hasChildren)
                                    {
                                        item.isExpanded = !item.isExpanded
                                        model.isExpanded = item.isExpanded
                                    }
                                    else if (allowEditing == false && qItem.itemType === App.FixtureDragItem)
                                    {
                                        fgmContainer.doubleClicked(iID, qItem.itemType)
                                    }
                                break;
                                case App.DragStarted:
                                    if (qItem === item && !model.isSelected)
                                    {
                                        model.isSelected = 1
                                        // invalidate the modifiers to force a single selection
                                        mouseMods = -1
                                    }

                                    groupListView.dragActive = true
                                    UISettings.internalDragActive = true
                                break;
                                case App.DragFinished:
                                    gfhcDragItem.Drag.drop()
                                    gfhcDragItem.parent = groupListView
                                    gfhcDragItem.x = 0
                                    gfhcDragItem.y = 0
                                    groupListView.dragActive = false
                                    UISettings.internalDragActive = false
                                    //gfhcDragItem.itemsList = []
                                break;
                            }
                        }

                        function onPathChanged(oldPath, newPath)
                        {
                            for (var i = 0; i < gfhcDragItem.itemsList.length; i++)
                            {
                                var item = gfhcDragItem.itemsList[i]

                                if (item.itemType === App.FixtureGroupDragItem)
                                {
                                    fixtureManager.renameFixtureGroup(item.itemID, newPath)
                                    return
                                }
                            }
                        }
                    }
                } // Loader
              } // Component

            ScrollBar.vertical: CustomScrollBar {
                id: gEditScrollBar
            }

            // Group / Fixture / Head / Channel draggable item
            GenericMultiDragItem
            {
                id: gfhcDragItem

                visible: groupListView.dragActive

                Drag.active: groupListView.dragActive
                Drag.source: gfhcDragItem
                Drag.keys: [ "fixture" ]
            }
        } // ListView
    } // ColumnLayout
}
