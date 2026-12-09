/*
  Q Light Controller Plus
  Fixture2DItem.qml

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

import org.qlcplus.classes 1.0
import "CanvasDrawFunctions.js" as DrawFuncs
import "."

Rectangle
{
    id: fixtureItem
    x: ((gridCellSize * mmXPos) / gridUnits) + gridPosition.x
    y: ((gridCellSize * mmYPos) / gridUnits) + gridPosition.y
    // raise hovered/selected items so their label is not covered by other fixtures
    z: fxMouseArea.containsMouse ? 4 : (isSelected ? 3 : 2)
    width: (gridCellSize * mmWidth) / gridUnits
    height: (gridCellSize * mmHeight) / gridUnits

    color: hasIcon ? "transparent" : "#2A2A2A"
    border.width: isSelected ? 2 : (hasIcon ? 0 : 1)
    border.color: isSelected ? UISettings.selection : UISettings.fgLight

    //Drag.active: fxMouseArea.drag.active

    property int itemID: fixtureManager.invalidFixture()
    property string fixtureName: ""
    /** DMX address shown in front of the custom icon */
    property string fixtureAddress: ""

    property real gridCellSize: View2D.cellPixels
    property real gridUnits: View2D.gridUnits === MonitorProperties.Meters ? 1000.0 : 304.8
    property point gridPosition: View2D.gridPosition

    property real mmXPos: 0
    property real mmYPos: 0
    property real mmHeight: 300
    property real mmWidth: 300

    property int headsNumber: 1
    property real headSide: 10
    property size headsLayout: Qt.size(1, 1)

    property int panMaxDegrees: 0
    property int tiltMaxDegrees: 0

    property bool isSelected: false

    /** URL of a custom image used to render this fixture. Empty = default look */
    property string iconSource: ""
    /** Scale of the custom icon in percent of the reference size (can exceed the fixture box) */
    property int iconScale: 100
    /** Reference size of a custom icon at 100%, in millimeters, and in pixels */
    readonly property real iconReferenceMm: 300
    readonly property real iconReferencePx: (gridCellSize * iconReferenceMm) / gridUnits
    readonly property bool hasIcon: iconSource !== "" && iconImage.status !== Image.Error

    /** Fixtures with an icon show a single light color on the icon (fill or dot).
     *  With several heads, the brightest head gives the color */
    readonly property bool fillIcon: hasIcon
    property color iconTint: "black"

    /** Show the light color as a dot instead of filling the icon (2D view preference) */
    readonly property bool dotMode: View2D ? View2D.iconColorMode === 1 : false
    property var iconDot: (hasIcon && View2D) ? View2D.iconDot(iconSource) : null
    property real iconTintLevel: 0
    property bool showLabel: false

    onWidthChanged: calculateHeadSize();
    onHeightChanged: calculateHeadSize();
    //onHeadsNumberChanged: calculateHeadSize();

    function calculateHeadSize()
    {
        var columns, rows
        if (headsLayout !== Qt.size(1, 1))
        {
            columns = headsLayout.width
            rows = headsLayout.height
            //console.log("" + fixtureName + ": layout provided - " + columns + "x" + rows)
        }
        else
        {
            // fallback to guessing based on heads number
            //console.log("Guessing heads layout...")
            var areaSqrt = Math.sqrt((width * height) / headsNumber)
            columns = parseInt((width / areaSqrt) + 0.5)
            rows = parseInt((height / areaSqrt) + 0.5)

            // dirty workaround to correctly display right columns on one row
            if (rows === 1) columns = headsNumber
            if (columns === 1) rows = headsNumber

            if (columns > headsNumber)
                columns = headsNumber

            if (rows < 1) rows = 1
            if (columns < 1) columns = 1
        }
        var cellWidth = width / columns
        var cellHeight = height / rows
        headSide = Math.min(cellWidth, cellHeight) - 1

        var hHeadsWidth = headSide * columns
        var hSpacing = (width - hHeadsWidth) / (columns - 1)
        headsBox.columnSpacing = parseInt(hSpacing)
        headsBox.columns = columns
        headsBox.rows = rows
        headsBox.width = hHeadsWidth + (hSpacing * (columns - 1))
        headsBox.height = (headSide + 2) * rows
        //console.log("size: " + width + " x " + height + ", head size: " + headSide + ", spacing: " + hSpacing)
    }

    // the icon shows the color and intensity of the brightest head
    // (intensity combined with the brightness of its color)
    function updateIconTint()
    {
        var bestScore = -1
        var bestLevel = 0
        var bestColor = "black"
        for (var i = 0; i < headsRepeater.count; i++)
        {
            var head = headsRepeater.itemAt(i)
            if (!head)
                continue
            var c = head.headColor1
            var score = head.intensity * Math.max(c.r, c.g, c.b)
            if (score > bestScore)
            {
                bestScore = score
                bestLevel = head.intensity
                bestColor = c
            }
        }
        iconTintLevel = bestLevel
        iconTint = bestColor
    }

    function setHeadIntensity(headIndex, intensity)
    {
        //console.log("headIdx: " + headIndex + ", int: " + intensity)
        var headItem = headsRepeater.itemAt(headIndex)
        if (!headItem)
            return
        headItem.dimmerValue = intensity
    }

    function setHeadRGBColor(headIndex, color)
    {
        var headItem = headsRepeater.itemAt(headIndex)
        if (!headItem)
            return
        headItem.isWheelColor = false
        headItem.headColor1 = color
        // clear any stale wheel color, otherwise MultiColorBox adds it as WAUV
        headItem.headColor2 = "black"
    }

    function setShutter(type, low, high)
    {
        for (var i = 0; i < headsRepeater.count; i++)
        {
            var headItem = headsRepeater.itemAt(i)
            if (headItem)
                headItem.setShutter(type, low, high)
        }
    }

    function setPosition(pan, tilt)
    {
        if (panMaxDegrees)
            positionLayer.panDegrees = (panMaxDegrees / 0xFFFF) * pan

        if (tiltMaxDegrees)
            positionLayer.tiltDegrees = (tiltMaxDegrees / 0xFFFF) * tilt

        positionLayer.requestPaint()
    }

    function setWheelColor(headIndex, col1, col2)
    {
        var headItem = headsRepeater.itemAt(headIndex)
        if (!headItem)
            return
        headItem.headColor1 = col1
        if (col2 !== Qt.rgba(0,0,0,1))
        {
            headItem.isWheelColor = true
            headItem.headColor2 = col2
        }
    }

    function setGoboPicture(headIndex, resource)
    {
        var headItem = headsRepeater.itemAt(headIndex)
        if (!headItem)
            return

        if (Qt.platform.os === "android")
            headItem.goboSource = resource
        else
            headItem.goboSource = "file:/" + resource
    }

    // light color, shaped like the icon silhouette
    Canvas
    {
        id: iconTintLayer
        x: iconImage.x + (iconImage.width - iconImage.paintedWidth) / 2
        y: iconImage.y + (iconImage.height - iconImage.paintedHeight) / 2
        width: Math.max(iconImage.paintedWidth, 1)
        height: Math.max(iconImage.paintedHeight, 1)
        visible: fixtureItem.fillIcon && !fixtureItem.dotMode
        opacity: fixtureItem.iconTintLevel * 0.85
        contextType: "2d"

        property string maskUrl: fixtureItem.hasIcon && !fixtureItem.dotMode ?
                                     "image://iconmask/" + encodeURIComponent(fixtureItem.iconSource) : ""
        property color tint: fixtureItem.iconTint

        onMaskUrlChanged:
        {
            if (maskUrl !== "" && !isImageLoaded(maskUrl))
                loadImage(maskUrl)
            else
                requestPaint()
        }
        onImageLoaded: requestPaint()
        onTintChanged: requestPaint()
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()

        onPaint:
        {
            var ctx = getContext("2d")
            ctx.reset()
            if (maskUrl === "" || !isImageLoaded(maskUrl))
                return
            ctx.drawImage(maskUrl, 0, 0, width, height)
            ctx.globalCompositeOperation = "source-in"
            ctx.fillStyle = tint
            ctx.fillRect(0, 0, width, height)
        }
    }

    // light color as a dot, centered in the largest free area of the icon
    Rectangle
    {
        id: iconDotItem
        property real pw: iconImage.paintedWidth
        property real ph: iconImage.paintedHeight
        property real px: iconImage.x + (iconImage.width - pw) / 2
        property real py: iconImage.y + (iconImage.height - ph) / 2
        property bool dotValid: fixtureItem.iconDot !== null && fixtureItem.iconDot.valid === true

        visible: fixtureItem.fillIcon && fixtureItem.dotMode && dotValid
        width: dotValid ? fixtureItem.iconDot.r * pw * 2 : 0
        height: width
        radius: width / 2
        x: dotValid ? px + fixtureItem.iconDot.x * pw - width / 2 : 0
        y: dotValid ? py + fixtureItem.iconDot.y * ph - height / 2 : 0
        color: fixtureItem.iconTint
        opacity: fixtureItem.iconTintLevel
        antialiasing: true
    }

    // custom fixture icon outline, drawn over the light color
    Image
    {
        id: iconImage
        anchors.centerIn: parent
        // the icon size doesn't depend on the fixture definition dimensions:
        // at 100% the largest side of the icon is iconReferenceMm long
        width: fixtureItem.iconReferencePx * fixtureItem.iconScale / 100
        height: width
        visible: fixtureItem.hasIcon
        source: fixtureItem.iconSource
        fillMode: Image.PreserveAspectFit
        sourceSize: Qt.size(Math.max(width, 1) * 2, Math.max(height, 1) * 2)
        smooth: true
        mipmap: true
        asynchronous: true
    }

    // DMX address in amber, in front of the custom icon (below the lens side at 0 degrees).
    // It follows the fixture direction but the text always stays upright
    Text
    {
        id: addressText
        visible: fixtureItem.hasIcon && fixtureItem.fixtureAddress !== ""
        property real pw: iconImage.paintedWidth
        property real ph: iconImage.paintedHeight
        property real iconBottom: iconImage.y + (iconImage.height + ph) / 2
        // distance between the icon and the text center, so that a rotated text never overlaps
        property real gap: Math.max(width, height) / 2 + ph * 0.06
        x: iconImage.x + iconImage.width / 2 - width / 2
        y: iconBottom + gap - height / 2
        rotation: -fixtureItem.rotation
        text: fixtureItem.fixtureAddress
        color: "#FFBF00"
        style: Text.Outline
        styleColor: "black"
        font.family: UISettings.robotoFontName
        font.bold: true
        font.pixelSize: Math.max(7, Math.max(pw, ph) * 0.26)
        z: 2
    }

    Grid
    {
        id: headsBox
        //width: headSide * headsLayout.width
        //height: headSide * headsLayout.height
        anchors.centerIn: parent

        Repeater
        {
            id: headsRepeater
            model: headsBox.columns * headsBox.rows // fixtureItem.headsNumber
            delegate:
                Rectangle
                {
                    id: headDelegate
                    property real intensity: dimmerValue * shutterValue
                    property real dimmerValue: 0
                    property real shutterValue: sAnimator.shutterValue
                    property bool isWheelColor: false
                    property color headColor1: "black"
                    property color headColor2: "black"
                    property string goboSource: ""

                    width: fixtureItem.headSide
                    height: width
                    // with a custom icon, an unlit head is invisible so the icon shows through
                    color: fixtureItem.hasIcon ? "transparent" : "black"
                    radius: fixtureItem.headSide / 2
                    border.width: fixtureItem.hasIcon ? 0 : 1
                    border.color: "#AAA"

                    function setShutter(type, low, high)
                    {
                        sAnimator.setShutter(type, low, high)
                    }

                    ShutterAnimator { id: sAnimator }

                    // the brightest head drives the icon color
                    onIntensityChanged: fixtureItem.updateIconTint()
                    onHeadColor1Changed: fixtureItem.updateIconTint()

                    MultiColorBox
                    {
                        visible: !fixtureItem.fillIcon
                        // with a custom icon, keep the light spot smaller so the icon outline stays visible
                        property real inset: fixtureItem.hasIcon ? parent.width * 0.18 : 1
                        x: inset
                        y: inset
                        width: parent.width - (inset * 2)
                        height: parent.height - (inset * 2)
                        radius: width / 2
                        opacity: fixtureItem.hasIcon ? headDelegate.intensity * 0.75 : headDelegate.intensity
                        biColor: headDelegate.isWheelColor
                        primary: headDelegate.headColor1
                        secondary: headDelegate.headColor2
                    }

                    Image
                    {
                        anchors.fill: parent
                        sourceSize: Qt.size(parent.width, parent.height)
                        source: headDelegate.goboSource
                    }
                }
        }
    }

    Canvas
    {
        id: positionLayer
        anchors.fill: parent
        visible: (panMaxDegrees || tiltMaxDegrees) ? true : false
        contextType: "2d"

        property int panDegrees: 0
        property int tiltDegrees: 0

        property int tiltWidth: ((positionLayer.width / 3) < 30) ? (positionLayer.width / 3) : 30
        property int panHeight: ((positionLayer.height / 4) < 30) ? (positionLayer.height / 4) : 30
        property int cursorRadius: tiltWidth / 2

        onPaint:
        {
            var context = getContext("2d")
            if (positionLayer.visible == false)
                return;

            context.globalAlpha = 0.7;
            context.lineWidth = 1;

            context.clearRect(0, 0, width, height)

            if (tiltMaxDegrees)
            {
                // draw TILT curve
                context.strokeStyle = "#2E77FF";
                DrawFuncs.drawEllipse(context, width / 2, height / 2, tiltWidth, height)
            }
            if (panMaxDegrees)
            {
                // draw PAN curve
                context.strokeStyle = "#19438F"
                DrawFuncs.drawEllipse(context, width / 2, height / 2, width, panHeight)
            }

            context.lineWidth = 1;
            context.strokeStyle = "white";

            if (tiltMaxDegrees)
            {
                // draw TILT cursor position
                context.fillStyle = "red";
                DrawFuncs.drawCursor(context, width / 2, height / 2, tiltWidth, height, tiltDegrees + 135, cursorRadius)
            }
            if (panMaxDegrees)
            {
                // draw PAN cursor position
                context.fillStyle = "green";
                DrawFuncs.drawCursor(context, width / 2, height / 2, width, panHeight, panDegrees + 90, cursorRadius)
            }
        }
    }

    Rectangle
    {
        id: fixtureLabel
        y: parent.height + 2
        x: -10
        width: parent.width + 20
        height: UISettings.listItemHeight
        color: "#444"
        visible: showLabel
        // keep the text readable when the fixture is upside down
        rotation: Math.abs(((fixtureItem.rotation % 360) + 360) % 360 - 180) < 90 ? 180 : 0

        RobotoText
        {
            anchors.fill: parent
            label: fixtureName
            //labelColor: "black"
            fontSize: UISettings.textSizeDefault / 2
            wrapText: true
            textHAlign: Text.AlignHCenter
        }
    }

    MouseArea
    {
        id: fxMouseArea
        anchors.fill: parent
        hoverEnabled: true
        propagateComposedEvents: true

        onEntered: fixtureLabel.visible = true
        onExited: showLabel ? fixtureLabel.visible = true : fixtureLabel.visible = false

        onPressed: (mouse) =>
        {
            // do not accept this event to propagate it to the drag rectangle
            mouse.accepted = false
        }
    }
}
