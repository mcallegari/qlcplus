/*
  Q Light Controller Plus
  FunctionManager.qml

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
    id: fmContainer
    anchors.fill: parent
    color: "transparent"
    clip: true

    property bool allowEditing: true

    signal requestView(int ID, string qmlSrc, bool back)
    signal doubleClicked(int ID, int type)

    readonly property bool canEdit: allowEditing && (qlcplus.accessMask & App.AC_FunctionEditing)

    /** Restore the list scroll position and keep track of it from now on.
      * Called only by the side panels hosting the main Function list */
    function restoreScroll()
    {
        functionsTree.restoreScroll(UIState.get("functionScroll", 0))
        functionsTree.scrollRestored = true
    }

    /** Create a folder with a unique name and let the user change it */
    function addFolder()
    {
        var name = qsTr("New folder")
        for (var i = 1; i < 100; i++)
        {
            if (functionManager.createFolder(name))
            {
                functionsTree.forceActiveFocus()
                functionsTree.startEditing()
                return
            }
            name = qsTr("New folder") + " " + i
        }
    }

    function loadFunctionEditor(funcID, funcType)
    {
        if (!(qlcplus.accessMask & App.AC_FunctionEditing))
            return

        //console.log("Request to open Function editor. ID: " + funcID + " type: " + funcType)
        functionManager.setEditorFunction(funcID, false, false)
        var editorRes = functionManager.getEditorResource(funcID)

        if (funcType === QLCFunction.ShowType)
        {
            showManager.currentShowID = funcID
            mainView.switchToContext("SHOWMGR", editorRes)
        }
        else
            fmContainer.requestView(funcID, editorRes, false)
    }

    function setFunctionFilter(fType, checked)
    {
        if (checked === true)
            functionManager.setFunctionFilter(fType, true);
        else
            functionManager.setFunctionFilter(fType, false);
    }

    ColumnLayout
    {
      anchors.fill: parent
      spacing: 3

      Rectangle
      {
        id: topBar
        Layout.fillWidth: true
        height: UISettings.iconSizeMedium
        z: 5
        gradient: Gradient
        {
            GradientStop { position: 0; color: UISettings.toolbarStartSub }
            GradientStop { position: 1; color: UISettings.toolbarEnd }
        }

        RowLayout
        {
            width: parent.width
            height: parent.height
            y: 1

            spacing: 4

            IconButton
            {
                z: 2
                width: height
                height: topBar.height - 2
                imgSource: "qrc:/scene.svg"
                checkable: true
                checked: functionManager.functionsFilter & QLCFunction.SceneType
                tooltip: qsTr("Scenes")
                counter: functionManager.sceneCount
                onCheckedChanged: setFunctionFilter(QLCFunction.SceneType, checked)
            }
            IconButton
            {
                z: 2
                width: height
                height: topBar.height - 2
                imgSource: "qrc:/chaser.svg"
                checkable: true
                checked: functionManager.functionsFilter & QLCFunction.ChaserType
                tooltip: qsTr("Chasers")
                counter: functionManager.chaserCount
                onCheckedChanged: setFunctionFilter(QLCFunction.ChaserType, checked)
            }
            IconButton
            {
                z: 2
                width: height
                height: topBar.height - 2
                imgSource: "qrc:/sequence.svg"
                checkable: true
                checked: functionManager.functionsFilter & QLCFunction.SequenceType
                tooltip: qsTr("Sequences")
                counter: functionManager.sequenceCount
                onCheckedChanged: setFunctionFilter(QLCFunction.SequenceType, checked)
            }
            IconButton
            {
                z: 2
                width: height
                height: topBar.height - 2
                imgSource: "qrc:/efx.svg"
                checkable: true
                checked: functionManager.functionsFilter & QLCFunction.EFXType
                tooltip: qsTr("EFX")
                counter: functionManager.efxCount
                onCheckedChanged: setFunctionFilter(QLCFunction.EFXType, checked)
            }
            IconButton
            {
                z: 2
                width: height
                height: topBar.height - 2
                imgSource: "qrc:/collection.svg"
                checkable: true
                checked: functionManager.functionsFilter & QLCFunction.CollectionType
                tooltip: qsTr("Collections")
                counter: functionManager.collectionCount
                onCheckedChanged: setFunctionFilter(QLCFunction.CollectionType, checked)
            }
            IconButton
            {
                z: 2
                width: height
                height: topBar.height - 2
                imgSource: "qrc:/rgbmatrix.svg"
                checkable: true
                checked: functionManager.functionsFilter & QLCFunction.RGBMatrixType
                tooltip: qsTr("RGB Matrices")
                counter: functionManager.rgbMatrixCount
                onCheckedChanged: setFunctionFilter(QLCFunction.RGBMatrixType, checked)
            }
            IconButton
            {
                z: 2
                width: height
                height: topBar.height - 2
                imgSource: "qrc:/showmanager.svg"
                checkable: true
                checked: functionManager.functionsFilter & QLCFunction.ShowType
                tooltip: qsTr("Shows")
                counter: functionManager.showCount
                onCheckedChanged: setFunctionFilter(QLCFunction.ShowType, checked)
            }
            IconButton
            {
                z: 2
                width: height
                height: topBar.height - 2
                imgSource: "qrc:/script.svg"
                checkable: true
                checked: functionManager.functionsFilter & QLCFunction.ScriptType
                tooltip: qsTr("Scripts")
                counter: functionManager.scriptCount
                onCheckedChanged: setFunctionFilter(QLCFunction.ScriptType, checked)
            }
            IconButton
            {
                z: 2
                width: height
                height: topBar.height - 2
                imgSource: "qrc:/audio.svg"
                checkable: true
                checked: functionManager.functionsFilter & QLCFunction.AudioType
                tooltip: qsTr("Audio")
                counter: functionManager.audioCount
                onCheckedChanged: setFunctionFilter(QLCFunction.AudioType, checked)
            }
            IconButton
            {
                z: 2
                width: height
                height: topBar.height - 2
                imgSource: "qrc:/video.svg"
                checkable: true
                checked: functionManager.functionsFilter & QLCFunction.VideoType
                tooltip: qsTr("Videos")
                counter: functionManager.videoCount
                onCheckedChanged: setFunctionFilter(QLCFunction.VideoType, checked)
            }

            Rectangle { Layout.fillWidth: true }

            IconButton
            {
                id: searchFunc
                z: 2
                width: height
                height: topBar.height - 2
                bgColor: UISettings.bgMedium
                faColor: checked ? "white" : "gray"
                faSource: FontAwesome.fa_magnifying_glass
                checkable: true
                tooltip: qsTr("Set a Function search filter")
                Component.onCompleted: checked = functionManager.searchFilter.length > 0
                onToggled:
                {
                    functionManager.searchFilter = ""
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
                visible: mainView.isAndroid || functionsTree.touchMode || checked
                bgColor: UISettings.bgMedium
                faColor: checked ? "white" : "gray"
                faSource: FontAwesome.fa_list_check
                checkable: true
                tooltip: qsTr("Select multiple items")
                onToggled: functionsTree.multiSelection = checked
            }
        }
      }

      Rectangle
      {
          id: searchBox
          visible: searchFunc.checked
          Layout.fillWidth: true
          height: UISettings.iconSizeMedium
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
              Component.onCompleted: text = functionManager.searchFilter
              font.family: UISettings.robotoFontName
              font.pixelSize: parent.height - 6
              selectionColor: UISettings.highlightPressed
              selectByMouse: true

              onDisplayTextChanged: functionManager.searchFilter = displayText.trim()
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
          id: functionsTree
          Layout.fillWidth: true
          Layout.fillHeight: true
          z: 4

          property bool scrollRestored: false

          onScrollPosChanged:
          {
              if (scrollRestored)
                  UIState.set("functionScroll", scrollPos)
          }

          model: functionManager.functionsList
          allowRename: canEdit
          dragItem: fDragItem
          dropKeys: [ "function", "dumpValues" ]

          acceptsDrop: function(node, drag)
          {
              if (drag.source.fromFunctionManager === true)
                  return true

              // DMX values can be dumped only on a Scene
              return node !== null && node.type === App.FunctionDragItem && drag.keys.indexOf("dumpValues") >= 0 &&
                     functionManager.getFunction(node.nodeID).type === QLCFunction.SceneType
          }

          trailingDelegate:
              Image
              {
                  visible: parent && parent.nodeType === App.FunctionDragItem &&
                           parent.nodeID === functionManager.startupFunctionID
                  source: "qrc:/autostart.svg"
                  height: UISettings.listItemHeight
                  width: visible ? height : 0
                  sourceSize: Qt.size(height, height)
              }

          onUserSelection: (node) => functionManager.itemClicked(node.type)

          onItemActivated: (node) =>
          {
              var funcType = functionManager.getFunction(node.nodeID).type
              if (allowEditing)
                  loadFunctionEditor(node.nodeID, funcType)
              else
                  fmContainer.doubleClicked(node.nodeID, funcType)
          }

          onItemRenamed: (node, name) =>
          {
              var success = node.type === App.FunctionDragItem ? functionManager.renameFunction(node.nodeID, name)
                                                               : functionManager.renameFolder(node.path, name)
              if (!success)
                  renameErrorPopup.open()
          }

          onMenuRequested: (node) =>
          {
              if (!canEdit)
                  return
              if (node === null)
                  functionManager.selectFunctionID(-1, false)
              contextMenu.popup()
          }

          onDragStarted: (node) =>
          {
              fDragItem.itemsList = functionManager.selectedFunctionsID()
              fDragItem.itemLabel = node.label
              fDragItem.itemIcon = node.icon
          }

          onItemDropped: (node, drag) =>
          {
              if (node === null)
                  functionManager.moveFunctions("")
              else if (node.type === App.FunctionDragItem)
                  drag.source.itemDropped(node.nodeID, node.label)
              else
                  functionManager.moveFunctions(node.path)
          }

          GenericMultiDragItem
          {
              id: fDragItem

              property bool fromFunctionManager: true

              visible: functionsTree.dragActive

              Drag.active: functionsTree.dragActive
              Drag.source: fDragItem
              Drag.keys: [ "function" ]

              function itemDropped(id, name)
              {
                  functionManager.moveFunctions(functionManager.functionPath(id))
              }
          }
      } // CustomTreeView

    } // ColumnLayout

    CustomPopupDialog
    {
        id: renameErrorPopup
        standardButtons: Dialog.Ok
        title: qsTr("Error")
        message: qsTr("An item with the same name already exists.\nPlease provide a different name.")
    }

    Popup
    {
        id: contextMenu
        padding: 0

        property int functionsCount: functionManager.selectedFunctionCount
        property int itemsCount: functionsCount + functionManager.selectedFolderCount

        /** Open the menu at the cursor position, within the window */
        function popup()
        {
            var pos = functionsTree.cursorPosition(mainView)
            x = Math.max(0, Math.min(pos.x, mainView.width - implicitWidth))
            y = Math.max(0, Math.min(pos.y, mainView.height - implicitHeight))
            open()
        }

        parent: mainView
        background: Rectangle { color: UISettings.bgMedium }

        Column
        {
            ContextMenuEntry
            {
                visible: contextMenu.itemsCount === 1
                imgSource: "qrc:/rename.svg"
                entryText: qsTr("Rename")
                onClicked:
                {
                    contextMenu.close()
                    functionsTree.startEditing()
                }
            }
            ContextMenuEntry
            {
                visible: contextMenu.functionsCount > 0
                faSource: FontAwesome.fa_clone
                entryText: qsTr("Clone")
                onClicked:
                {
                    contextMenu.close()
                    functionManager.cloneFunctions()
                }
            }
            ContextMenuEntry
            {
                visible: contextMenu.functionsCount === 1
                imgSource: "qrc:/autostart.svg"
                entryText: qsTr("Set/Unset autostart")
                onClicked:
                {
                    contextMenu.close()
                    functionManager.startupFunctionID = functionManager.selectedFunctionsID()[0]
                }
            }
            ContextMenuEntry
            {
                // the confirmation popup belongs to the Functions right panel
                visible: contextMenu.itemsCount > 0 && mainView.currentContext !== "VC"
                faSource: FontAwesome.fa_minus
                faColor: "crimson"
                entryText: qsTr("Delete")
                onClicked:
                {
                    contextMenu.close()
                    contextManager.requestFunctionsDeletion()
                }
            }
            ContextMenuEntry
            {
                faSource: FontAwesome.fa_check_double
                entryText: qsTr("Select all")
                onClicked:
                {
                    contextMenu.close()
                    functionsTree.model.selectAll()
                    functionManager.itemClicked(App.FunctionDragItem)
                }
            }
            ContextMenuEntry
            {
                imgSource: "qrc:/folder.svg"
                entryText: qsTr("New folder")
                onClicked:
                {
                    contextMenu.close()
                    addFolder()
                }
            }
        }
    }
}
