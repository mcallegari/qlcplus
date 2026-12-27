/*
  Q Light Controller Plus
  ColorTool.qml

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

import org.qlcplus.classes 1.0
import "GenericHelpers.js" as Helpers
import "."

Rectangle
{
    id: colorToolBox
    width: UISettings.bigItemHeight * 3
    height: (paletteToolbar.visible ? paletteToolbar.height : 0) +
            colorToolBar.height + toolLoader.height + paletteBox.height
    color: UISettings.bgStrong

    property bool closeOnSelect: false
    property bool useFixtureColors: true
    property var dragTarget: null
    property int colorsMask: 0
    property color currentRGB
    property color currentWAUV
    property string colorToolQML: "qrc:/ColorToolBasic.qml"
    property alias showCloseButton: closeButton.visible
    property alias showPalette: paletteBox.visible

    signal toolColorChanged(real r, real g, real b, real w, real a, real uv)
    signal close()

    onVisibleChanged:
    {
        if (visible && useFixtureColors)
        {
            // invoke a method that will invoke
            // the updateColors function below
            contextManager.getCurrentColors(colorToolBox)
        }
    }

    function updateColors(validRgb, rgb, validWauv, wauv)
    {
        if (validRgb)
            currentRGB = rgb
        if (validWauv)
            currentWAUV = wauv
    }

    function loadPalette(id)
    {
        var palette = paletteManager.getPalette(id)
        if (palette)
        {
            paletteToolbar.visible = true
            paletteToolbar.text = palette.name
            currentRGB = palette.rgbValue
            currentWAUV = palette.wauvValue
            paletteBox.editPalette(palette)
        }
    }

    MouseArea
    {
        anchors.fill: parent
        preventStealing: true
        onWheel: { return false }
    }

    ColumnLayout
    {
        id: toolBody
        width: parent.width
        spacing: 0

        EditorTopBar
        {
            id: paletteToolbar
            visible: false
            onBackClicked: colorToolBox.parent.dismiss()
            onTextChanged: paletteBox.setName(text)
        }

        Rectangle
        {
            id: colorToolBar
            width: parent.width
            height: UISettings.listItemHeight
            z: 10
            gradient:
                Gradient
                {
                    id: cBarGradient
                    GradientStop { position: 0; color: UISettings.toolbarStartSub }
                    GradientStop { position: 1; color: UISettings.toolbarEnd }
                }

            RowLayout
            {
                id: rowLayout1
                anchors.fill: parent
                spacing: 5
                ButtonGroup { id: ctMenuBarGroup }

                MenuBarEntry
                {
                    id: basicView
                    entryText: qsTr("Basic")
                    checked: true
                    checkedColor: "green"
                    bgGradient: cBarGradient
                    ButtonGroup.group: ctMenuBarGroup
                    mFontSize: UISettings.textSizeDefault
                    onCheckedChanged:
                    {
                        if (checked === true)
                            colorToolQML = "qrc:/ColorToolBasic.qml"
                    }
                }

                MenuBarEntry
                {
                    id: rgbView
                    entryText: qsTr("Full")
                    checkedColor: "green"
                    bgGradient: cBarGradient
                    ButtonGroup.group: ctMenuBarGroup
                    mFontSize: UISettings.textSizeDefault
                    onCheckedChanged:
                    {
                        if (checked === true)
                            colorToolQML = "qrc:/ColorToolFull.qml"
                    }
                }
                MenuBarEntry
                {
                    id: filtersView
                    entryText: qsTr("Filters")
                    checkedColor: "green"
                    bgGradient: cBarGradient
                    ButtonGroup.group: ctMenuBarGroup
                    mFontSize: UISettings.textSizeDefault
                    onCheckedChanged:
                    {
                        if (checked === true)
                            colorToolQML = "qrc:/ColorToolFilters.qml"
                    }
                }
                // allow the tool to be dragged around
                // by holding it on the title bar
                MouseArea
                {
                    Layout.fillWidth: true
                    height: colorToolBar.height
                    preventStealing: true
                    drag.target: paletteBox.isEditing ? null : (colorToolBox.dragTarget ? colorToolBox.dragTarget : colorToolBox)
                }
                GenericButton
                {
                    id: closeButton
                    width: height
                    height: parent.height
                    border.color: UISettings.bgMedium
                    useFontawesome: true
                    label: FontAwesome.fa_xmark
                    onClicked: colorToolBox.close()
                }
            }
        }

        Loader
        {
            id: toolLoader
            z: 0
            width: colorToolBox.width
            height: UISettings.bigItemHeight * 3.3
            source: colorToolQML

            onLoaded:
            {
                item.width = width
                item.colorsMask = Qt.binding(function() { return colorToolBox.colorsMask })
                if (item.hasOwnProperty("currentRGB"))
                    item.currentRGB = Qt.binding(function() { return colorToolBox.currentRGB })
                if (item.hasOwnProperty("currentWAUV"))
                    item.currentWAUV = Qt.binding(function() { return colorToolBox.currentWAUV })
                if (item.hasOwnProperty("isPaletteEditing"))
                    item.isPaletteEditing = Qt.binding(function() { return paletteBox.isEditing })
            }

            Connections
            {
                target: toolLoader.item
                ignoreUnknownSignals: true

                function onToolColorChanged(r, g, b, w, a, uv)
                {
                    var strRGB = Helpers.getHTMLColor(r * 255, g * 255, b * 255)
                    var strWAUV = Helpers.getHTMLColor(w * 255, a * 255, uv * 255)
                    paletteBox.updateValue(strRGB + strWAUV.substring(1))

                    if (paletteBox.checked && paletteBox.isPicking)
                    {
                        var rgb = Qt.rgba(r, g, b, 1.0)
                        paletteBox.setColor(rgb)
                    }
                    else
                    {
                        //console.log("MAIN r:"+r+" g:"+g+" b:"+b)
                        //console.log("MAIN w:"+w+" a:"+a+" uv:"+uv)
                        currentRGB = Qt.rgba(r, g, b, 1.0)
                        currentWAUV = Qt.rgba(w, a, uv, 1.0)
                        colorToolBox.toolColorChanged(r, g, b, w, a, uv)
                    }

                    if (paletteBox.isEditing || paletteBox.checked)
                        paletteBox.updatePreview()
                }
                function onReleased()
                {
                    if (closeOnSelect)
                        colorToolBox.visible = false
                }
            }
        }

        PaletteFanningBox
        {
            id: paletteBox
            x: 5
            width: colorToolBox.width - 10
            paletteType: QLCPalette.Color
        }
    } // Column
}
