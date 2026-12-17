/*
  Q Light Controller Plus
  VideoEditor.qml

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
import QtQuick.Dialogs
import QtQuick.Controls

import org.qlcplus.classes 1.0
import "."

Rectangle
{
    anchors.fill: parent
    color: "transparent"

    property int functionID: -1
    property var mediaInfo: videoEditor.mediaInfo
    // the 3D surfaces rendering this video
    property var renderSurfaces: View3D.videoSurfaceMap[functionID] || []
    property int selectedSurface: -1

    function selectSurface(itemID)
    {
        selectedSurface = itemID
        View3D.selectVideoSurface(itemID)
    }

    signal requestView(int ID, string qmlSrc, bool back)

    function updateCustomGeometry()
    {
        videoEditor.customGeometry = Qt.rect(geomXSpin.value, geomYSpin.value, geomWSpin.value, geomHSpin.value)
    }

    function updateRotation()
    {
        videoEditor.rotation = Qt.vector3d(rotXSpin.value, rotYSpin.value, rotZSpin.value)
    }

    EditorTopBar
    {
        id: topBar
        text: videoEditor.functionName
        onTextChanged: videoEditor.functionName = text

        onBackClicked:
        {
            var prevID = videoEditor.previousID
            requestView(prevID, functionManager.getEditorResource(prevID), true)
        }
    }

    FileDialog
    {
        id: openVideoDialog
        visible: false

        onAccepted:
        {
            videoEditor.sourceFileName = openVideoDialog.selectedFile
        }
    }

    GridLayout
    {
        id: aeGrid
        y: topBar.height
        width: parent.width

        columns: 2
        columnSpacing: 5
        rowSpacing: 5

        // row 1
        RobotoText
        {
            height: UISettings.iconSizeDefault
            //anchors.verticalCenter: parent.verticalCenter
            label: qsTr("File name")
        }
        RowLayout
        {
            Layout.fillWidth: true
            height: UISettings.iconSizeDefault

            RobotoText
            {
                Layout.fillWidth: true
                fontSize: UISettings.textSizeDefault * 0.8
                labelColor: UISettings.fgLight
                wrapText: true
                label: videoEditor.sourceFileName
            }
            IconButton
            {
                RobotoText { anchors.centerIn: parent; label: "..." }

                onClicked:
                {
                    var i
                    var videoExtList = videoEditor.videoExtensions
                    var picExtList = videoEditor.pictureExtensions
                    var vexts = qsTr("Video files") + " ("
                    for (i = 0; i < videoExtList.length; i++)
                        vexts += videoExtList[i] + " "
                    vexts += ")"
                    var pexts = qsTr("Picture files") + " ("
                    for (i = 0; i < picExtList.length; i++)
                        pexts += picExtList[i] + " "
                    pexts += ")"

                    openVideoDialog.nameFilters = [ vexts, pexts, qsTr("All files") + " (*)" ]
                    openVideoDialog.visible = true
                    openVideoDialog.open()
                }
            }

            IconButton
            {
                faSource: FontAwesome.fa_globe
                faColor: UISettings.fgMain
                tooltip: qsTr("Set a URL")
                onClicked: getUrlDialog.visible = true

                CustomPopupDialog
                {
                    id: getUrlDialog
                    title: qsTr("Enter a URL")
                    onOpened: urlInputBox.selectAndFocus()

                    contentItem:
                        CustomTextEdit
                        {
                            id: urlInputBox
                            implicitWidth: UISettings.bigItemHeight * 3
                            implicitHeight: UISettings.listItemHeight
                            text: "http://"
                        }

                    onAccepted: videoEditor.sourceFileName = urlInputBox.text
                }
            }
        }

        // row 2
        RobotoText { label: qsTr("Duration"); height: UISettings.listItemHeight }
        RobotoText
        {
            height: UISettings.listItemHeight
            Layout.fillWidth: true
            label: mediaInfo && mediaInfo.Duration ? mediaInfo.Duration : ""
            labelColor: UISettings.fgLight
        }

        // row 3
        RobotoText { label: qsTr("Resolution"); height: UISettings.listItemHeight }
        RobotoText
        {
            height: UISettings.listItemHeight
            Layout.fillWidth: true
            label: mediaInfo && mediaInfo.Resolution ? "" + mediaInfo.Resolution.width + "x" + mediaInfo.Resolution.height : ""
            labelColor: UISettings.fgLight
        }

        // row 4
        RobotoText { label: qsTr("Video Codec"); height: UISettings.listItemHeight }
        RobotoText
        {
            height: UISettings.listItemHeight
            Layout.fillWidth: true
            label: mediaInfo && mediaInfo.VideoCodec ? mediaInfo.VideoCodec : ""
            labelColor: UISettings.fgLight
        }

        // row 5
        RobotoText { label: qsTr("Audio Codec"); height: UISettings.listItemHeight }
        RobotoText
        {
            height: UISettings.listItemHeight
            Layout.fillWidth: true
            label: mediaInfo && mediaInfo.AudioCodec ? mediaInfo.AudioCodec : ""
            labelColor: UISettings.fgLight
        }

        // row 6
        RobotoText { label: qsTr("Playback mode"); height: UISettings.listItemHeight }
        RowLayout
        {
            height: UISettings.listItemHeight
            //Layout.fillWidth: true

            ButtonGroup { id: playbackModeGroup }

            CustomCheckBox
            {
                implicitWidth: UISettings.iconSizeMedium
                implicitHeight: implicitWidth
                ButtonGroup.group: playbackModeGroup
                checked: !videoEditor.looped
                onClicked: if (checked) videoEditor.looped = false
            }
            RobotoText
            {
                height: UISettings.listItemHeight
                label: qsTr("Single shot")
            }

            CustomCheckBox
            {
                implicitWidth: UISettings.iconSizeMedium
                implicitHeight: implicitWidth
                ButtonGroup.group: playbackModeGroup
                checked: videoEditor.looped
                onClicked: if (checked) videoEditor.looped = true
            }
            RobotoText
            {
                height: UISettings.listItemHeight
                label: qsTr("Looped")
            }
        }

        // row 7
        RobotoText { label: qsTr("Output screen"); height: UISettings.listItemHeight }
        CustomComboBox
        {
            id: screenCombo
            height: UISettings.listItemHeight
            Layout.fillWidth: true
            textRole: ""
            model: videoEditor.screenList
            currentIndex: videoEditor.screenIndex
            onCurrentIndexChanged: videoEditor.screenIndex = currentIndex
        }

        // row 8
        RobotoText { label: qsTr("Output mode"); height: UISettings.listItemHeight }
        RowLayout
        {
            height: UISettings.listItemHeight

            ButtonGroup { id: outputModeGroup }

            CustomCheckBox
            {
                implicitWidth: UISettings.iconSizeMedium
                implicitHeight: implicitWidth
                ButtonGroup.group: outputModeGroup
                checked: !videoEditor.fullscreen
                onClicked: if (checked) videoEditor.fullscreen = false
            }
            RobotoText
            {
                height: UISettings.listItemHeight
                label: qsTr("Windowed")
            }

            CustomCheckBox
            {
                implicitWidth: UISettings.iconSizeMedium
                implicitHeight: implicitWidth
                ButtonGroup.group: outputModeGroup
                checked: videoEditor.fullscreen
                onClicked: if (checked) videoEditor.fullscreen = true
            }
            RobotoText
            {
                height: UISettings.listItemHeight
                label: qsTr("Fullscreen")
            }
        }

        // row 9
        RobotoText { label: qsTr("Geometry"); height: UISettings.listItemHeight }
        RowLayout
        {
            height: UISettings.listItemHeight

            ButtonGroup { id: geometryGroup }

            CustomCheckBox
            {
                implicitWidth: UISettings.iconSizeMedium
                implicitHeight: implicitWidth
                ButtonGroup.group: geometryGroup
                checked: videoEditor.customGeometry.width == 0 && videoEditor.customGeometry.height == 0
                onToggled:
                {
                    if (checked)
                        videoEditor.customGeometry = Qt.rect(0, 0, 0, 0)
                }
            }
            RobotoText
            {
                height: UISettings.listItemHeight
                label: qsTr("Original")
            }

            CustomCheckBox
            {
                id: custGeomCheck
                implicitWidth: UISettings.iconSizeMedium
                implicitHeight: implicitWidth
                ButtonGroup.group: geometryGroup
                checked: videoEditor.customGeometry.width != 0 && videoEditor.customGeometry.height != 0
                onToggled:
                {
                    if (checked)
                    {
                        if (!mediaInfo || !mediaInfo.Resolution)
                            return

                        geomXSpin.value = 0
                        geomYSpin.value = 0
                        geomWSpin.value = mediaInfo.Resolution.width
                        geomHSpin.value = mediaInfo.Resolution.height
                    }
                }
            }
            RobotoText
            {
                height: UISettings.listItemHeight
                label: qsTr("Custom")
            }
        }

        // row 10
        RobotoText
        {
            visible: custGeomCheck.checked
            height: UISettings.listItemHeight
            label: qsTr("Position");
        }
        RowLayout
        {
            visible: custGeomCheck.checked
            height: UISettings.listItemHeight
            Layout.fillWidth: true
            spacing: 5

            RobotoText { label: "X" }
            CustomSpinBox
            {
                id: geomXSpin
                Layout.fillWidth: true
                from: 0
                to: 99999
                value: videoEditor.customGeometry.x
                onValueModified: updateCustomGeometry()
            }
            RobotoText { label: "Y" }
            CustomSpinBox
            {
                id: geomYSpin
                Layout.fillWidth: true
                from: 0
                to: 99999
                value: videoEditor.customGeometry.y
                onValueModified: updateCustomGeometry()
            }
        }

        // row 11
        RobotoText
        {
            visible: custGeomCheck.checked
            height: UISettings.listItemHeight
            label: qsTr("Size");
        }
        RowLayout
        {
            visible: custGeomCheck.checked
            height: UISettings.listItemHeight
            Layout.fillWidth: true
            spacing: 5

            RobotoText { label: qsTr("W") }
            CustomSpinBox
            {
                id: geomWSpin
                Layout.fillWidth: true
                from: 0
                to: 99999
                value: videoEditor.customGeometry.width
                onValueModified: updateCustomGeometry()
            }
            RobotoText { label: qsTr("H") }
            CustomSpinBox
            {
                id: geomHSpin
                Layout.fillWidth: true
                from: 0
                to: 99999
                value: videoEditor.customGeometry.height
                onValueModified: updateCustomGeometry()
            }
        }

        // row 12
        RobotoText
        {
            height: UISettings.listItemHeight
            label: qsTr("Rotation");
        }
        RowLayout
        {
            height: UISettings.listItemHeight
            spacing: 5
            Layout.fillWidth: true

            RobotoText { label: qsTr("X") }
            CustomSpinBox
            {
                id: rotXSpin
                Layout.fillWidth: true
                from: -360
                to: 360
                suffix: "°"
                value: videoEditor.rotation.x
                onValueModified: updateRotation()
            }
            RobotoText { label: qsTr("Y") }
            CustomSpinBox
            {
                id: rotYSpin
                Layout.fillWidth: true
                from: -360
                to: 360
                suffix: "°"
                value: videoEditor.rotation.y
                onValueModified: updateRotation()
            }
            RobotoText { label: qsTr("Z") }
            CustomSpinBox
            {
                id: rotZSpin
                Layout.fillWidth: true
                from: -360
                to: 360
                suffix: "°"
                value: videoEditor.rotation.z
                onValueModified: updateRotation()
            }
        }

        // row 13
        RobotoText
        {
            height: UISettings.listItemHeight
            label: qsTr("Layer");
        }
        CustomSpinBox
        {
            id: layerSpin
            Layout.fillWidth: true
            from: 1
            to: 100
            value: videoEditor.layer
            onValueModified: videoEditor.layer = value
        }

        // row 14
        RobotoText
        {
            height: UISettings.listItemHeight
            label: qsTr("3D surfaces")
        }
        RowLayout
        {
            height: UISettings.listItemHeight
            Layout.fillWidth: true

            IconButton
            {
                faSource: FontAwesome.fa_plus
                faColor: "limegreen"
                tooltip: qsTr("Add a surface to the 3D view, to render videos on it")
                onClicked: selectSurface(View3D.createVideoSurface())
            }
            IconButton
            {
                enabled: selectedSurface >= 0
                faSource: FontAwesome.fa_minus
                faColor: "crimson"
                tooltip: qsTr("Remove the selected surface from the 3D view")
                onClicked:
                {
                    View3D.removeVideoSurface(selectedSurface)
                    selectedSurface = -1
                }
            }
            Item { Layout.fillWidth: true }
        }

        // row 15
        ColumnLayout
        {
            id: surfacesBox
            Layout.columnSpan: 2
            Layout.fillWidth: true
            spacing: 0
            visible: surfaceList.count > 0

            // controls are shorter than the rows, so the selection frames them
            property real controlHeight: UISettings.listItemHeight * 0.8
            property real sizeColumnWidth: UISettings.bigItemHeight * 1.2

            Rectangle
            {
                Layout.fillWidth: true
                implicitHeight: UISettings.listItemHeight
                color: UISettings.sectionHeader

                RowLayout
                {
                    anchors.fill: parent
                    anchors.leftMargin: 4
                    anchors.rightMargin: 4
                    spacing: 5

                    RobotoText
                    {
                        Layout.preferredWidth: surfacesBox.controlHeight
                        label: ""
                    }
                    RobotoText
                    {
                        Layout.fillWidth: true
                        label: qsTr("Name")
                    }
                    RobotoText
                    {
                        Layout.preferredWidth: surfacesBox.sizeColumnWidth
                        label: qsTr("Width (mm)")
                    }
                    RobotoText
                    {
                        Layout.preferredWidth: surfacesBox.sizeColumnWidth
                        label: qsTr("Height (mm)")
                    }
                }
            }

            ListView
            {
                id: surfaceList
                Layout.fillWidth: true
                implicitHeight: count * UISettings.listItemHeight
                interactive: false
                model: View3D.videoSurfaces

                property real controlHeight: surfacesBox.controlHeight
                property real sizeColumnWidth: surfacesBox.sizeColumnWidth

                delegate:
                    Rectangle
                    {
                        width: surfaceList.width
                        height: UISettings.listItemHeight
                        color: modelData.id === selectedSurface ? UISettings.highlight : "transparent"

                        MouseArea
                        {
                            anchors.fill: parent
                            onClicked: selectSurface(modelData.id)
                        }

                        RowLayout
                        {
                            anchors.fill: parent
                            anchors.leftMargin: 4
                            anchors.rightMargin: 4
                            spacing: 5

                            CustomCheckBox
                            {
                                Layout.preferredWidth: surfaceList.controlHeight
                                Layout.preferredHeight: surfaceList.controlHeight
                                implicitWidth: surfaceList.controlHeight
                                implicitHeight: surfaceList.controlHeight
                                tooltip: qsTr("Render this video on the surface")
                                checked: renderSurfaces.indexOf(modelData.id) >= 0
                                onClicked: View3D.setVideoSurfaceEnabled(functionID, modelData.id, checked)
                            }
                            RobotoText
                            {
                                Layout.fillWidth: true
                                height: UISettings.listItemHeight
                                label: modelData.name
                            }
                            CustomSpinBox
                            {
                                id: surfaceWSpin
                                Layout.preferredWidth: surfaceList.sizeColumnWidth
                                Layout.preferredHeight: surfaceList.controlHeight
                                from: 10
                                to: 100000
                                value: modelData.width
                                onValueModified: View3D.setVideoSurfaceSize(modelData.id, value, surfaceHSpin.value)
                            }
                            CustomSpinBox
                            {
                                id: surfaceHSpin
                                Layout.preferredWidth: surfaceList.sizeColumnWidth
                                Layout.preferredHeight: surfaceList.controlHeight
                                from: 10
                                to: 100000
                                value: modelData.height
                                onValueModified: View3D.setVideoSurfaceSize(modelData.id, surfaceWSpin.value, value)
                            }
                        }
                    }
            }
        }
    }
}
