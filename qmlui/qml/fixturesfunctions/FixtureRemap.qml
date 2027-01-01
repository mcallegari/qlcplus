/*
  Q Light Controller Plus
  FixtureRemap.qml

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
    id: remapRoot
    anchors.fill: parent
    color: UISettings.bgMedium

    // Required by FixtureDrag.js so endDrag() can route drops here
    property string contextName: "REMAP"

    CustomPopupDialog
    {
        id: cloneErrorPopup
        standardButtons: Dialog.Ok
        title: qsTr("Error")
        message: qsTr("Cannot clone one or more fixtures: the target address range is already in use.\nRemove or move the conflicting fixtures first.")
        onAccepted: close()
    }

    /** The lines between the two trees. See FixtureRemapManager::connectionLines */
    property var connectionLines: []

    // -------------------------------------------------------------------------
    // Helpers
    // -------------------------------------------------------------------------

    function hasSettings()
    {
        return false
    }

    function colorFromIcon(icon)
    {
        if (icon.indexOf("intensity") >= 0) return "#e8e04a"
        if (icon.indexOf("pan")       >= 0 ||
            icon.indexOf("tilt")      >= 0) return "#4ac8e8"
        if (icon.indexOf("color")     >= 0) return "#e84ac8"
        if (icon.indexOf("gobo")      >= 0) return "#c8e84a"
        if (icon.indexOf("shutter")   >= 0) return "#e8a84a"
        if (icon.indexOf("speed")     >= 0) return "#a84ae8"
        return "#aaaaaa"
    }

    function disconnectChannel(fixtureID, chIdx)
    {
        // Find and remove the connection that targets this channel
        var conns = fixtureRemapManager.connections
        for (var i = 0; i < conns.length; i++)
        {
            if (conns[i].tgtFxId === fixtureID && conns[i].tgtCh === chIdx)
            {
                fixtureRemapManager.removeConnection(i)
                break
            }
        }
    }

    function updateLines()
    {
        connectionLines = fixtureRemapManager.connectionLines()
        bezierCanvas.requestPaint()
    }

    // -------------------------------------------------------------------------
    // Top toolbar
    // -------------------------------------------------------------------------
    Rectangle
    {
        id: toolbar
        width: parent.width
        height: UISettings.iconSizeMedium
        z: 2
        gradient: Gradient
        {
            GradientStop { position: 0; color: UISettings.toolbarStartSub }
            GradientStop { position: 1; color: UISettings.toolbarEnd }
        }

        RowLayout
        {
            anchors.fill: parent
            spacing: 4

            RobotoText
            {
                Layout.leftMargin: 6
                label: qsTr("Fixture Remap")
                implicitHeight: toolbar.height
                fontSize: UISettings.textSizeDefault
                fontBold: true
                labelColor: UISettings.fgMain
            }

            Item { Layout.fillWidth: true }

            // replacement of the Ctrl key on touch screens
            IconButton
            {
                height: toolbar.height - 4
                width: height
                visible: mainView.isAndroid || srcTree.touchMode || checked
                bgColor: UISettings.bgMedium
                faColor: checked ? "white" : "gray"
                faSource: FontAwesome.fa_list_check
                checkable: true
                tooltip: qsTr("Select multiple items")
                onToggled: srcTree.multiSelection = checked
            }

            // Clone the selected source fixture into the target list and auto-connect
            IconButton
            {
                enabled: fixtureRemapManager.hasPendingSource
                height: toolbar.height - 4
                width: height * 3
                faSource: FontAwesome.fa_clone
                faColor: enabled ? "cyan" : UISettings.fgMedium
                tooltip: qsTr("Clone the selected source fixtures and auto-connect their channels")
                onClicked:
                {
                    if (!fixtureRemapManager.cloneAndAutoRemap(fixtureRemapManager.selectedSourceFixtures))
                        cloneErrorPopup.open()
                }
            }

            IconButton
            {
                Layout.rightMargin: 8
                height: toolbar.height - 4
                width: height * 3
                faSource: FontAwesome.fa_check
                faColor: "limegreen"
                tooltip: qsTr("Apply remap and save project")
                onClicked: fixtureRemapManager.applyRemap()
            }

            IconButton
            {
                Layout.rightMargin: 4
                height: toolbar.height - 4
                width: height * 2.5
                faSource: FontAwesome.fa_xmark
                faColor: UISettings.fgMain
                tooltip: qsTr("Cancel — discard and go back")
                onClicked:
                {
                    fixtureRemapManager.reset()
                    fixtureAndFunctions.currentViewQML = previousView
                }
            }
        }
    }

    // -------------------------------------------------------------------------
    // Main three-column layout
    // -------------------------------------------------------------------------
    RowLayout
    {
        anchors.top: toolbar.bottom
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        spacing: 0

        // ---- Left: source fixtures ----
        Rectangle
        {
            id: srcPanel
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: UISettings.bgStrong

            Rectangle
            {
                id: srcHeader
                width: parent.width
                height: UISettings.listItemHeight
                color: UISettings.sectionHeader

                RobotoText
                {
                    anchors.centerIn: parent
                    label: qsTr("Source — current project fixtures")
                    fontSize: UISettings.textSizeDefault
                    fontBold: true
                }
            }

            CustomTreeView
            {
                id: srcTree
                anchors.top: srcHeader.bottom
                anchors.bottom: parent.bottom
                anchors.left: parent.left
                anchors.right: parent.right
                leftScrollBar: true
                iconBackground: true

                model: fixtureRemapManager.sourceTreeModel
                trailingDelegate: FixtureTreeExtras { }

                onScrollPosChanged: bezierCanvas.requestPaint()
            }
        }

        // ---- Centre: bezier canvas ----
        Canvas
        {
            id: bezierCanvas
            Layout.preferredWidth: UISettings.bigItemHeight
            Layout.fillHeight: true
            //renderStrategy: Canvas.Threaded

            Connections
            {
                target: fixtureRemapManager
                function onConnectionsChanged()     { Qt.callLater(updateLines) }
                function onRemapApplied()           { fixtureAndFunctions.currentViewQML = previousView }
            }

            component RowsConnections: Connections
            {
                function onModelReset()     { Qt.callLater(updateLines) }
                function onRowsInserted()   { Qt.callLater(updateLines) }
                function onRowsRemoved()    { Qt.callLater(updateLines) }
            }

            RowsConnections { target: srcTree.model }
            RowsConnections { target: tgtTree.model }

            onPaint:
            {
                var ctx = getContext("2d")
                ctx.clearRect(0, 0, width, height)
                ctx.lineWidth = 1.5

                for (var i = 0; i < connectionLines.length; i++)
                {
                    var line = connectionLines[i]
                    var sy = srcTree.y + (line.source + 0.5) * srcTree.rowHeight - srcTree.scrollPos
                    var ty = tgtTree.y + (line.target + 0.5) * tgtTree.rowHeight - tgtTree.scrollPos

                    if ((sy < 0 || sy > height) && (ty < 0 || ty > height))
                        continue

                    ctx.beginPath()
                    ctx.strokeStyle = colorFromIcon(line.icon)
                    ctx.moveTo(0, sy)
                    ctx.bezierCurveTo(width * 0.4, sy,
                                      width * 0.6, ty,
                                      width, ty)
                    ctx.stroke()
                }
            }
        }

        // ---- Right: target fixtures ----
        Rectangle
        {
            id: tgtPanel
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: UISettings.bgStrong

            Rectangle
            {
                id: tgtHeader
                width: parent.width
                height: UISettings.listItemHeight
                color: UISettings.sectionHeader

                RobotoText
                {
                    anchors.centerIn: parent
                    label: qsTr("Target — drop new fixtures here")
                    fontSize: UISettings.textSizeDefault
                    fontBold: true
                }
            }

            CustomTreeView
            {
                id: tgtTree
                anchors.top: tgtHeader.bottom
                anchors.bottom: parent.bottom
                anchors.left: parent.left
                anchors.right: parent.right
                iconBackground: true

                model: fixtureRemapManager.targetTreeModel
                onScrollPosChanged: bezierCanvas.requestPaint()

                // Connect the items selected in the source tree. Fixtures get connected
                // to the clicked one and to those following it, channels likewise
                onItemClicked: (node) =>
                {
                    var fixtureID = fixtureManager.fixtureIDfromItemID(node.nodeID)

                    if (node.type === App.FixtureDragItem)
                        fixtureRemapManager.connectFixtureToFixture(fixtureID)
                    else if (node.type === App.ChannelDragItem)
                        fixtureRemapManager.connectToTarget(fixtureID, node.nodeData.chIdx)
                }

                trailingDelegate:
                    Row
                    {
                        id: targetExtras
                        height: UISettings.listItemHeight

                        readonly property int fixtureID: parent ? fixtureManager.fixtureIDfromItemID(parent.nodeID) : -1
                        readonly property var nodeData: parent && parent.nodeData ? parent.nodeData : ({})
                        readonly property bool isFixture: parent ? parent.nodeType === App.FixtureDragItem : false

                        RobotoText
                        {
                            visible: label !== ""
                            height: parent.height
                            rightMargin: 4
                            label: targetExtras.nodeData.address || ""
                        }

                        IconButton
                        {
                            visible: targetExtras.nodeData.connected === true
                            width: height
                            height: parent.height - 2
                            faSource: FontAwesome.fa_link_slash
                            faColor: "yellow"
                            tooltip: targetExtras.isFixture ? qsTr("Remove all connections for this fixture")
                                                            : qsTr("Remove connection for this channel")
                            onClicked:
                            {
                                if (targetExtras.isFixture)
                                    fixtureRemapManager.removeConnectionsForFixture(targetExtras.fixtureID)
                                else
                                    disconnectChannel(targetExtras.fixtureID, targetExtras.nodeData.chIdx)
                            }
                        }

                        IconButton
                        {
                            visible: targetExtras.isFixture
                            width: height
                            height: parent.height - 2
                            faSource: FontAwesome.fa_trash_can
                            faColor: "darkred"
                            tooltip: qsTr("Remove this target fixture")
                            onClicked: fixtureRemapManager.removeTargetFixture(targetExtras.fixtureID)
                        }
                    }

                // Drop hint when list is empty
                Rectangle
                {
                    visible: tgtTree.count === 0
                    anchors.fill: parent
                    color: "transparent"
                    border.color: tgtDropArea.containsDrag
                                  ? UISettings.activeDropArea : UISettings.borderColorDark
                    border.width: 2
                    radius: 4

                    Column
                    {
                        anchors.centerIn: parent
                        spacing: 8

                        Text
                        {
                            anchors.horizontalCenter: parent.horizontalCenter
                            color: UISettings.fgMedium
                            font.family: UISettings.fontAwesomeFontName
                            font.pixelSize: 48
                            text: FontAwesome.fa_circle_arrow_down
                        }

                        RobotoText
                        {
                            anchors.horizontalCenter: parent.horizontalCenter
                            label: qsTr("Drag fixtures from the browser\ninto this area")
                            //wrapText: true
                            textHAlign: Text.AlignHCenter
                            labelColor: UISettings.fgMedium
                            fontSize: UISettings.textSizeDefault
                        }
                    }
                }
            }

            DropArea
            {
                id: tgtDropArea
                anchors.fill: parent
                keys: [ "fixture" ]

                onDropped: (drag) =>
                {
                    if (drag.source && drag.source.hasOwnProperty("itemsList"))
                    {
                        for (var i = 0; i < drag.source.itemsList.length; i++)
                        {
                            var item = drag.source.itemsList[i]
                            if (item.itemType === App.FixtureDragItem)
                            {
                                var fxi = item.cRef
                                if (fxi)
                                    fixtureRemapManager.addTargetFixture(
                                        fxi.fixtureDef ? fxi.fixtureDef.manufacturer : "",
                                        fxi.fixtureDef ? fxi.fixtureDef.model : "",
                                        fxi.fixtureMode ? fxi.fixtureMode.name : "",
                                        fxi.name, fxi.universe, fxi.address, 1, 0)
                            }
                        }
                    }
                }
            }
        }
    }

    Component.onCompleted: updateLines()
}
