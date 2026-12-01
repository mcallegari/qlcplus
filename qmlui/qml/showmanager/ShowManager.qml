/*
  Q Light Controller Plus
  ShowManager.qml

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

import "TimeUtils.js" as TimeUtils
import "."

Rectangle
{
    id: showMgrContainer
    anchors.fill: parent
    color: "transparent"

    property string contextName: "SHOWMGR"

    property int trackHeight: UISettings.mediumItemHeight
    property int trackWidth: UISettings.bigItemHeight * 1.6

    property real timeScale: showManager.timeScale
    property real tickSize: showManager.tickSize
    // the tempo markers lane is shown below the ruler of a BPM based Show
    property int tempoLaneHeight: showManager.timeDivision !== Show.Time ? UISettings.iconSizeMedium * 0.6 : 0
    property int headerHeight: UISettings.iconSizeMedium + tempoLaneHeight
    property real xViewOffset: 0
    property real vScrollBarWidth: showContents.ScrollBar.vertical && showContents.ScrollBar.vertical.visible ?
                                   showContents.ScrollBar.vertical.width : 0

    property int showID: showManager.currentShowID
    property int selectedTrackIndex: -1
    // position ("beats as ms") of the selected tempo marker, -1 = none
    property int selectedTempoMarker: -1

    onShowIDChanged: renderAndCenter()
    Component.onCompleted: renderAndCenter()

    Connections
    {
        target: showManager
        // page the timeline forward while the cursor line nears the right
        // edge of the currently visible area, so playback stays in view
        function onCurrentTimeChanged()
        {
            if (showManager.isPlaying)
                followCursor()
        }
    }

    function centerView()
    {
        var xPos = TimeUtils.timeToSize(showManager.currentTime, timeScale, tickSize) - (timelineHeader.width / 2)
        if (xPos >= 0)
            xViewOffset = xPos
    }

    function cursorPixelX()
    {
        if (showManager.timeDivision === Show.Time)
            return TimeUtils.timeToSize(showManager.currentTime, timeScale, tickSize)
        else
            return TimeUtils.beatsToSize(showManager.timeToBeats(showManager.currentTime), tickSize, showManager.beatsDivision)
    }

    // ms of the given position on a BPM ruler, following the tempo markers
    function beatPosToMs(x)
    {
        return showManager.beatsToTime(Math.round(TimeUtils.sizeToBeats(x, tickSize, showManager.beatsDivision)))
    }

    // index of the tempo marker at the given beat position, -1 if none
    function tempoMarkerIndex(position)
    {
        var markers = showManager.tempoMarkers
        for (var i = 0; i < markers.length; i++)
        {
            if (markers[i].position === position)
                return i
        }
        return -1
    }

    function deleteTempoMarker(position)
    {
        var index = tempoMarkerIndex(position)
        if (index < 0)
            return

        var markers = showManager.tempoMarkers
        markers.splice(index, 1)
        showManager.tempoMarkers = markers
    }

    // jumps xViewOffset forward by a page when the cursor gets within a
    // small margin of the visible area's right edge. Left untouched
    // otherwise, so manual scrolling/flicking during playback isn't fought
    function followCursor()
    {
        var pageWidth = timelineHeader.width
        if (pageWidth <= 0)
            return

        var cursorX = cursorPixelX()
        var margin = pageWidth * 0.01
        var rightEdge = xViewOffset + pageWidth

        if (cursorX < rightEdge - margin)
            return

        var maxOffset = Math.max(0, timelineHeader.contentWidth - pageWidth)
        xViewOffset = Math.min(maxOffset, Math.max(0, cursorX - margin))
    }

    function renderAndCenter()
    {
        //console.log("Show Manager tick size: " + tickSize + "pixel")
        showManager.renderView(itemsArea.contentItem)
        centerView()
    }

    Rectangle
    {
        id: topBar
        width: showMgrContainer.width - rightPanel.width
        height: UISettings.iconSizeDefault
        z: 5
        gradient: Gradient
        {
            GradientStop { position: 0; color: UISettings.toolbarStartSub }
            GradientStop { position: 1; color: UISettings.toolbarEnd }
        }

        RowLayout
        {
            id: topBarRowLayout
            anchors.fill: parent
            y: 1

            spacing: 4

            RobotoText { label: qsTr("Name") }

            CustomTextEdit
            {
                width: showMgrContainer.width / 5
                height: parent.height - 10
                text: showManager.showName
                enabled: showManager.isEditing

                onTextEdited: showManager.showName = text
            }

            IconButton
            {
                id: colPickButton
                z: 2
                width: parent.height - 6
                height: width
                imgSource: "qrc:/color.svg"
                checkable: true
                enabled: showManager.isEditing
                tooltip: qsTr("Show items color")
                onCheckedChanged: colTool.visible = !colTool.visible

                ColorTool
                {
                    id: colTool
                    parent: mainView
                    x: colPickButton.x
                    y: UISettings.bigItemHeight //colPickButton.y + colPickButton.height
                    z: 15
                    visible: false

                    onToolColorChanged:
                        function(r, g, b, w, a, uv)
                        {
                            showManager.itemsColor = Qt.rgba(r, g, b, 1.0)
                        }
                    onClose: colPickButton.toggle()
                }
            }

            IconButton
            {
                id: lockItem
                z: 2
                width: parent.height - 6
                height: width
                imgSource: "qrc:/lock.svg"
                counter: showManager.selectedItemsCount

                function checkLockStatus()
                {
                    if (showManager.selectedItemsLocked())
                    {
                        imgSource = "qrc:/unlock.svg"
                        tooltip = qsTr("Unlock the selected items")
                    }
                    else
                    {
                        imgSource = "qrc:/lock.svg"
                        tooltip = qsTr("Lock the selected items")
                    }
                }

                onCounterChanged:
                {
                    checkLockStatus()
                }

                onClicked:
                {
                    var lock = showManager.selectedItemsLocked()
                    if (lock === true)
                        showManager.setSelectedItemsLock(false)
                    else
                        showManager.setSelectedItemsLock(true)
                    checkLockStatus()
                }
            }

            IconButton
            {
                id: gridButton
                z: 2
                width: parent.height - 6
                height: width
                imgSource: "qrc:/grid.svg"
                tooltip: qsTr("Snap to grid")
                checkable: true
                checked: showManager.gridEnabled
                onToggled: showManager.gridEnabled = checked
            }

            IconButton
            {
                id: stretchBtn
                width: parent.height - 6
                height: width
                faSource: FontAwesome.fa_arrows_left_right_to_line
                faColor: "lightyellow"
                tooltip: qsTr("Stretch the original function")
                checkable: true
                checked: showManager.stretchFunctions
                onToggled: showManager.stretchFunctions = checked
            }

            IconButton
            {
                id: removeItem
                z: 2
                width: parent.height - 6
                height: width
                faSource: FontAwesome.fa_minus
                faColor: "crimson"
                tooltip: qsTr("Remove the selected items")
                counter: showManager.selectedItemsCount
                onClicked:
                {
                    var selNames = showManager.selectedItemNames()
                    //console.log(selNames)
                    deleteItemsPopup.message = qsTr("Are you sure you want to remove the following items?\n" +
                                                    "(Note that the original functions will not be deleted)") + "\n" + selNames
                    deleteItemsPopup.open()
                }

                CustomPopupDialog
                {
                    id: deleteItemsPopup
                    title: qsTr("Delete show items")
                    onAccepted: showManager.deleteShowItems(showManager.selectedItemRefs())
                }
            }

            IconButton
            {
                id: copyBtn
                width: parent.height - 6
                height: width
                faSource: FontAwesome.fa_copy
                faColor: UISettings.fgMain
                tooltip: qsTr("Copy the selected items in the clipboard")
                counter: showManager.selectedItemsCount
                onClicked: showManager.copyToClipboard()
            }

            IconButton
            {
                id: pasteBtn
                width: parent.height - 6
                height: width
                faSource: FontAwesome.fa_paste
                faColor: UISettings.fgMain
                tooltip: qsTr("Paste items in the clipboard at cursor position")
                counter: showManager.clipboardItemsCount
                onClicked:
                {
                    if (showManager.pasteFromClipboard() === false)
                        pasteErrorPopup.open()
                }

                CustomPopupDialog
                {
                    id: pasteErrorPopup
                    title: qsTr("Paste error")
                    standardButtons: Dialog.Ok
                    message: qsTr("It is not possible to paste the items on the selected track at the current cursor position")
                }
            }

            // filler
            Rectangle
            {
                Layout.fillWidth: true
            }

            // the Show follows the timecode of the selected plugin
            RobotoText
            {
                label: qsTr("Timecode")
            }
            CustomComboBox
            {
                id: timeCodeCombo

                property var sources: ioManager.timeCodeSources()

                model:
                {
                    var list = [ { mLabel: qsTr("Off"), mValue: 0 } ]
                    for (var i = 0; i < sources.length; i++)
                        list.push({ mLabel: sources[i], mValue: i + 1 })
                    return list
                }
                currValue: sources.indexOf(ioManager.timeCodeSource) + 1
                onValueChanged: (value) => ioManager.timeCodeSource = value > 0 ? sources[value - 1] : ""
            }

            RobotoText
            {
                id: timeBox
                radius: height / 5
                border.color: UISettings.fgMedium
                border.width: 1
                leftMargin: UISettings.textSizeDefault
                rightMargin: UISettings.textSizeDefault
                property int currentTime: showManager.currentTime

                label: "00:00:00.00"

                onCurrentTimeChanged:
                {
                    label = TimeUtils.msToStringWithPrecision(currentTime, showManager.isPlaying ? 1 : 2)
                }
            }

            IconButton
            {
                id: playbackBtn
                width: parent.height - 6
                height: width
                faSource: (showManager.isPlaying && !showManager.isPaused) ? FontAwesome.fa_pause : FontAwesome.fa_play
                faColor: UISettings.fgMain
                bgColor: showManager.isPaused ? "green" :
                         (showManager.isPlaying ? "darkorange" : UISettings.bgLight)
                tooltip: (showManager.isPlaying && !showManager.isPaused) ? qsTr("Pause") : qsTr("Play or resume")
                checkable: false
                enabled: showManager.isEditing
                onClicked: showManager.playShow()
            }
            IconButton
            {
                id: stopBtn
                width: parent.height - 6
                height: width
                faSource: FontAwesome.fa_stop
                faColor: UISettings.fgMain
                bgColor: showManager.isPlaying ? "red" : UISettings.bgLight
                tooltip: qsTr("Stop or rewind")
                checkable: false
                enabled: showManager.isEditing
                onClicked: showManager.stopShow()
            }

            // filler
            Rectangle
            {
                Layout.fillWidth: true
            }

            RobotoText
            {
                label: qsTr("Markers")
            }

            CustomComboBox
            {
                id: timeDivisionCombo
                model: [
                    { mLabel: qsTr("Time"), mValue: Show.Time },
                    { mLabel: qsTr("BPM 4/4"), mValue: Show.BPM_4_4 },
                    { mLabel: qsTr("BPM 3/4"), mValue: Show.BPM_3_4 },
                    { mLabel: qsTr("BPM 2/4"), mValue: Show.BPM_2_4 }
                ]
                enabled: showManager.isEditing
                currValue: showManager.timeDivision
                onValueChanged:
                {
                    if (currValue !== Show.Time &&
                            showManager.timeDivision === Show.Time &&
                            showManager.hasBeatBasedItems())
                    {
                        beatAlignWarningPopup.pendingDivision = currValue
                        beatAlignWarningPopup.open()
                    }
                    else
                    {
                        showManager.timeDivision = currValue
                    }
                }

                CustomPopupDialog
                {
                    id: beatAlignWarningPopup
                    title: qsTr("Switch to BPM markers")
                    message: qsTr("Warning: all beat-based functions will be aligned to the nearest beat")
                    standardButtons: Dialog.Ok | Dialog.Cancel

                    property var pendingDivision: Show.Time

                    // the OK/Cancel buttons only emit clicked(role) (see
                    // CustomPopupDialog's footer), while accepted()/rejected()
                    // only fire when confirming with the Enter key, so both
                    // paths must be handled to cover mouse and keyboard
                    onClicked: (role) =>
                    {
                        if (role === Dialog.Ok)
                            showManager.timeDivision = pendingDivision
                        else
                            timeDivisionCombo.currValue = showManager.timeDivision
                        close()
                    }
                    onAccepted: showManager.timeDivision = pendingDivision
                    onRejected: timeDivisionCombo.currValue = showManager.timeDivision
                }
            }

            ZoomItem
            {
                id: zoomItem
                implicitWidth: UISettings.mediumItemHeight * 1.3
                implicitHeight: parent.height - 2
                fontColor: "#222"

                onZoomOutClicked:
                {
                    if (showManager.timeScale >= 1.0)
                        showManager.timeScale += 1.0
                    else
                        showManager.timeScale += 0.1
                    centerView()
                }

                onZoomInClicked:
                {
                    if (showManager.timeScale > 1.0)
                        showManager.timeScale -= 1.0
                    else
                        showManager.timeScale -= 0.1
                    centerView()
                }
            }
        }
    } // top bar

    RightPanel
    {
        id: rightPanel
        x: parent.width - width
        z: 5
        height: parent.height - (bottomPanel.visible ? bottomPanel.height : 0)
        inShowManager: true
    }

    BottomPanel
    {
        id: bottomPanel
        objectName: "bottomPanelItem"
        y: parent.height - height
        z: 8
        visible: false
    }

    // top left area to perform time scaling
    Rectangle
    {
        y: topBar.height
        z: 5
        width: trackWidth + verticalDivider.width
        height: showMgrContainer.headerHeight
        color: UISettings.bgStrong

        RowLayout
        {
            anchors.fill: parent

            IconButton
            {
                visible: selectedTrackIndex > 0 ? true : false
                height: parent.height - 2
                width: height
                faSource: FontAwesome.fa_angle_up
                faColor: UISettings.fgMain
                tooltip: qsTr("Move the selected track up")
                onClicked:
                {
                    showManager.moveTrack(selectedTrackIndex, -1)
                    selectedTrackIndex--
                    renderAndCenter()
                }
            }

            IconButton
            {
                visible: selectedTrackIndex < tracksBox.count - 1 ? true : false
                height: parent.height - 2
                width: height
                faSource: FontAwesome.fa_angle_down
                faColor: UISettings.fgMain
                tooltip: qsTr("Move the selected track down")
                onClicked:
                {
                    showManager.moveTrack(selectedTrackIndex, 1)
                    selectedTrackIndex++
                    renderAndCenter()
                }
            }

            // layout filler
            Rectangle
            {
                Layout.fillWidth: true
                color: "transparent"
            }

            // tempo markers: create at the cursor, edit or delete the selected one
            IconButton
            {
                visible: showManager.timeDivision !== Show.Time
                enabled: showManager.isEditing
                width: UISettings.iconSizeMedium
                height: width
                faSource: FontAwesome.fa_plus
                faColor: hdrItem.tempoMarkerColor
                tooltip: qsTr("Add a tempo marker at the cursor position")
                onClicked: tempoMarkerPopup.openNew(Math.round(showManager.timeToBeats(showManager.currentTime) / 1000) * 1000)
            }

            IconButton
            {
                property bool hasSelection: showManager.tempoMarkers.length > 0 && tempoMarkerIndex(selectedTempoMarker) >= 0

                visible: showManager.timeDivision !== Show.Time
                enabled: hasSelection
                width: UISettings.iconSizeMedium
                height: width
                bgColor: hasSelection ? UISettings.highlight : UISettings.bgLight
                faSource: FontAwesome.fa_pen
                faColor: UISettings.fgMain
                tooltip: qsTr("Edit the selected tempo marker")
                onClicked: tempoMarkerPopup.openMarker(tempoMarkerIndex(selectedTempoMarker))
            }

            IconButton
            {
                visible: showManager.timeDivision !== Show.Time
                enabled: showManager.tempoMarkers.length > 0 && tempoMarkerIndex(selectedTempoMarker) >= 0
                width: UISettings.iconSizeMedium
                height: width
                faSource: FontAwesome.fa_trash_can
                faColor: "crimson"
                tooltip: qsTr("Delete the selected tempo marker")
                onClicked:
                {
                    deleteTempoMarker(selectedTempoMarker)
                    selectedTempoMarker = -1
                }
            }

            Rectangle
            {
                width: verticalDivider.width
                height: parent.height
                color: UISettings.bgLight
            }
        }
    }

    CustomPopupDialog
    {
        id: tempoMarkerPopup
        title: markerIndex < 0 ? qsTr("New tempo marker") : qsTr("Tempo marker")

        // the marker being edited, or -1 to create one at newPosition
        property int markerIndex: -1
        property int newPosition: 0
        property color markerColor: markerColors[0]

        readonly property var markerColors: [
            "#FF8C00", "#E53935", "#D81B60", "#8E24AA", "#3949AB",
            "#1E88E5", "#00ACC1", "#43A047", "#C0CA33", "#FFFFFF"
        ]

        // create a marker at the given beat position, or edit the one already there
        function openNew(position)
        {
            var index = tempoMarkerIndex(position)
            if (index >= 0)
            {
                openMarker(index)
                return
            }

            markerIndex = -1
            newPosition = position
            markerNameEdit.text = ""
            markerBpmSpin.value = ioManager.bpmNumber > 0 ? ioManager.bpmNumber : 120
            markerColor = markerColors[0]
            open()
        }

        function openMarker(index)
        {
            var marker = showManager.tempoMarkers[index]
            markerIndex = index
            markerNameEdit.text = marker.name
            markerBpmSpin.value = marker.bpm
            markerColor = marker.color && marker.color.valid ? marker.color : markerColors[0]
            open()
        }

        function apply()
        {
            var markers = showManager.tempoMarkers

            if (markerIndex < 0)
            {
                markers.push({ "position": newPosition, "bpm": markerBpmSpin.value,
                               "name": markerNameEdit.text, "color": markerColor.toString() })
            }
            else
            {
                if (markerIndex >= markers.length)
                    return
                markers[markerIndex].bpm = markerBpmSpin.value
                markers[markerIndex].name = markerNameEdit.text
                markers[markerIndex].color = markerColor.toString()
            }

            showManager.tempoMarkers = markers
        }

        // see beatAlignWarningPopup about clicked() and accepted()
        onClicked: (role) =>
        {
            if (role === Dialog.Ok)
                apply()
            close()
        }
        onAccepted: apply()

        contentItem:
            GridLayout
            {
                columns: 2
                columnSpacing: 5
                rowSpacing: 4

                RobotoText
                {
                    height: UISettings.listItemHeight
                    label: qsTr("Name")
                }
                CustomTextEdit
                {
                    id: markerNameEdit
                    Layout.fillWidth: true
                    onAccepted: tempoMarkerPopup.accept()
                }

                RobotoText
                {
                    height: UISettings.listItemHeight
                    label: qsTr("BPM")
                }
                CustomSpinBox
                {
                    id: markerBpmSpin
                    Layout.fillWidth: true
                    from: 1
                    to: 1000
                }

                RobotoText
                {
                    height: UISettings.listItemHeight
                    label: qsTr("Color")
                }
                Row
                {
                    spacing: 3

                    Repeater
                    {
                        model: tempoMarkerPopup.markerColors

                        delegate:
                            Rectangle
                            {
                                width: UISettings.listItemHeight
                                height: width
                                radius: 3
                                color: modelData
                                border.width: Qt.colorEqual(tempoMarkerPopup.markerColor, modelData) ? 3 : 1
                                // the selection border must be visible on the white swatch too
                                border.color: Qt.colorEqual(tempoMarkerPopup.markerColor, modelData) ?
                                                  (Qt.colorEqual(modelData, "white") ? UISettings.highlight : "white") : UISettings.bgStrong

                                MouseArea
                                {
                                    anchors.fill: parent
                                    onClicked: tempoMarkerPopup.markerColor = modelData
                                }
                            }
                    }
                }

                // delete, when editing an existing marker
                IconButton
                {
                    Layout.columnSpan: 2
                    Layout.alignment: Qt.AlignRight
                    visible: tempoMarkerPopup.markerIndex >= 0
                    width: UISettings.iconSizeMedium
                    height: width
                    faSource: FontAwesome.fa_trash_can
                    faColor: "crimson"
                    tooltip: qsTr("Delete this tempo marker")
                    onClicked:
                    {
                        deleteTempoMarker(showManager.tempoMarkers[tempoMarkerPopup.markerIndex].position)
                        selectedTempoMarker = -1
                        tempoMarkerPopup.close()
                    }
                }
            }
    }

    // the timeline header can be flicked horizontally but not vertically
    // so this is kept outside the main vertical flickable
    Flickable
    {
        id: timelineHeader
        x: trackWidth + verticalDivider.width
        y: topBar.height
        z: 4
        height: showMgrContainer.headerHeight
        // the right panel and the tracks column can together be wider than the
        // Show Manager itself (a narrow window, a different screen density or a
        // smaller UI scaling factor), which would make this width negative and
        // hand HeaderAndCursor a zero or negative visibleWidth to divide by
        // The vertical scrollbar of showContents, when displayed, covers the
        // right edge of the timeline, so it must not count as visible area
        width: Math.max(0, showMgrContainer.width - trackWidth - verticalDivider.width - rightPanel.width - vScrollBarWidth)

        boundsBehavior: Flickable.StopAtBounds
        flickableDirection: Flickable.HorizontalFlick

        contentWidth: hdrItem.width //> width ? hdrItem.width : width
        contentX: xViewOffset

        onContentXChanged: xViewOffset = contentX

        HeaderAndCursor
        {
            id: hdrItem
            z: 2
            height: parent.height
            visibleWidth: timelineHeader.width
            visibleX: xViewOffset
            headerHeight: showMgrContainer.headerHeight
            tempoLaneHeight: showMgrContainer.tempoLaneHeight
            selectedTempoMarker: showMgrContainer.selectedTempoMarker
            cursorHeight: showMgrContainer.height - topBar.height - (bottomPanel.visible ? bottomPanel.height : 0)
            duration: showManager.showDuration

            onClicked: (mouseX, mouseY) =>
            {
                if (timeDivision === Show.Time)
                    showManager.currentTime = TimeUtils.posToMs(mouseX, timeScale, tickSize)
                else
                    showManager.currentTime = beatPosToMs(mouseX)
                showManager.resetItemsSelection()
            }

            // a marker: select it and move the cursor on it
            onTempoMarkerClicked: (index) =>
            {
                // qualified: HeaderAndCursor has a property with the same name
                var position = showManager.tempoMarkers[index].position
                showMgrContainer.selectedTempoMarker = position
                showManager.currentTime = showManager.beatsToTime(position)
            }
            // an empty spot: deselect
            onTempoLaneClicked: showMgrContainer.selectedTempoMarker = -1
        }
    }

    // the main flickable area containing the tracks list and the Show items
    // this can be flicked only vertically
    Flickable
    {
        id: showContents
        y: topBar.height + headerHeight
        z: 3 // below timelineHeader
        width: parent.width - rightPanel.width
        height: showMgrContainer.height - topBar.height - headerHeight - (bottomPanel.visible ? bottomPanel.height : 0)
        clip: true

        boundsBehavior: Flickable.StopAtBounds
        flickableDirection: Flickable.VerticalFlick
        ScrollBar.vertical: CustomScrollBar { }

        contentHeight: totalTracksHeight > height ? totalTracksHeight : height
        //contentWidth: timelineHeader.contentWidth

        property real totalTracksHeight: (tracksBox.count + 2) * trackHeight

        Rectangle
        {
            width: trackWidth
            height: parent.height
            color: UISettings.bgMedium
            z: 2

            Column
            {
                width: trackWidth

                Repeater
                {
                    id: tracksBox
                    width: parent.width
                    model: showManager.tracks

                    delegate:
                        TrackDelegate
                        {
                            width: tracksBox.width
                            height: trackHeight
                            trackRef: modelData
                            isSelected: showMgrContainer.selectedTrackIndex === index ? true : false

                            onTrackSelected: showMgrContainer.selectedTrackIndex = index
                        }
                }
            }
        }

        // tracks/timeline vertical divider
        Rectangle
        {
            id: verticalDivider
            x: tracksBox.width
            z: 2
            width: 3
            height: parent.height
            color: UISettings.bgLight
        }

        // the Show items area. This can be flicked horizontally,
        // together with the timelineHeader flickable
        Flickable
        {
            id: itemsArea
            objectName: "showItemsArea"
            x: verticalDivider.x + verticalDivider.width
            z: 1
            width: showMgrContainer.width - trackWidth
            height: parent.height
            clip: true

            boundsBehavior: Flickable.StopAtBounds
            contentHeight: showContents.contentHeight
            contentWidth: timelineHeader.contentWidth
            contentX: xViewOffset
            ScrollBar.horizontal: horScrollBar

            onContentXChanged: xViewOffset = contentX

            // CTRL + mouse wheel zooms the timeline in/out,
            // keeping the time under the mouse pointer in place
            WheelHandler
            {
                acceptedModifiers: Qt.ControlModifier
                target: null
                onWheel: (event) =>
                {
                    var isTime = showManager.timeDivision === Show.Time
                    var mouseX = point.position.x
                    var viewX = mouseX - xViewOffset
                    var mouseTime = isTime ? TimeUtils.posToMs(mouseX, timeScale, tickSize)
                                           : beatPosToMs(mouseX)

                    if (event.angleDelta.y > 0)
                        zoomItem.zoomInClicked()
                    else if (event.angleDelta.y < 0)
                        zoomItem.zoomOutClicked()

                    var newX = isTime ? TimeUtils.timeToSize(mouseTime, timeScale, tickSize)
                                      : TimeUtils.beatsToSize(showManager.timeToBeats(mouseTime), tickSize, showManager.beatsDivision)
                    xViewOffset = Math.max(0, newX - viewX)
                }
            }

            MouseArea
            {
                anchors.fill: parent
                onClicked: (mouse) =>
                {
                    if (showManager.timeDivision === Show.Time)
                        showManager.currentTime = TimeUtils.posToMs(mouse.x, timeScale, tickSize)
                    else
                        showManager.currentTime = beatPosToMs(mouse.x)
                    showManager.resetItemsSelection()
                }
            }

            // track divider horizontal lines
            Repeater
            {
                model: tracksBox.count
                delegate:
                    Rectangle
                    {
                        height: 1
                        width: timelineHeader.contentWidth
                        y: (index * trackHeight) + trackHeight - 1
                        color: UISettings.bgLight
                    }
            }

            /** Vertical grid dividers, drawn with the same chunk strategy
              * and the same marker calculations of the timeline header:
              * the Canvas is 3 times the visible area and gets shifted
              * and repainted while flicking horizontally */
            Canvas
            {
                id: gridCanvas
                visible: showManager.gridEnabled
                z: 0
                x: -itemsArea.width
                y: 0
                width: itemsArea.width * 3
                height: itemsArea.contentHeight
                antialiasing: true
                contextType: "2d"

                property real tickSize: showManager.tickSize
                property int beatsDivision: showManager.beatsDivision

                function updatePosition()
                {
                    if (itemsArea.width <= 0)
                        return

                    var chunk = parseInt(xViewOffset / itemsArea.width) * itemsArea.width
                    gridCanvas.x = chunk - itemsArea.width
                    gridCanvas.requestPaint()
                }

                onTickSizeChanged: requestPaint()
                onBeatsDivisionChanged: requestPaint()
                onHeightChanged: requestPaint()
                onVisibleChanged: if (visible) updatePosition()

                Connections
                {
                    target: showMgrContainer

                    function onXViewOffsetChanged()
                    {
                        if (itemsArea.width <= 0)
                            return

                        if (xViewOffset < gridCanvas.x + itemsArea.width ||
                            xViewOffset > gridCanvas.x + (itemsArea.width * 2))
                            gridCanvas.updatePosition()
                    }
                }

                onPaint:
                {
                    var subDividers = showManager.beatsDivision

                    context.globalAlpha = 1.0
                    context.lineWidth = 1
                    context.strokeStyle = UISettings.bgLight
                    context.clearRect(0, 0, width, height)

                    if (tickSize <= 0)
                        return

                    var divNum = width / tickSize
                    var absPos = parseInt((x + width) / tickSize) * tickSize
                    var xPos = absPos - x

                    context.beginPath()

                    // paint dividers from the end to the beginning
                    for (var i = 0; i < divNum; i++)
                    {
                        // don't even bother to paint if we're outside the timeline
                        if (absPos >= 0)
                        {
                            if (subDividers > 1)
                            {
                                var subX = xPos - (tickSize / subDividers)
                                for (var sd = 0; sd < subDividers - 1; sd++)
                                {
                                    context.moveTo(subX, 0)
                                    context.lineTo(subX, height)
                                    subX -= (tickSize / subDividers)
                                }
                            }

                            context.moveTo(xPos, 0)
                            context.lineTo(xPos, height)
                        }
                        absPos -= tickSize
                        xPos -= tickSize
                    }
                    context.closePath()
                    context.stroke()
                }
            }

            /* Snap-to-item guide line */
            Rectangle
            {
                id: snapGuide
                x: showManager.snapGuideX
                y: 0
                z: 10
                width: 1
                height: parent.height
                color: "#00FF00"
                visible: showManager.snapGuideX >= 0
            }

            DropArea
            {
                id: newFuncDrop
                x: xViewOffset
                width: showMgrContainer.width - trackWidth
                height: tracksBox.count * trackHeight
                z: 2

                keys: [ "function" ]
                onDropped:
                {
                    console.log("Function items dropped here. x: " + drag.x + " y: " + drag.y)

                    /* Check if the dragging was started from a Function Manager */
                    if (drag.source.hasOwnProperty("fromFunctionManager"))
                    {
                        var trackIdx = (itemsArea.contentY + drag.y) / trackHeight
                        var fTime
                        if (showManager.timeDivision === Show.Time)
                            fTime = TimeUtils.posToMs(itemsArea.contentX + drag.x, timeScale, tickSize)
                        else
                            fTime = TimeUtils.posToBeat(itemsArea.contentX + drag.x, tickSize, showManager.beatsDivision)
                        console.log("Drop on time1: " + fTime)
                        showManager.addItems(itemsArea.contentItem, trackIdx, fTime, drag.source.itemsList)
                    }
/*
                    if (drag.source.funcID !== showID)
                    {
                        showManager.addItem(itemsArea.contentItem, trackIdx, fTime, drag.source.funcID)
                    }
                    else
                    {
                        var args = []
                        actionManager.requestActionPopup(ActionManager.None,
                                                         qsTr("Cannot drag a Show into itself!"),
                                                         ActionManager.OK, args)
                    }
*/
                }
            }

            Rectangle
            {
                id: newTrackBox
                x: xViewOffset
                y: tracksBox.count * trackHeight
                height: trackHeight
                width: itemsArea.width
                color: "transparent"
                radius: 10

                RobotoText
                {
                    id: ntText
                    visible: false
                    anchors.centerIn: parent
                    label: qsTr("Create a new track")
                }

                DropArea
                {
                    id: funcNewTrackDrop
                    anchors.fill: parent

                    keys: [ "function" ]

                    states: [
                        State
                        {
                            when: funcNewTrackDrop.containsDrag
                            PropertyChanges
                            {
                                target: newTrackBox
                                color: "#3F00FF00"
                            }
                            PropertyChanges
                            {
                                target: ntText
                                visible: true
                            }
                        }
                    ]

                    onDropped:
                    {
                        console.log("Function item dropped here. x: " + drag.x + " y: " + drag.y)

                        /* Check if the dragging was started from a Function Manager */
                        if (drag.source.hasOwnProperty("fromFunctionManager"))
                        {
                            var fTime

                            if (showManager.timeDivision === Show.Time)
                                fTime = TimeUtils.posToMs(xViewOffset + drag.x, timeScale, tickSize)
                            else
                                fTime = TimeUtils.posToBeat(xViewOffset + drag.x, tickSize, showManager.beatsDivision)

                            console.log("Drop on time2: " + fTime)
                            showManager.addItems(itemsArea.contentItem, -1, fTime, drag.source.itemsList)
                        }
                    }
                }
            }
        } // Flickable (horizontal)
    } // Flickable (vertical)

    Rectangle
    {
        anchors.centerIn: parent
        width: parent.width / 3
        height: UISettings.bigItemHeight
        visible: !showManager.isEditing
        radius: height / 4
        color: UISettings.bgLight

        RobotoText
        {
            anchors.centerIn: parent
            label: qsTr("Create/Edit a Show function or\ndrag a function on the timeline")
        }
    }

    CustomScrollBar
    {
        id: horScrollBar
        x: timelineHeader.x
        y: showMgrContainer.height - height - (bottomPanel.visible ? bottomPanel.height : 0)
        z: 5
        width: timelineHeader.width
        orientation: Qt.Horizontal
    }
}
