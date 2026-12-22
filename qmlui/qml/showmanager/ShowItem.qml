/*
  Q Light Controller Plus
  ShowItem.qml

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

import org.qlcplus.classes 1.0
import "TimeUtils.js" as TimeUtils
import "."

Item
{
    id: itemRoot
    height: UISettings.mediumItemHeight
    y: trackIndex >= 0 ? parseInt(height) * trackIndex : 0
    z: 2
    property ShowFunction sfRef: null
    property QLCFunction funcRef: null
    property int startTime: sfRef ? sfRef.startTime : -1
    property int duration: sfRef ? sfRef.duration : -1
    property int trackIndex: -1
    property int timeDivision: showManager.timeDivision
    property real timeScale: showManager.timeScale
    property real tickSize: showManager.tickSize
    property int beatsDivision: showManager.beatsDivision
    property bool isSelected: false
    property bool isDragging: false
    property color globalColor: showManager.itemsColor
    property string infoText: ""
    property string toolTipText: ""

    // mouse position within the item, used to place the tooltip
    property real tooltipX: 0
    property real tooltipY: 0

    // Snap-to-item properties
    property var snapEdges: []
    property real snapThreshold: 15
    property real pressMouseX: 0
    property real pressMouseY: 0
    property bool dragActive: false
    property bool itemSnapped: false

    function getVisibleSnapEdges()
    {
        if (!showManager.gridEnabled)
            return []

        // itemRoot.parent is the Flickable's contentItem,
        // itemRoot.parent.parent is the Flickable (itemsArea)
        var flickable = itemRoot.parent ? itemRoot.parent.parent : null
        if (flickable && flickable.contentX !== undefined)
            return showManager.getSnapEdges(sfRef.functionID, flickable.contentX, flickable.contentX + flickable.width)
        return showManager.getSnapEdges(sfRef.functionID)
    }

    onStartTimeChanged: updateGeometry()
    onDurationChanged: updateGeometry()
    onTimeScaleChanged: updateGeometry()
    onTimeDivisionChanged: updateGeometry()
    onBeatsDivisionChanged: updateGeometry()

    onGlobalColorChanged:
    {
        if (isSelected && sfRef)
            sfRef.color = globalColor
    }

    onFuncRefChanged:
    {
        updateGeometry()
        updateTooltipText()
    }

    Connections
    {
        target: funcRef
        function onTempoTypeChanged() { updateGeometry() }
    }

    Connections
    {
        // the current BPM affects the on-screen position of items whose
        // own tempo type differs from the Show's timeline division (see
        // updateGeometry())
        target: ioManager
        function onBpmNumberChanged() { updateGeometry() }
    }

    Connections
    {
        // on a BPM ruler, Time tempo items follow the tempo markers
        target: showManager
        function onTempoMarkersChanged() { updateGeometry() }
    }

    function updateGeometry()
    {
        if (isDragging || funcRef == null)
            return

        /* A Function keeps its own tempo type regardless of the Show's
           timeline division (a Show can mix time-based and beat-based
           items), so startTime/duration are stored in real milliseconds
           for a Time tempo Function and in "beats as ms" (1000 units per
           beat) for a Beats tempo one. The item's on-screen position must
           always be computed according to ITS OWN unit, converted to
           match whichever ruler (Time or BPM) the Show is currently
           displaying - never assume the Show's division tells us the
           item's own unit. */
        var itemIsBeats = funcRef.tempoType === QLCFunction.Beats

        if (timeDivision === Show.Time)
        {
            if (itemIsBeats)
            {
                // the beats follow the tempo markers
                var msStart = showManager.beatsToTime(startTime)
                x = TimeUtils.timeToSize(msStart, timeScale, tickSize)
                width = TimeUtils.timeToSize(showManager.beatsToTime(startTime + duration) - msStart, timeScale, tickSize)
            }
            else
            {
                x = TimeUtils.timeToSize(startTime, timeScale, tickSize)
                width = TimeUtils.timeToSize(duration, timeScale, tickSize)
            }
        }
        else
        {
            if (itemIsBeats)
            {
                x = TimeUtils.beatsToSize(startTime, tickSize, beatsDivision)
                width = TimeUtils.beatsToSize(duration, tickSize, beatsDivision)
            }
            else
            {
                // a BPM ruler follows the tempo markers
                var beatStart = showManager.timeToBeats(startTime)
                x = TimeUtils.beatsToSize(beatStart, tickSize, beatsDivision)
                width = TimeUtils.beatsToSize(showManager.timeToBeats(startTime + duration) - beatStart, tickSize, beatsDivision)
            }
        }
    }

    /* Convert a value expressed in THIS item's own Function unit (real ms
       for a Time tempo Function, "beats as ms" for a Beats tempo one) to
       a pixel size/position on whichever ruler (Time or BPM) the Show is
       currently displaying. Same conversion rules as updateGeometry(),
       factored out for the step/fade preview painting below. */
    function timeValueToPixels(value)
    {
        if (funcRef == null)
            return 0

        var itemIsBeats = funcRef.tempoType === QLCFunction.Beats

        if (timeDivision === Show.Time)
        {
            return itemIsBeats
                    ? TimeUtils.timeToSize(showManager.beatsToTime(startTime + value) - showManager.beatsToTime(startTime),
                                           timeScale, tickSize)
                    : TimeUtils.timeToSize(value, timeScale, tickSize)
        }
        else
        {
            return itemIsBeats
                    ? TimeUtils.beatsToSize(value, tickSize, beatsDivision)
                    : TimeUtils.beatsToSize(showManager.timeToBeats(startTime + value) - showManager.timeToBeats(startTime),
                                            tickSize, beatsDivision)
        }
    }

    function updateTooltipText()
    {
        var tooltip = funcRef ? funcRef.name + "\n" : ""
        var pos = 0
        var dur = 0

        if (timeDivision === Show.Time)
        {
            pos = TimeUtils.msToString(TimeUtils.posToMs(itemRoot.x + showItemBody.x, timeScale, tickSize))
            dur = TimeUtils.msToString(TimeUtils.posToMs(itemRoot.width, timeScale, tickSize))
        }
        else
        {
            pos = TimeUtils.beatsToString((itemRoot.x + showItemBody.x) / (tickSize / beatsDivision), beatsDivision)
            dur = TimeUtils.beatsToString(itemRoot.width / (tickSize / beatsDivision), beatsDivision)
        }

        tooltip += qsTr("Position: ") + pos
        tooltip += "\n" + qsTr("Duration: ") + dur
        toolTipText = tooltip
    }

    /* Waveform for audio items */
    Item
    {
        // follow showItemBody so it moves along with the item while dragging
        x: showItemBody.x
        y: showItemBody.y
        z: 3
        width: itemRoot.width
        height: itemRoot.height
        clip: true
        visible: funcRef && funcRef.type === QLCFunction.AudioType

        Image
        {
            id: waveformImage
            x: 0
            y: 0
            // Natural width spans the full audio duration so the waveform is
            // not stretched; the parent Item's clip:true crops it to the
            // show item's visible width.
            width: (funcRef && funcRef.totalDuration && sfRef && sfRef.duration)
                   ? itemRoot.width * (funcRef.totalDuration / sfRef.duration)
                   : itemRoot.width
            height: itemRoot.height
            cache: false
            fillMode: Image.Stretch

            source: (funcRef && funcRef.type === QLCFunction.AudioType) ? "image://waveform/" + funcRef.id : ""

            function reload()
            {
                const old = source;
                source = "";
                source = old;
            }

            Connections
            {
                target: waveformProvider

                function onWaveformUpdated(fid)
                {
                    if (funcRef && fid === funcRef.id)
                        waveformImage.reload()
                }
            }
        }
    }

    Canvas
    {
        id: prCanvas
        z: 3
        height: itemRoot.height
        contextType: "2d"

        /** A Canvas allocates a backing image, and on the scene graph side a
          * texture, for its whole size - so filling the item would mean one
          * allocation per Show item as wide as that item is on the timeline,
          * whether or not any of it is on screen. Zooming in multiplies every
          * item's width by the same factor, so that grows without bound: a
          * long Show can end up holding a gigabyte of backing images, and any
          * item wider than the maximum texture size the driver supports (a
          * common limit is 16384 pixels, which a four minute item reaches at a
          * time scale of 1) has to be rescaled on the CPU on every repaint
          * before it can be uploaded.
          *
          * The timeline header and the grid already avoid this by keeping
          * their Canvas no bigger than the visible area and moving it as the
          * view scrolls; do the same here, clipping the Canvas to the part of
          * the item that is actually on screen and painting with the item's
          * own coordinates shifted by the Canvas position, so the painting
          * code below stays unchanged. */
        property Item timelineView:
        {
            /* itemRoot.parent is the Flickable's contentItem,
               itemRoot.parent.parent is the Flickable itself */
            var f = itemRoot.parent ? itemRoot.parent.parent : null
            return (f && f.contentX !== undefined) ? f : null
        }

        property real viewLeft: timelineView ? timelineView.contentX - itemRoot.x : 0
        property real viewRight: timelineView ? viewLeft + timelineView.width : itemRoot.width

        x: timelineView ? Math.max(0, Math.min(viewLeft, itemRoot.width)) : 0
        width: timelineView ? Math.max(0, Math.min(viewRight, itemRoot.width) - x)
                            : itemRoot.width

        onXChanged: requestPaint()

        /* The painted positions come from the item's own size and from the
           timeline scale, but the Canvas is now sized by the visible area
           instead of by the item, so zooming no longer resizes it and no
           repaint is triggered by itself: ask for one explicitly */
        Connections
        {
            target: itemRoot

            function onWidthChanged() { prCanvas.requestPaint() }
            function onTimeScaleChanged() { prCanvas.requestPaint() }
            function onTickSizeChanged() { prCanvas.requestPaint() }
            function onTimeDivisionChanged() { prCanvas.requestPaint() }
            function onBeatsDivisionChanged() { prCanvas.requestPaint() }
        }

        /* Repaint the preview lines when the referenced Function
           is modified (e.g. a Chaser step time or an EFX duration) */
        Connections
        {
            target: showManager

            function onFunctionChanged(fid)
            {
                if (funcRef && fid === funcRef.id)
                    prCanvas.requestPaint()
            }
        }

        onPaint:
        {
            /* an item scrolled out of the visible area has no width, and then
               Qt never creates a drawing context for the Canvas */
            if (context === null || context === undefined)
                return

            context.reset()
            context.clearRect(0, 0, width, height)

            if (sfRef === null || funcRef === null)
                return

            var previewData = showManager.previewData(funcRef)

            if (previewData === null || previewData === undefined)
                return

            /* paint in the item's own coordinates: the Canvas covers only the
               visible slice of the item (see above), so shift it into place */
            context.save()
            context.translate(-prCanvas.x, 0)

            var visLeft = prCanvas.x
            var visRight = prCanvas.x + prCanvas.width

            context.strokeStyle = "#ddd"
            context.fillStyle = "transparent"
            context.lineWidth = 1

            context.beginPath()

            //console.log("About to paint " + previewData.length + " values")

            var lastTime = 0
            var xPos = 0
            var stepsCount = 0

            for (var i = 0; i < previewData.length; i += 2)
            {
                if (i + 1 >= previewData.length)
                    break

                switch (previewData[i])
                {
                    case ShowManager.RepeatingDuration:
                        var loopCount = funcRef.totalDuration ? Math.floor(sfRef.duration / funcRef.totalDuration) : 0
                        for (var l = 0; l < loopCount; l++)
                        {
                            lastTime += previewData[i + 1]
                            xPos = timeValueToPixels(lastTime)
                            /* the number of repeats is a ratio of times, so it
                               is not bounded by the item's width on screen:
                               stop as soon as the lines leave the painted area */
                            if (xPos > visRight)
                                break
                            if (xPos < visLeft)
                                continue
                            context.moveTo(xPos, 0)
                            context.lineTo(xPos, itemRoot.height)
                        }
                        context.stroke()
                        lastTime = 0
                        xPos = 0
                    break
                    case ShowManager.FadeIn:
                        var fiEnd = timeValueToPixels(lastTime + previewData[i + 1])
                        context.moveTo(xPos, itemRoot.height)
                        context.lineTo(fiEnd, 0)
                    break
                    case ShowManager.StepDivider:
                        lastTime = previewData[i + 1]
                        xPos = timeValueToPixels(lastTime)
                        context.moveTo(xPos, 0)
                        context.lineTo(xPos, itemRoot.height)
                        stepsCount++
                    break
                    case ShowManager.FadeOut:
                        var foEnd = timeValueToPixels(lastTime + previewData[i + 1])
                        context.moveTo(stepsCount ? xPos : itemRoot.width - foEnd, 0)
                        context.lineTo(stepsCount ? foEnd : itemRoot.width, itemRoot.height)
                    break
                }

            }
            context.stroke()
            context.restore()
        }
    }

    /* Body mouse area (covers the whole item) */
    MouseArea
    {
        id: sfMouseArea
        anchors.fill: parent
        hoverEnabled: true
        preventStealing: true

        Rectangle
        {
            id: showItemBody
            width: itemRoot.width
            height: itemRoot.height
            color: sfRef ? sfRef.color : UISettings.bgLight
            // black text on bright colors, to keep it readable
            property color textColor: (showItemBody.color.r * 0.299 + showItemBody.color.g * 0.587 +
                                       showItemBody.color.b * 0.114) > 0.5 ?
                                          "black" : UISettings.fgMain
            border.width: isSelected ? 2 : 1
            border.color: isSelected ? UISettings.selection : "white"
            clip: true

            Drag.active: itemRoot.dragActive
            Drag.keys: [ "function" ]

            RobotoText
            {
                id: infoTextBox
                x: 3
                y: itemRoot.height - height - 3
                width: itemRoot.width - 6
                height: itemRoot.height / 4
                fontSize: UISettings.textSizeDefault * 0.6
                textHAlign: Text.AlignLeft
                wrapText: true
                label: infoText
                labelColor: showItemBody.textColor
            }
        }

        onPressed: (mouse) =>
        {
            if (sfRef && sfRef.locked)
                return;
            showManager.enableFlicking(false)
            pressMouseX = mouse.x
            pressMouseY = mouse.y
            isDragging = true
            dragActive = false
            itemSnapped = false
            snapEdges = getVisibleSnapEdges()
        }
        onPositionChanged: (mouse) =>
        {
            // keep track of the hovering position to place the tooltip
            itemRoot.tooltipX = mouse.x
            itemRoot.tooltipY = mouse.y

            if (!isDragging)
                return

            var dx = mouse.x - pressMouseX
            var dy = mouse.y - pressMouseY

            if (!dragActive)
            {
                if (Math.abs(dx) < 30 && Math.abs(dy) < 30)
                    return
                dragActive = true
                itemRoot.z++
                infoTextBox.height = itemRoot.height / 4
                infoTextBox.textHAlign = Text.AlignLeft
            }

            // snap-to-item: check start edge if clicked on first half,
            // end edge if clicked on second half
            var checkStart = (pressMouseX < itemRoot.width / 2)
            var edgePos = checkStart ? (itemRoot.x + dx) : (itemRoot.x + dx + itemRoot.width)
            var bestDelta = snapThreshold + 1
            var bestSnapX = -1

            // holding CTRL disables item snapping
            for (var i = 0; !(mouse.modifiers & Qt.ControlModifier) && i < snapEdges.length; i++)
            {
                var d = snapEdges[i] - edgePos
                if (Math.abs(d) < Math.abs(bestDelta))
                {
                    bestDelta = d
                    bestSnapX = snapEdges[i]
                }
            }

            if (Math.abs(bestDelta) <= snapThreshold)
            {
                dx += bestDelta
                showManager.snapGuideX = bestSnapX
                itemSnapped = true
            }
            else
            {
                showManager.snapGuideX = -1
                itemSnapped = false
            }

            showItemBody.x = dx
            showItemBody.y = dy

            var txt
            if (timeDivision === Show.Time)
                txt = TimeUtils.msToString(TimeUtils.posToMs(itemRoot.x + showItemBody.x, timeScale, tickSize))
            else
                txt = TimeUtils.beatsToString((itemRoot.x + showItemBody.x) / (tickSize / beatsDivision), beatsDivision)

            infoText = qsTr("Position: ") + txt
        }
        onReleased: (mouse) =>
        {
            if (sfRef && sfRef.locked)
                return;

            showManager.snapGuideX = -1

            if (dragActive)
            {
                infoText = ""

                // a Function keeps its own tempo type regardless of the Show's
                // ruler (see updateGeometry() above), so the dropped position
                // must be converted using ITS OWN unit, like the resize handlers do
                var itemIsBeats = funcRef && funcRef.tempoType === QLCFunction.Beats
                var dropX = itemRoot.x + showItemBody.x

                // grid snapping: snap to the nearest tick on a Time ruler or
                // to the nearest beat on a BPM ruler
                // (skipped if already snapped to another item's edge or CTRL is held)
                if (showManager.gridEnabled && !itemSnapped && !(mouse.modifiers & Qt.ControlModifier))
                {
                    var gridStep = (timeDivision === Show.Time) ? tickSize : (tickSize / beatsDivision)
                    dropX = Math.round(dropX / gridStep) * gridStep
                }

                var newTime
                if (timeDivision === Show.Time)
                    newTime = itemIsBeats
                            ? showManager.timeToBeats(TimeUtils.posToMs(dropX, timeScale, tickSize))
                            : TimeUtils.posToMs(dropX, timeScale, tickSize)
                else
                    newTime = itemIsBeats
                            ? TimeUtils.posToBeat(dropX, tickSize, beatsDivision)
                            : showManager.beatsToTime(Math.round(TimeUtils.sizeToBeats(dropX, tickSize, beatsDivision)))

                var newTrackIdx = Math.round((itemRoot.y + showItemBody.y) / itemRoot.height)
                if (newTime < 0)
                    newTime = 0

                if (newTrackIdx >= 0)
                {
                    var res = showManager.checkAndMoveItem(sfRef, trackIndex, newTrackIdx, newTime)

                    if (res === true)
                        trackIndex = newTrackIdx

                    prCanvas.requestPaint()
                }

                showItemBody.x = 0
                showItemBody.y = 0
                itemRoot.z--
            }

            showManager.enableFlicking(true)
            updateTooltipText()
            isDragging = false
            dragActive = false
            itemSnapped = false
            updateGeometry()
        }

        onClicked: (mouse) =>
        {
            if (dragActive)
                return
            var multi = ((mouse.modifiers & Qt.ControlModifier) || (mouse.modifiers & Qt.ShiftModifier))
                    || (showManager && showManager.multipleSelection)
            if (multi)
                itemRoot.isSelected = !itemRoot.isSelected
            else
                itemRoot.isSelected = true
            showManager.setItemSelection(trackIndex, sfRef, itemRoot, itemRoot.isSelected, mouse.modifiers)
        }

        onDoubleClicked: functionManager.setEditorFunction(sfRef.functionID, true, false)
    }

    /* Function name, kept at root level with a z above the audio waveform.
       It follows showItemBody so it moves along with the item while dragging */
    RobotoText
    {
        x: showItemBody.x + 3
        y: showItemBody.y + 3
        z: 4
        width: itemRoot.width - 6
        height: itemRoot.height - 6
        label: funcRef ? funcRef.name : ""
        labelColor: showItemBody.textColor
        fontSize: UISettings.textSizeDefault * 0.7
        textVAlign: Text.AlignTop
        wrapText: true
    }

    /* Function type icon and locker image. These are kept at root level with a
       z above prCanvas, so they are drawn on top of step dividers and fade lines.
       They follow showItemBody so they move along with the item while dragging */
    Image
    {
        id: funcIcon
        x: showItemBody.x + 3
        y: showItemBody.y + itemRoot.height - height - 3
        z: 4
        visible: infoText ? false : true
        width: itemRoot.height / 3
        height: width
        source: funcRef ? functionManager.functionIcon(funcRef.type) : ""
        sourceSize: Qt.size(width, height)
    }

    Image
    {
        x: showItemBody.x + (funcIcon.visible ? funcIcon.width + 6 : 3)
        y: showItemBody.y + itemRoot.height - height - 3
        z: 4
        width: itemRoot.height / 3
        height: width
        source: "qrc:/lock.svg"
        sourceSize: Qt.size(width, height)
        visible: sfRef ? (sfRef.locked ? true : false) : false
    }

    /* Item information tooltip, displayed at the mouse position */
    ToolTip
    {
        id: itemToolTip
        x: itemRoot.tooltipX + (UISettings.iconSizeMedium / 2)
        y: itemRoot.tooltipY
        visible: sfMouseArea.containsMouse && !isDragging && text !== ""
        delay: 1000
        text: toolTipText
    }

    /* horizontal left handler */
    Rectangle
    {
        id: horLeftHandler
        z: 2
        width: 10
        height: itemRoot.height
        color: horLeftHdlMa.containsMouse ? "#7FFFFF00" : "transparent"
        visible: sfRef ? (sfRef.locked ? false : true) : false

        MouseArea
        {
            id: horLeftHdlMa
            anchors.fill: parent
            preventStealing: true
            hoverEnabled: true
            cursorShape: containsMouse ? Qt.SizeHorCursor : Qt.ArrowCursor

            property real pressX: 0
            property real origItemX: 0
            property real origItemW: 0

            onPressed: (mouse) =>
            {
                isDragging = true
                itemSnapped = false
                snapEdges = getVisibleSnapEdges()
                pressX = mapToItem(itemRoot.parent, mouse.x, mouse.y).x
                origItemX = itemRoot.x
                origItemW = itemRoot.width
            }

            onPositionChanged: (mouse) =>
            {
                if (!pressed)
                    return

                var globalX = mapToItem(itemRoot.parent, mouse.x, mouse.y).x
                var dx = globalX - pressX
                var newX = origItemX + dx

                // snap-to-item: check left edge
                var bestDist = snapThreshold + 1
                var bestSnapX = -1
                // holding CTRL disables item snapping
                for (var i = 0; !(mouse.modifiers & Qt.ControlModifier) && i < snapEdges.length; i++)
                {
                    var dist = Math.abs(snapEdges[i] - newX)
                    if (dist < bestDist)
                    {
                        bestDist = dist
                        bestSnapX = snapEdges[i]
                    }
                }
                if (bestSnapX >= 0 && bestDist <= snapThreshold)
                {
                    newX = bestSnapX
                    showManager.snapGuideX = bestSnapX
                    itemSnapped = true
                }
                else
                {
                    showManager.snapGuideX = -1
                    itemSnapped = false
                }

                // clamp: don't allow shrinking past minimum width
                var maxX = origItemX + origItemW - horLeftHandler.width
                if (newX > maxX)
                    newX = maxX

                itemRoot.width = origItemW + (origItemX - newX)
                itemRoot.x = newX
                infoTextBox.height = itemRoot.height / 2
                infoTextBox.textHAlign = Text.AlignLeft
                updateTooltipText()
            }
            onReleased: (mouse) =>
            {
                showManager.snapGuideX = -1

                if (sfRef)
                {
                    if (itemRoot.x < 0)
                    {
                        itemRoot.width += itemRoot.x
                        itemRoot.x = 0
                    }

                    // check grid snapping (skip if item-snapped or CTRL is held)
                    if (!itemSnapped && itemRoot.x && showManager.gridEnabled && !(mouse.modifiers & Qt.ControlModifier))
                    {
                        var currX = itemRoot.x
                        itemRoot.x = Math.round(itemRoot.x / tickSize) * tickSize
                        itemRoot.width += (currX - itemRoot.x)
                    }

                    var newDuration, newStartTime
                    var itemIsBeats = funcRef && funcRef.tempoType === QLCFunction.Beats

                    if (timeDivision === Show.Time)
                    {
                        if (itemIsBeats)
                        {
                            newStartTime = showManager.timeToBeats(TimeUtils.posToMs(itemRoot.x, timeScale, tickSize))
                            newDuration = showManager.timeToBeats(TimeUtils.posToMs(itemRoot.x + itemRoot.width, timeScale, tickSize)) - newStartTime
                        }
                        else
                        {
                            newStartTime = TimeUtils.posToMs(itemRoot.x, timeScale, tickSize)
                            newDuration = TimeUtils.posToMs(itemRoot.width, timeScale, tickSize)
                        }
                    }
                    else
                    {
                        if (itemIsBeats)
                        {
                            newStartTime = TimeUtils.posToBeat(itemRoot.x, tickSize, beatsDivision)
                            newDuration = TimeUtils.posToBeat(itemRoot.width, tickSize, beatsDivision)
                        }
                        else
                        {
                            newStartTime = showManager.beatsToTime(Math.round(TimeUtils.sizeToBeats(itemRoot.x, tickSize, beatsDivision)))
                            newDuration = showManager.beatsToTime(Math.round(TimeUtils.sizeToBeats(itemRoot.x + itemRoot.width, tickSize, beatsDivision))) - newStartTime
                        }
                    }

                    if (showManager.setShowItemStartTime(sfRef, newStartTime) === true)
                        showManager.setShowItemDuration(sfRef, newDuration)
                    else
                        updateGeometry()

                    if (funcRef && showManager.stretchFunctions === true)
                        funcRef.totalDuration = sfRef.duration

                    prCanvas.requestPaint()
                }
                infoText = ""
                isDragging = false
                itemSnapped = false
                updateGeometry()
            }
        }
    }

    /* horizontal right handler */
    Rectangle
    {
        id: horRightHandler
        x: itemRoot.width - 10
        z: 2
        width: 10
        height: itemRoot.height
        color: horRightHdlMa.containsMouse ? "#7FFFFF00" : "transparent"
        visible: sfRef ? (sfRef.locked ? false : true) : false

        MouseArea
        {
            id: horRightHdlMa
            anchors.fill: parent
            preventStealing: true
            hoverEnabled: true
            cursorShape: containsMouse ? Qt.SizeHorCursor : Qt.ArrowCursor

            drag.target: horRightHandler
            drag.axis: Drag.XAxis
            drag.minimumX: horLeftHandler.x + width

            onPressed:
            {
                isDragging = true
                itemSnapped = false
                snapEdges = getVisibleSnapEdges()
            }

            onPositionChanged: (mouse) =>
            {
                if (drag.active === true)
                {
                    var obj = mapToItem(itemRoot, mouseX, mouseY)
                    var newWidth = obj.x + (horRightHdlMa.width - mouse.x)

                    // snap-to-item: check right edge
                    var rightEdge = itemRoot.x + newWidth
                    var bestDist = snapThreshold + 1
                    var bestSnapX = -1
                    // holding CTRL disables item snapping
                    for (var i = 0; !(mouse.modifiers & Qt.ControlModifier) && i < snapEdges.length; i++)
                    {
                        var dist = Math.abs(snapEdges[i] - rightEdge)
                        if (dist < bestDist)
                        {
                            bestDist = dist
                            bestSnapX = snapEdges[i]
                        }
                    }
                    if (bestSnapX >= 0 && bestDist <= snapThreshold)
                    {
                        newWidth = bestSnapX - itemRoot.x
                        showManager.snapGuideX = bestSnapX
                        itemSnapped = true
                    }
                    else
                    {
                        showManager.snapGuideX = -1
                        itemSnapped = false
                    }

                    itemRoot.width = newWidth
                    infoTextBox.height = itemRoot.height / 4
                    infoTextBox.textHAlign = Text.AlignRight
                    updateTooltipText()
                }
            }
            onReleased: (mouse) =>
            {
                if (drag.active === false)
                    return

                showManager.snapGuideX = -1

                if (sfRef)
                {
                    // check grid snapping (skip if item-snapped or CTRL is held)
                    if (!itemSnapped && showManager.gridEnabled && !(mouse.modifiers & Qt.ControlModifier))
                    {
                        var snappedEndPos = Math.round((itemRoot.x + itemRoot.width) / tickSize) * tickSize
                        itemRoot.width = snappedEndPos - itemRoot.x
                    }

                    var newDuration
                    var itemIsBeats = funcRef && funcRef.tempoType === QLCFunction.Beats

                    if (timeDivision === Show.Time)
                    {
                        newDuration = itemIsBeats
                                ? showManager.timeToBeats(TimeUtils.posToMs(itemRoot.x + itemRoot.width, timeScale, tickSize)) - startTime
                                : TimeUtils.posToMs(itemRoot.width, timeScale, tickSize)
                    }
                    else
                    {
                        newDuration = itemIsBeats
                                ? (Math.round(itemRoot.width / (tickSize / beatsDivision)) * 1000)
                                : showManager.beatsToTime(Math.round(TimeUtils.sizeToBeats(itemRoot.x + itemRoot.width, tickSize, beatsDivision))) - startTime
                    }

                    if (showManager.setShowItemDuration(sfRef, newDuration) === false)
                        updateGeometry()

                    if (funcRef && showManager.stretchFunctions === true)
                        funcRef.totalDuration = sfRef.duration

                    prCanvas.requestPaint()
                }
                infoText = ""
                isDragging = false
                itemSnapped = false
                updateGeometry()
            }
        }
    }
}
