/*
  Q Light Controller Plus
  EFXPreview.qml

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

import "CanvasDrawFunctions.js" as DrawFuncs
import "."

Rectangle
{
    id: efxBox
    width: 400
    height: Math.min(width < minimumHeight ? minimumHeight : width, maximumHeight)

    color: "transparent"

    property int minimumHeight: 0
    property int maximumHeight: 0

    property real maxPanDegrees: 360.0
    property real maxTiltDegrees: 270.0
    property real halfTiltDegrees: maxTiltDegrees / 2

    property variant efxData
    property variant fixturesData
    property int animationInterval: 0
    property bool isRelative: false

    // view modes, matching EFXEditor::PreviewMode
    readonly property int modeNormal: 0
    readonly property int modeSphere: 1
    readonly property int modeRGB: 2

    /** The current view mode. It is owned by the parent, which receives
      * sphereToggleRequested() when the preview is clicked */
    property int viewMode: modeNormal
    readonly property bool sphereView: viewMode === modeSphere
    readonly property bool rgbView: viewMode === modeRGB

    property int sphereRadius: 20
    property int sphereRings: 17
    property int sphereSlices: 16
    property int sphereRotationX: 0
    property int sphereRotationY: 90
    property bool isRotating: false

    signal sphereToggleRequested()

    onEfxDataChanged: patternLayer.requestPaint()
    onViewModeChanged:
    {
        bgLayer.requestPaint()
        patternLayer.requestPaint()
        headsLayer.requestPaint()
    }

    /** Fill the whole canvas with the color gradient used by the EFX RGB mode
      * (see Gradient::initialize in the engine): hue along X, and along Y
      * black at the top, full color in the middle and white at the bottom */
    function fillRGBGradient(ctx, w, h)
    {
        var hueGrad = ctx.createLinearGradient(0, 0, w, 0);
        var hues = [ "#FF0000", "#FFFF00", "#00FF00", "#00FFFF", "#0000FF", "#FF00FF", "#FF0000" ];
        for (var i = 0; i < hues.length; i++)
            hueGrad.addColorStop(i / (hues.length - 1), hues[i]);
        ctx.fillStyle = hueGrad;
        ctx.fillRect(0, 0, w, h);

        var blackGrad = ctx.createLinearGradient(0, 0, 0, h / 2);
        blackGrad.addColorStop(0, Qt.rgba(0, 0, 0, 1));
        blackGrad.addColorStop(1, Qt.rgba(0, 0, 0, 0));
        ctx.fillStyle = blackGrad;
        ctx.fillRect(0, 0, w, h / 2);

        var whiteGrad = ctx.createLinearGradient(0, h / 2, 0, h);
        whiteGrad.addColorStop(0, Qt.rgba(1, 1, 1, 0));
        whiteGrad.addColorStop(1, Qt.rgba(1, 1, 1, 1));
        ctx.fillStyle = whiteGrad;
        ctx.fillRect(0, h / 2, w, h - h / 2);
    }

    Timer
    {
        // Only animate when there is data and a sane (> 0) interval. A 0ms
        // interval on a repeating running Timer fires on every event loop
        // pass, repainting the Canvas non-stop and hanging the GUI thread.
        interval: animationInterval
        repeat: true
        running: animationInterval > 0 && efxData !== undefined && efxData.length > 0
        onTriggered: headsLayer.requestPaint()
    }

    /** The EFX preview can be switched between 'legacy' 2D plain and 'fake' 3D sphere view
      * Therefore there are 3 Canvas layers here, to avoid wasting an awful amount of CPU:
      * 1- Background (bgLayer): in 2D it is a white rectangle, in 3D it's a wireframe sphere
      * 2- EFX path (patternLayer): the plain or projected path of the selected EFX pattern
      * 3- Heads (headsLayer): numbered circles moving along the EFX path
      */
    Canvas
    {
        id: bgLayer
        width: height
        height: parent.height
        anchors.horizontalCenter: parent.horizontalCenter
        antialiasing: true
        contextType: "2d"
        x: 0
        y: 0
        z: 0

        onPaint:
        {
            context.globalAlpha = 1.0;
            context.fillStyle = sphereView ? "black" : "white";
            context.lineWidth = 1;

            context.clearRect(0, 0, width, height);
            if (rgbView)
                fillRGBGradient(context, width, height);
            else
                context.fillRect(0, 0, width, height);

            if (sphereView == false)
            {
                context.strokeStyle = UISettings.bgLight;
                context.beginPath();
                context.moveTo(width / 2, 0);
                context.lineTo(width / 2, height);
                context.stroke();
                context.closePath();

                context.beginPath();
                context.moveTo(0, height / 2);
                context.lineTo(width, height / 2);
                context.stroke();
                context.closePath();
            }
            else
            {
                var sphere = new DrawFuncs.Sphere3D(sphereRadius, sphereRings, sphereSlices);
                var rotation = new DrawFuncs.Vertex3D(DrawFuncs.degToRad(sphereRotationX), DrawFuncs.degToRad(sphereRotationY), 0);
                var distance = height * 2;
                var i, j, vertices;

                var lastP = new DrawFuncs.Vertex3D();
                var firstP = new DrawFuncs.Vertex3D();

                function startRenderingPortion()
                {
                    DrawFuncs.clearPoint(lastP);
                    DrawFuncs.clearPoint(firstP);
                }

                function closeRenderingPortion(width, height)
                {
                    strokeSegmentImpl(firstP.x, firstP.y, firstP.z, width, height);
                    DrawFuncs.clearPoint(lastP);
                    DrawFuncs.clearPoint(firstP);
                }

                function strokeSegmentImpl(x, y, z, width, height)
                {
                    if (x < 0 || x >= width || y < 0 || y >= height)
                        return;

                    var eps = 0.01;
                    if ((z < -eps && lastP.z < eps) || (z < eps && lastP.z < -eps))
                    {
                        context.strokeStyle = "gray";
                    }
                    else
                    {
                        context.strokeStyle = "white";
                    }

                    context.beginPath();
                    if (x === lastP.x && y === lastP.y)
                    {
                        // draw single point
                        context.moveTo(x, y);
                        context.lineTo(x + 1, y + 1);
                    }
                    else
                    {
                        context.moveTo(lastP.x, lastP.y);
                        context.lineTo(x, y);
                    }
                    context.stroke();
                    context.closePath();

                    lastP.x = x;
                    lastP.y = y;
                    lastP.z = z;
                }

                function strokeSegment(p0, width, height)
                {
                    // clone original point to not mess it up with rotation
                    var p = new DrawFuncs.Vertex3D(p0);
                    DrawFuncs.rotateX(p, rotation.x);
                    DrawFuncs.rotateY(p, rotation.y);
                    DrawFuncs.rotateZ(p, rotation.z);

                    var x, y;
                    x = DrawFuncs.projection(p.x, p.z, width / 2.0, 100.0, distance);
                    y = DrawFuncs.projection(p.y, p.z, height / 2.0, 100.0, distance);

                    if (lastP.x === DrawFuncs.EMPTY_VALUE && lastP.y === DrawFuncs.EMPTY_VALUE)
                    {
                        lastP = new DrawFuncs.Vertex3D(x, y, p.z);
                        DrawFuncs.fillPointFromPoint(firstP, lastP);
                        return;
                    }
                    strokeSegmentImpl(x, y, p.z, width, height);
                }

                // draw each vertex to get the first sphere skeleton
                for (i = 0; i < sphere.rings.length; i++)
                {
                    startRenderingPortion();
                    vertices = sphere.rings[i];
                    for (j = 0; j < vertices.length; j++)
                    {
                        strokeSegment(vertices[j], width, height);
                    }
                    closeRenderingPortion(width, height);
                }

                // now walk through rings to draw the slices
                for (i = 0; i < sphere.slicesCount; i++)
                {
                    startRenderingPortion();
                    for (j = 0; j < sphere.rings.length; j++)
                    {
                        vertices = sphere.rings[j];
                        // for top and bottom vertices.length = 1
                        var p = vertices[i % vertices.length];
                        strokeSegment(p, width, height);
                    }
                    //closeRenderingPortion(width, height); // don't close back!
                }
            }
        }

        RobotoText
        {
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 2
            height: fontSize
            visible: !sphereView
            label: "Pan (" + (isRelative ? "+" + maxPanDegrees / 2 : maxPanDegrees) + "°)"
            labelColor: UISettings.fgMedium
            fontSize: UISettings.textSizeDefault * 0.6
        }

        RobotoText
        {
            anchors.left: parent.left
            anchors.bottom: parent.bottom
            anchors.margins: 2
            height: fontSize
            visible: !sphereView
            label: "Tilt (" + (isRelative ? "+" + maxTiltDegrees / 2 : maxTiltDegrees) + "°)"
            labelColor: UISettings.fgMedium
            fontSize: UISettings.textSizeDefault * 0.6
        }

        RobotoText
        {
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.margins: 2
            height: fontSize * 2
            visible: isRelative && !sphereView
            label: "Pan (-" + maxPanDegrees / 2 + "°)\nTilt (-" + maxTiltDegrees / 2 + "°)"
            labelColor: UISettings.fgMedium
            fontSize: UISettings.textSizeDefault * 0.6
        }
    } // bgLayer Canvas

    Canvas
    {
        id: patternLayer
        width: height
        height: parent.height
        anchors.horizontalCenter: parent.horizontalCenter
        antialiasing: true
        contextType: "2d"
        x: 0
        y: 0
        z: 1

        onPaint:
        {
            context.globalAlpha = 1.0;
            context.fillStyle = "transparent";

            context.clearRect(0, 0, width, height);
            context.fillRect(0, 0, width, height);

            // no path to draw yet: reading efxData[0]/[1] below when empty
            // yields NaN coordinates, which can hang the raster engine
            if (efxData === undefined || efxData.length < 4)
                return;

            var i;
            var x1, y1, x2, y2;

            if (sphereView == false)
            {
                var scaleFactor = height / 255;

                context.beginPath();

                for (i = 0; i < efxData.length - 2; i+=2)
                {
                    x1 = efxData[i] * scaleFactor;
                    y1 = efxData[i + 1] * scaleFactor;
                    x2 = efxData[i + 2] * scaleFactor;
                    y2 = efxData[i + 3] * scaleFactor;
                    context.moveTo(x1, y1);
                    context.lineTo(x2, y2);
                    //console.log("Drawing: " + x1 + "," + y1 + " to " + x2 + "," + y2)
                    //console.log("Drawing: " + efxData[i] + "," + efxData[i + 1] + " to " + efxData[i + 2] + "," + efxData[i + 3])
                }

                // stroke the last segment to close the path
                x1 = x2;
                y1 = y2;
                x2 = efxData[0] * scaleFactor;
                y2 = efxData[1] * scaleFactor;
                context.moveTo(x1, y1);
                context.lineTo(x2, y2);

                // on the color gradient, give the path a white outline
                // so it is also visible on the dark top half
                if (rgbView)
                {
                    context.strokeStyle = "white";
                    context.lineWidth = 3;
                    context.stroke();
                }

                context.strokeStyle = "black";
                context.lineWidth = 1;
                context.stroke();
                context.closePath();
            }
            else
            {
                /** The 3D projection of the EFX path needs some math to retrieve the x,y,z coordinates:
                  * 1- scale from 0 - 255 to 0 - 360 degrees
                  * 2- convert from degrees to radians
                  * 3- perform the spherical point calculation
                  */
                var rotation = new DrawFuncs.Vertex3D(DrawFuncs.degToRad(sphereRotationX), DrawFuncs.degToRad(sphereRotationY), 0);
                var distance = height * 2;
                var vertex1, vertex2;
                var xScaleFactor = maxPanDegrees / 255;
                var yScaleFactor = maxTiltDegrees / 255;

                context.lineWidth = 2;

                if (efxData.length < 4)
                    return;

                // tune Y degrees offset to render upside down
                var yOffset = halfTiltDegrees + 180;

                if (isRelative)
                    yOffset -= 90;

                vertex1 = DrawFuncs.getSphereVertex(efxData[0] * xScaleFactor, efxData[1] * yScaleFactor,
                                                    yOffset, sphereRadius, rotation);
                x1 = DrawFuncs.projection(vertex1.x, vertex1.z, width / 2.0, 100.0, distance);
                y1 = DrawFuncs.projection(vertex1.y, vertex1.z, height / 2.0, 100.0, distance);

                for (i = 2; i < efxData.length; i+=2)
                {
                    vertex2 = DrawFuncs.getSphereVertex(efxData[i] * xScaleFactor, efxData[i + 1] * yScaleFactor,
                                                        yOffset, sphereRadius, rotation);
                    x2 = DrawFuncs.projection(vertex2.x, vertex2.z, width / 2.0, 100.0, distance);
                    y2 = DrawFuncs.projection(vertex2.y, vertex2.z, height / 2.0, 100.0, distance);

                    //console.log("Drawing: " + vertex1.x + "," + vertex1.y + "," + vertex1.z)

                    if (vertex2.z < 0)
                        context.strokeStyle = "#878700";
                    else
                        context.strokeStyle = "yellow";

                    context.beginPath();
                    context.moveTo(x1, y1);
                    context.lineTo(x2, y2);
                    context.stroke();
                    context.closePath();

                    vertex1 = vertex2;
                    x1 = x2;
                    y1 = y2;
                }

                // stroke the last segment to close the path
                vertex2 = DrawFuncs.getSphereVertex(efxData[0] * xScaleFactor, efxData[1] * yScaleFactor,
                                                    yOffset, sphereRadius, rotation);
                x2 = DrawFuncs.projection(vertex2.x, vertex2.z, width/2.0, 100.0, distance);
                y2 = DrawFuncs.projection(vertex2.y, vertex2.z, height/2.0, 100.0, distance);

                if (vertex2.z < 0)
                    context.strokeStyle = "#878700";
                else
                    context.strokeStyle = "yellow";

                context.beginPath();
                context.moveTo(x1, y1);
                context.lineTo(x2, y2);
                context.stroke();
                context.closePath();
            }
        }
    } // patternLayer Canvas

    Canvas
    {
        id: headsLayer
        width: height
        height: parent.height
        anchors.horizontalCenter: parent.horizontalCenter
        antialiasing: true
        contextType: "2d"
        x: 0
        y: 0
        z: 2

        onPaint:
        {
            context.globalAlpha = 1.0;
            context.fillStyle = "transparent";
            context.lineWidth = 1;
            context.strokeStyle = "black";

            context.clearRect(0, 0, width, height);
            context.fillRect(0, 0, width, height);

            // Bail out if there is no algorithm data yet: indexing an empty
            // efxData below yields undefined -> NaN head coordinates, and the
            // Qt raster engine can get stuck stroking NaN paths (GUI hang).
            if (efxData === undefined || efxData.length === 0 ||
                fixturesData === undefined || fixturesData.length === 0)
                return;

            var x, y;
            var headRadius = height / 20;
            var halfHeadRadius = headRadius / 2;
            var fontSize = headRadius * 0.8;
            var xScaleFactor = sphereView ? (maxPanDegrees / 255) : (height / 255);
            var yScaleFactor = sphereView ? (maxTiltDegrees / 255) : (height / 255);
            var distance = height * 2;
            var efxDataHalfLen = efxData.length / 2;
            var rotation = new DrawFuncs.Vertex3D(DrawFuncs.degToRad(sphereRotationX), DrawFuncs.degToRad(sphereRotationY), 0);
            var fxCountDown = fixturesData.length / 2;

            context.font = fontSize + "px \"" + UISettings.robotoFontName + "\"";
            context.textAlign = "center";

            for (var i = 0; i < fixturesData.length; i+=2)
            {
                var idx = fixturesData[i];
                var direction = fixturesData[i + 1];

                x = efxData[idx * 2] * xScaleFactor;
                y = efxData[(idx * 2) + 1] * yScaleFactor;

                // skip this head if its coordinates are not finite (e.g. idx
                // out of range): NaN coordinates can hang the raster engine
                if (!isFinite(x) || !isFinite(y))
                {
                    fxCountDown--;
                    continue;
                }

                context.fillStyle = "white";

                if (sphereView == true)
                {
                    // tune Y degrees offset to render upside down
                    var yOffset = halfTiltDegrees + 180;

                    if (isRelative)
                        yOffset -= 90;

                    var vertex = DrawFuncs.getSphereVertex(x, y, yOffset, sphereRadius, rotation);

                    x = DrawFuncs.projection(vertex.x, vertex.z, width/2.0, 100.0, distance);
                    y = DrawFuncs.projection(vertex.y, vertex.z, height/2.0, 100.0, distance);

                    if (vertex.z < 0)
                        context.fillStyle = "gray";
                }

                context.beginPath();
                context.ellipse(x - halfHeadRadius, y - halfHeadRadius, headRadius, headRadius);
                context.fill();
                context.closePath();
                context.stroke();

                context.beginPath();
                context.fillStyle = "black";
                context.fillText(fxCountDown, x, y + halfHeadRadius / 2);
                context.fill();
                context.closePath();

                fixturesData[i] += direction;

                if (fixturesData[i] >= efxDataHalfLen && direction > 0)
                    fixturesData[i] = 0;
                if (fixturesData[i] < 0 && direction < 0)
                    fixturesData[i] = efxDataHalfLen - 1;

                fxCountDown--;
            }
        }
    } // headsLayer Canvas

    MouseArea
    {
        anchors.fill: parent

        property int lastXPos
        property int lastYPos

        onPressed: (mouse) =>
        {
            if (sphereView == false)
                return

            // initialize local variables to determine the selection orientation
            lastXPos = mouse.x
            lastYPos = mouse.y
        }
        onPositionChanged: (mouse) =>
        {
            if (sphereView == false)
                return

            isRotating = true

            if (Math.abs(mouse.x - lastXPos) > Math.abs(mouse.y - lastYPos))
            {
                if (mouse.x < lastXPos)
                    sphereRotationY--
                else
                    sphereRotationY++
            }
            /*
            else
            {
                if (mouse.y < lastYPos)
                    sphereRotationX--
                else
                    sphereRotationX++
            }
            */
            lastXPos = mouse.x
            lastYPos = mouse.y
            bgLayer.requestPaint()
            patternLayer.requestPaint()
        }
        onReleased:
        {
            if (isRotating == true)
            {
                isRotating = false
                return
            }

            sphereToggleRequested()
        }
    }
}
