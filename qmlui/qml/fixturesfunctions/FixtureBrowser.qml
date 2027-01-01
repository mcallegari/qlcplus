/*
  Q Light Controller Plus
  FixtureBrowser.qml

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
import "FixtureDrag.js" as FxDragJS
import "."

Rectangle
{
    id: browserRoot
    anchors.fill: parent
    color: "transparent"

    property int manufacturerIndex: fixtureBrowser.manufacturerIndex
    property string selectedModel
    property var importFileDialog: null

    /* Android only: fixtures are imported into a shared storage folder
       (e.g. Documents/QLC+), which is asked only the first time */
    function importFixture()
    {
        if (qlcplus.hasUserDataFolder())
            openImportFileDialog()
        else
            mainView.requestUserDataFolder(qsTr("Import a fixture definition."), openImportFileDialog)
    }

    function openImportFileDialog()
    {
        if (importFileDialog === null)
        {
            importFileDialog = Qt.createComponent("qrc:/AndroidFileDialog.qml").createObject(browserRoot)
            importFileDialog.title = qsTr("Import a fixture definition")
            importFileDialog.fileAccepted.connect(function(selected) {
                if (fixtureBrowser.importDefinition(selected.toString()))
                    showImportResult(qsTr("Fixture definition imported."))
                else
                    showImportResult(qsTr("The selected file is not a valid fixture definition."))
            })
        }
        importFileDialog.open()
    }

    /** Select a $model of the current manufacturer, and show its properties.
      * With an empty $model, nothing is selected */
    function selectModel(model)
    {
        fixtureBrowser.selectedModel = model
        panelPropsRect.visible = model === "Generic RGB Panel"
        fxPropsRect.visible = model !== "" && !panelPropsRect.visible
        editButton.enabled = model !== ""
    }

    function showImportResult(message)
    {
        importResultPopup.message = message
        importResultPopup.open()
    }

    CustomPopupDialog
    {
        id: errorPopup
        standardButtons: Dialog.Ok
        title: qsTr("Error")
        message: qsTr("Address overlapping detected.\nPlease set another DMX address.")
        onAccepted: close()
    }

    CustomPopupDialog
    {
        id: importResultPopup
        standardButtons: Dialog.Ok
        title: qsTr("Import a fixture definition")
        onAccepted: close()
    }

    RowLayout
    {
        id: toolBar
        z: 1
        width: parent.width
        height: UISettings.iconSizeMedium

        Rectangle
        {
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: UISettings.bgMedium
            radius: 5
            border.width: 2
            border.color: UISettings.borderColorDark

            Text
            {
                id: searchIcon
                x: 6
                width: height
                height: parent.height - 6
                anchors.verticalCenter: parent.verticalCenter
                color: "gray"
                font.family: UISettings.fontAwesomeFontName
                font.pixelSize: height - 6
                text: FontAwesome.fa_magnifying_glass
            }

            TextInput
            {
                id: searchInput
                x: searchIcon.width + 14
                y: 3
                height: parent.height - 6
                width: parent.width - x - height - 6
                color: UISettings.fgMain
                font.family: UISettings.robotoFontName
                font.pixelSize: height - 6
                selectionColor: UISettings.highlightPressed
                selectByMouse: true

                Component.onCompleted: text = fixtureBrowser.searchFilter
                onDisplayTextChanged:
                {
                    fixtureBrowser.searchFilter = displayText.trim()
                    // leaving the search results resets the selected manufacturer
                    if (fixtureBrowser.selectedManufacturer === "")
                        browserRoot.selectModel("")
                }
            }

            MouseArea
            {
                anchors.right: parent.right
                anchors.rightMargin: 3
                anchors.verticalCenter: parent.verticalCenter
                width: height
                height: parent.height - 6
                visible: searchInput.displayText.length > 0
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: searchInput.clear()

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

        IconButton
        {
            width: height
            height: toolBar.height - 2
            faSource: FontAwesome.fa_plus
            faColor: "limegreen"
            tooltip: qsTr("Create a new fixture definition")
            onClicked: qlcplus.createFixture()
        }

        IconButton
        {
            visible: Qt.platform.os === "android"
            width: height
            height: toolBar.height - 2
            faSource: FontAwesome.fa_file_import
            faColor: UISettings.fgMain
            tooltip: qsTr("Import a fixture definition")
            onClicked: browserRoot.importFixture()
        }

        IconButton
        {
            id: editButton
            enabled: fixtureBrowser.selectedModel.length ? true : false
            width: height
            height: toolBar.height - 2
            imgSource: "qrc:/edit.svg"
            tooltip: qsTr("Edit the selected fixture definition")
            onClicked: qlcplus.editFixture(fixtureBrowser.selectedManufacturer, fixtureBrowser.selectedModel)
        }

        IconButton
        {
            id: remapButton
            width: height
            height: toolBar.height - 2
            faSource: FontAwesome.fa_shuffle
            faColor: "gold"
            tooltip: qsTr("Remap fixtures...")
            onClicked:
            {
                fixtureRemapManager.reset()
                fixtureAndFunctions.previousView = fixtureAndFunctions.currentViewQML
                fixtureAndFunctions.currentViewQML = "qrc:/FixtureRemap.qml"
            }
        }
    }

    ListView
    {
        id: manufacturerList
        visible: fixtureBrowser.selectedManufacturer.length === 0 && fixtureBrowser.searchFilter.length < 3
        z: 0
        width: parent.width - 12
        height: parent.height - toolBar.height - 12
        anchors.top: toolBar.bottom
        anchors.margins: 6
        focus: true

        boundsBehavior: Flickable.StopAtBounds
        currentIndex: manufacturerIndex

        highlight: Component
        {
            Rectangle
            {
                y: manufacturerList.currentItem.y
                width: parent.width
                height: UISettings.listItemHeight
                color: UISettings.highlight
            }
        }
        highlightFollowsCurrentItem: false

        model: fixtureBrowser.manufacturers
        delegate:
            FixtureBrowserDelegate
            {
                width: modelsList.width - (manufScroll.visible ? manufScroll.width : 0)
                isManufacturer: true
                textLabel: modelData
                onMouseEvent: (type, iID, iType, qItem, mouseMods) =>
                {
                    if (type === App.Clicked)
                    {
                        mfText.label = modelData
                        fixtureBrowser.manufacturerIndex = index
                        fixtureBrowser.selectedManufacturer = modelData
                        modelsList.currentIndex = -1
                    }
                }
            }

        Component.onCompleted: manufacturerList.positionViewAtIndex(manufacturerIndex, ListView.Center)

        ScrollBar.vertical: CustomScrollBar { id: manufScroll }
    }

    Rectangle
    {
        id: fixtureArea
        visible: fixtureBrowser.selectedManufacturer.length && fixtureBrowser.searchFilter.length < 3
        color: "transparent"

        width: parent.width
        height: parent.height - toolBar.height - (fxPropsRect.visible ? fxPropsRect.height : 0)
        anchors.top: toolBar.bottom
        anchors.margins: 6

        Rectangle
        {
            id: manufBackLink
            height: UISettings.iconSizeMedium
            z: 1
            anchors.right: parent.right
            anchors.left: parent.left
            color: blMouseArea.pressed ? UISettings.bgLight : UISettings.bgMedium

            // left arrow
            Text
            {
                id: leftArrow
                anchors.left: parent.left
                anchors.leftMargin: 5
                anchors.verticalCenter: parent.verticalCenter
                color: UISettings.fgLight
                font.family: UISettings.fontAwesomeFontName
                font.pixelSize: parent.height - 8
                text: FontAwesome.fa_chevron_left
            }

            RobotoText
            {
                id: mfText
                anchors.left: leftArrow.right
                anchors.leftMargin: 10
                anchors.verticalCenter: parent.verticalCenter
                fontSize: UISettings.textSizeDefault
                fontBold: true
                labelColor: UISettings.fgMedium
            }
            MouseArea
            {
                id: blMouseArea
                anchors.fill: parent
                hoverEnabled: true

                onClicked:
                {
                    fxPropsRect.visible = false
                    panelPropsRect.visible = false
                    fixtureBrowser.selectedManufacturer = ""
                    editButton.enabled = false
                }
            }
        }

        ListView
        {
            id: modelsList
            z: 0

            width: parent.width - 12
            height: parent.height - manufBackLink.height - 12
            anchors.top: manufBackLink.bottom
            anchors.margins: 6

            focus: true
            boundsBehavior: Flickable.StopAtBounds
            highlight:
                Rectangle
                {
                    width: modelsList.width
                    height: UISettings.listItemHeight - 2
                    color: UISettings.highlight
                    y: modelsList.currentItem ? modelsList.currentItem.y + 1 : 0
                }
            highlightFollowsCurrentItem: false

            model: fixtureBrowser.modelsList
            delegate:
                FixtureBrowserDelegate
                {
                    id: dlg
                    width: modelsList.width - (modelsScroll.visible ? modelsScroll.width : 0)
                    manufacturer: fixtureBrowser.selectedManufacturer
                    textLabel: modelData

                    onMouseEvent: (type, iID, iType, qItem, mouseMods) =>
                    {
                        if (type === App.Clicked)
                        {
                            modelsList.currentIndex = index
                            browserRoot.selectModel(modelData)
                        }
                    }
                    onOverlappingEvent: errorPopup.open()
                }
            ScrollBar.vertical: CustomScrollBar { id: modelsScroll }
        }
    }

    CustomTreeView
    {
        id: searchTree
        visible: fixtureBrowser.searchFilter.length >= 3

        width: parent.width
        height: parent.height - toolBar.height - (fxPropsRect.visible ? fxPropsRect.height : 0) -
                (panelPropsRect.visible ? panelPropsRect.height : 0) - 12
        anchors.top: toolBar.bottom
        anchors.margins: 6
        singleSelection: true

        model: fixtureBrowser.searchTreeModel

        // user fixture symbol
        trailingDelegate:
            Text
            {
                visible: parent !== null && parent.nodeType === App.FixtureDragItem &&
                         fixtureBrowser.isUserDefinition(parent.nodeData.manufacturer, parent.nodeLabel)
                height: UISettings.listItemHeight
                rightPadding: 5
                verticalAlignment: Text.AlignVCenter
                color: UISettings.fgMain
                font.family: UISettings.fontAwesomeFontName
                font.pixelSize: height - 5
                text: FontAwesome.fa_user
            }

        function selectNode(node)
        {
            if (!node.isContainer)
                fixtureBrowser.selectedManufacturer = node.nodeData.manufacturer
            browserRoot.selectModel(node.isContainer ? "" : node.label)
        }

        onUserSelection: (node) => selectNode(node)

        // as for the models list, FixtureDrag.js takes care of the item to drag.
        // This one only follows the cursor
        dragItem:
            Item
            {
                id: fxDraggableItem

                property bool active: false
                property int modifiers: 0

                function updateDrag()
                {
                    // at the end of a drag, the item goes back to the tree
                    if (active && parent === mainView)
                        FxDragJS.handleDrag({ x: searchTree.rowHeight / 2, y: searchTree.rowHeight / 2 })
                }

                onXChanged: updateDrag()
                onYChanged: updateDrag()
            }

        onDragStarted: (node) =>
        {
            if (node.isContainer)
                return

            selectNode(node)
            FxDragJS.initProperties()
            fxDraggableItem.active = true
            fxDraggableItem.updateDrag()
        }

        onDragActiveChanged:
        {
            if (dragActive || !fxDraggableItem.active)
                return

            fxDraggableItem.active = false
            if (FxDragJS.endDrag(null) === false)
                errorPopup.open()
        }
    }

    FixtureProperties
    {
        id: fxPropsRect
        anchors.right: parent.right
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 8
        visible: false
    }

    RGBPanelProperties
    {
        objectName: "RGBPanelProps"
        id: panelPropsRect
        anchors.right: parent.right
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 8
        visible: false
    }
}
