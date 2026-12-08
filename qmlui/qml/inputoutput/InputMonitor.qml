/*
  Q Light Controller Plus
  InputMonitor.qml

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

import "."

Rectangle
{
    id: monitorRoot
    color: UISettings.bgStrong
    border.width: 1
    border.color: UISettings.borderColorDark

    property var values: []

    property real defaultWidth
    property real minimumWidth: UISettings.bigItemHeight * 2
    property real maximumWidth
    // the width set with the resize handle, -1 means default
    property real userWidth: -1

    width: userWidth < 0 ? defaultWidth : Math.max(minimumWidth, Math.min(userWidth, maximumWidth))

    signal closeRequest()


    // the input values are buffered by the C++ side and polled here
    Timer
    {
        interval: 50
        repeat: true
        running: monitorRoot.visible
        triggeredOnStart: true
        onTriggered: monitorRoot.values = ioManager.inputMonitorValues()
    }

    // horizontal resize handle
    Rectangle
    {
        id: resizeHandle
        z: 2
        width: screenPixelDensity * UISettings.scalingFactor * 0.9
        height: parent.height
        color: handleMouse.containsMouse || handleMouse.pressed ? UISettings.highlight : UISettings.bgLighter

        MouseArea
        {
            id: handleMouse
            anchors.fill: parent
            anchors.margins: -3
            hoverEnabled: true
            preventStealing: true
            cursorShape: Qt.SizeHorCursor

            property real pressX: 0

            onPressed: (mouse) => pressX = mouse.x
            onPositionChanged: (mouse) =>
            {
                if (!pressed)
                    return

                // the handle follows the left edge, so the delta is always from the press point
                monitorRoot.userWidth = Math.max(monitorRoot.minimumWidth,
                                                 Math.min(monitorRoot.maximumWidth,
                                                          monitorRoot.width - (mouse.x - pressX)))
            }
        }
    }

    RowLayout
    {
        id: topBar
        x: resizeHandle.width + 5
        width: parent.width - x - 5
        height: UISettings.iconSizeMedium

        RobotoText
        {
            Layout.fillWidth: true
            height: parent.height
            textVAlign: Text.AlignVCenter
            label: qsTr("Input monitor") + " - " + ioManager.universeName(ioManager.selectedIndex)
            fontBold: true
        }

        IconButton
        {
            width: UISettings.iconSizeMedium
            height: width
            faSource: FontAwesome.fa_xmark
            faColor: UISettings.fgMain
            tooltip: qsTr("Close the input monitor")
            onClicked: monitorRoot.closeRequest()
        }
    }

    Flickable
    {
        id: gridFlickable
        x: resizeHandle.width + 5
        y: topBar.height + 5
        width: parent.width - x - 5
        height: parent.height - y - 5
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        contentHeight: chGrid.height

        Grid
        {
            id: chGrid
            width: gridFlickable.width - (gridScrollBar.visible ? gridScrollBar.width : 0)

            property real minCellSize: UISettings.iconSizeMedium * 0.8
            // try to fit all the channels in the visible area, using a multiple of 8 columns
            property int fitColumns: Math.ceil(Math.sqrt(512 * width / Math.max(1, gridFlickable.height)))
            property int maxColumns: Math.max(1, Math.floor(width / minCellSize))
            property int cols: Math.min(fitColumns >= 8 ? fitColumns - (fitColumns % 8) : fitColumns, maxColumns)
            property real cellWidth: width / cols
            // floor to avoid a rounding overflow showing the scrollbar when everything fits
            property real cellHeight: Math.max(minCellSize * 0.8, Math.floor(gridFlickable.height / Math.ceil(512 / cols)))

            columns: cols

            Repeater
            {
                model: 512

                delegate:
                    Rectangle
                    {
                        property int value: monitorRoot.values.length > index ? monitorRoot.values[index] : 0

                        width: chGrid.cellWidth
                        height: chGrid.cellHeight
                        color: UISettings.bgMedium
                        border.width: 1
                        border.color: UISettings.borderColorDark

                        // value level
                        Rectangle
                        {
                            x: 1
                            y: parent.height - 1 - height
                            width: parent.width - 2
                            height: (parent.height - 2) * parent.value / 255
                            color: UISettings.highlight
                        }

                        // channel number
                        Text
                        {
                            x: 2
                            y: 1
                            font.family: UISettings.robotoFontName
                            font.pixelSize: Math.min(UISettings.textSizeDefault * 0.6, parent.height * 0.3)
                            color: UISettings.fgLight
                            text: index + 1
                        }

                        // channel value
                        Text
                        {
                            anchors.centerIn: parent
                            anchors.verticalCenterOffset: parent.height * 0.1
                            font.family: UISettings.robotoFontName
                            font.pixelSize: Math.min(UISettings.textSizeDefault, parent.height * 0.45)
                            font.bold: true
                            color: UISettings.fgMain
                            text: parent.value
                        }
                    }
            }
        }

        ScrollBar.vertical: CustomScrollBar { id: gridScrollBar }
    }
}
