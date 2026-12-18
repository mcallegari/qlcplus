/*
  Q Light Controller Plus
  FixturesAndFunctions.qml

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
import QtQuick.Controls
import QtQuick.Layouts

import "."

Rectangle
{
    id: fixtureAndFunctions
    objectName: "fixturesAndFunctions"
    anchors.fill: parent
    color: "transparent"

    // will be set later depending on currentView
    property string currentViewQML: ""
    property string previousView: ""

    // string holding the current view. Used by the C++ code
    // for dynamic items creation
    property string currentView: contextManager.currentSubContext

    Component.onCompleted:
    {
        switch (contextManager.currentSubContext)
        {
            case "UNIGRID":
                currentViewQML = "qrc:/UniverseGridView.qml"
            break
            case "DMX":
                currentViewQML = "qrc:/DMXView.qml"
            break
            case "2D":
                currentViewQML = "qrc:/2DView.qml"
            break
            case "3D":
                currentViewQML = "qrc:/3DView.qml"
            break
        }

        contextManager.updateFixturesCapabilities()
    }

    function enableContext(ctx, setChecked)
    {
        var item = null
        if (ctx === "UNIGRID")
            item = uniView
        else if (ctx === "DMX")
            item = dmxView
        else if (ctx === "2D")
            item = twodView
        else if (ctx === "3D")
            item = threedView

        if (item)
        {
            item.visible = true
            if (setChecked)
            {
                item.checked = true
                // The checked change drives loadContext(), which updates
                // both currentViewQML and currentSubContext consistently.
                return
            }
        }
        settingsButton.checked = false
    }

    function loadContext(checked, qmlres, ctx)
    {
        if (checked === false)
            return

        settingsButton.checked = false
        currentViewQML = qmlres
        contextManager.currentSubContext = ctx
    }

    LeftPanel
    {
        id: leftPanel
        x: 0
        z: 5
        height: parent.height - (bottomPanel.visible ? bottomPanel.height : 0)
    }

    RightPanel
    {
        id: rightPanel
        x: parent.width - width
        z: 5
        height: parent.height - (bottomPanel.visible ? bottomPanel.height : 0)
    }

    BottomPanel
    {
        id: bottomPanel
        objectName: "bottomPanelItem"
        y: parent.height - height
        z: 8
        visible: false
    }

    Rectangle
    {
        id: centerView
        width: parent.width - leftPanel.width - rightPanel.width
        x: leftPanel.width
        height: parent.height - (bottomPanel.visible ? bottomPanel.height : 0)
        color: "transparent"

        Rectangle
        {
            id: viewToolbar
            width: parent.width
            height: UISettings.iconSizeMedium
            z: 10
            gradient: Gradient
            {
                id: ffMenuGradient
                GradientStop { position: 0; color: UISettings.toolbarStartSub }
                GradientStop { position: 1; color: UISettings.toolbarEnd }
            }

            RowLayout
            {
                id: rowLayout1
                anchors.fill: parent
                spacing: 5
                ButtonGroup { id: ffMenuBarGroup }

                MenuBarEntry
                {
                    id: uniView
                    imgSource: "uniview.svg"
                    entryText: qsTr("Universe View")
                    checked: contextManager.currentSubContext === "UNIGRID"
                    checkedColor: UISettings.toolbarSelectionSub
                    bgGradient: ffMenuGradient
                    ButtonGroup.group: ffMenuBarGroup

                    onCheckedChanged: loadContext(checked, "qrc:/UniverseGridView.qml", "UNIGRID")
                    onRightClicked:
                    {
                        if (checked)
                            dmxView.checked = true
                        uniView.visible = false
                        contextManager.detachContext("UNIGRID")
                    }
                }
                MenuBarEntry
                {
                    id: dmxView
                    visible: !ViewDMX.detached
                    imgSource: "dmxview.svg"
                    entryText: qsTr("DMX View")
                    checked: contextManager.currentSubContext === "DMX"
                    checkedColor: UISettings.toolbarSelectionSub
                    bgGradient: ffMenuGradient
                    ButtonGroup.group: ffMenuBarGroup

                    onCheckedChanged: loadContext(checked, "qrc:/DMXView.qml", "DMX")
                    onRightClicked:
                    {
                        if (checked)
                            uniView.checked = true

                        contextManager.detachContext("DMX")
                    }
                }
                MenuBarEntry
                {
                    id: twodView
                    visible: !View2D.detached
                    imgSource: "2dview.svg"
                    entryText: qsTr("2D View")
                    checked: contextManager.currentSubContext === "2D"
                    checkedColor: UISettings.toolbarSelectionSub
                    bgGradient: ffMenuGradient
                    ButtonGroup.group: ffMenuBarGroup

                    onCheckedChanged: loadContext(checked, "qrc:/2DView.qml", "2D")
                    onRightClicked:
                    {
                        if (checked)
                            dmxView.checked = true

                        contextManager.detachContext("2D")
                    }
                }
                MenuBarEntry
                {
                    id: threedView
                    visible: !View3D.detached && Qt.platform.os !== "android" && Qt.platform.os !== "ios"
                    imgSource: "3dview.svg"
                    entryText: qsTr("3D View")
                    checked: contextManager.currentSubContext === "3D"
                    checkedColor: UISettings.toolbarSelectionSub
                    bgGradient: ffMenuGradient
                    ButtonGroup.group: ffMenuBarGroup

                    onCheckedChanged:
                    {
                        if (checked)
                        {
                            if (qlcplus.is3DSupported)
                                loadContext(checked, "qrc:/3DView.qml", "3D")
                            else
                                loadContext(checked, "qrc:/3DViewUnsupported.qml", "3D")
                        }
                    }
                    onRightClicked:
                    {
                        if (checked)
                            twodView.checked = true

                        contextManager.detachContext("3D")
                    }
                }

                CustomComboBox
                {
                    id: viewUniverseCombo
                    implicitWidth: UISettings.bigItemHeight * 2
                    height: viewToolbar.height - 4
                    anchors.margins: 1
                    model: ioManager.universesListModel
                    currValue: contextManager.universeFilter

                    onValueChanged:
                        function(value)
                        {
                            contextManager.universeFilter = value
                            fixtureManager.universeFilter = value
                        }
                }

                Rectangle { Layout.fillWidth: true; color: "transparent" }

                ZoomItem
                {
                    width: UISettings.iconSizeMedium * 2
                    implicitHeight: viewToolbar.height - 2
                    fontColor: UISettings.bgStrong
                    onZoomOutClicked: previewLoader.item.setZoom(-0.5)
                    onZoomInClicked: previewLoader.item.setZoom(0.5)
                }

                IconButton
                {
                    visible: previewLoader.item !== null && typeof previewLoader.item.fitToView === "function"
                    implicitHeight: viewToolbar.height - 2
                    tooltip: qsTr("Fit to view")
                    faColor: "white"
                    faSource: FontAwesome.fa_expand
                    onClicked: previewLoader.item.fitToView()
                }

                IconButton
                {
                    id: settingsButton
                    implicitHeight: viewToolbar.height - 2
                    checkable: true
                    tooltip: qsTr("Show/hide the view settings")
                    faColor: "white"
                    faSource: FontAwesome.fa_bars
                    onToggled: previewLoader.item.showSettings(checked)
                }
            }
        }

        Loader
        {
            id: previewLoader
            z: 0
            anchors.top: viewToolbar.bottom
            width: centerView.width
            height: parent.height - viewToolbar.height
            source: currentViewQML

            onLoaded:
            {
                settingsButton.visible = item.hasSettings()
            }
        }
    }
}
