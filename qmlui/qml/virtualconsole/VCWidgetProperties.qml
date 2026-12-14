/*
  Q Light Controller Plus
  VCWidgetProperties.qml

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
    id: wPropsRoot
    anchors.fill: parent
    color: "transparent"

    property VCWidget wObj: virtualConsole.selectedWidget
    property int selectedWidgetsCount: virtualConsole.selectedWidgetsCount
    property bool presetsTabVisible: wObj && selectedWidgetsCount < 2 && wObj.supportsPresets
    property int tabsCount: presetsTabVisible ? 3 : 2

    //Component.onCompleted: wObj = Qt.binding(function() { return virtualConsole.selectedWidget })
    Component.onDestruction: virtualConsole.resetWidgetSelection()

    onWObjChanged:
    {
        wPropsLoader.active = false
        wPropsLoader.source = wObj ? wObj.propertiesResource : ""
        wPropsLoader.active = true
        if (sideLoader.visible)
            rightSidePanel.width -= sideLoader.width
        sideLoader.source = ""
        sideLoader.visible = false
        if (!presetsTabVisible && presetsView.checked)
            settingsView.checked = true
    }

    onSelectedWidgetsCountChanged:
    {
        if (selectedWidgetsCount > 1)
            wPropsLoader.source = ""
        else
            wPropsLoader.source = wObj ? wObj.propertiesResource : ""
        if (!presetsTabVisible && presetsView.checked)
            settingsView.checked = true
    }

    ColorTool
    {
        id: bgColTool
        parent: mainView
        x: rightSidePanel.x - width
        y: 100
        visible: false
        useFixtureColors: false
        showPalette: false

        onVisibleChanged: if (visible) currentRGB = wObj ? wObj.backgroundColor : "black"
        onToolColorChanged:
            function(r, g, b, w, a, uv)
            {
                if(wObj && selectedWidgetsCount < 2)
                    wObj.backgroundColor = Qt.rgba(r, g, b, 1.0)
                else
                    virtualConsole.setWidgetsBackgroundColor(Qt.rgba(r, g, b, 1.0))
            }
        onClose: visible = false
    }

    ColorTool
    {
        id: fgColTool
        parent: mainView
        x: rightSidePanel.x - width
        y: 100
        visible: false
        useFixtureColors: false
        showPalette: false

        onVisibleChanged: if (visible) currentRGB = wObj ? wObj.foregroundColor : "black"
        onToolColorChanged:
            function(r, g, b, w, a, uv)
            {
                if(wObj && selectedWidgetsCount < 2)
                    wObj.foregroundColor = Qt.rgba(r, g, b, 1.0)
                else
                    virtualConsole.setWidgetsForegroundColor(Qt.rgba(r, g, b, 1.0))
            }
        onClose: visible = false
    }

    SplitView
    {
        anchors.fill: parent

        handle: Rectangle
        {
            implicitWidth: screenPixelDensity * UISettings.scalingFactor * 0.9
            color: SplitHandle.hovered || SplitHandle.pressed ? UISettings.highlight : UISettings.bgLighter
        }

        Loader
        {
            id: sideLoader
            width: UISettings.sidePanelWidth
            SplitView.preferredWidth: UISettings.sidePanelWidth
            visible: false
            height: wPropsRoot.height
            source: ""

            property var modelProvider: null

            onLoaded:
            {
                if (modelProvider && item.hasOwnProperty('modelProvider'))
                    item.modelProvider = modelProvider
                if (item.hasOwnProperty('allowEditing'))
                    item.allowEditing = false
            }

            Rectangle
            {
                z: 1
                width: 2
                height: parent.height
                x: parent.width - 2
                color: UISettings.bgLighter
            }
        }

        Rectangle
        {
            SplitView.fillWidth: true
            height: wPropsRoot.height
            color: "transparent"

            RobotoText
            {
                visible: wObj ? false : true
                anchors.centerIn: parent
                label: qsTr("Select a widget first")
            }

            Flickable
            {
              id: propsFlickable
              anchors.fill: parent
              boundsBehavior: Flickable.StopAtBounds
              contentHeight: propsContentsColumn.height

              Column
              {
                id: propsContentsColumn
                width: parent.width - (wpBar.visible ? wpBar.width : 0)
                spacing: 5

                Rectangle
                {
                    id: selectToolBar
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

                    MenuBarEntry
                    {
                        id: settingsView
                        width: parent.width / tabsCount
                        entryText: qsTr("Settings")
                        checked: true
                        autoExclusive: true
                        checkedColor: UISettings.toolbarSelectionSub
                        bgGradient: cBarGradient
                        mFontSize: UISettings.textSizeDefault
                    }

                    MenuBarEntry
                    {
                        id: presetsView
                        visible: presetsTabVisible
                        width: parent.width / tabsCount
                        anchors.left: settingsView.right
                        entryText: qsTr("Presets")
                        autoExclusive: true
                        checkedColor: UISettings.toolbarSelectionSub
                        bgGradient: cBarGradient
                        mFontSize: UISettings.textSizeDefault
                    }

                    MenuBarEntry
                    {
                        id: controlsView
                        width: parent.width / tabsCount
                        anchors.left: presetsTabVisible ? presetsView.right : settingsView.right
                        entryText: qsTr("External controls")
                        autoExclusive: true
                        checkedColor: UISettings.toolbarSelectionSub
                        bgGradient: cBarGradient
                        mFontSize: UISettings.textSizeDefault
                    }
                }

                SectionBox
                {
                    id: commonProps
                    width: parent.width
                    visible: settingsView.checked ? true : false
                    sectionLabel: qsTr("Basic properties")

                    sectionContents:
                      GridLayout
                      {
                        id: cPropsGrid
                        width: parent.width
                        columns: 2
                        columnSpacing: 5
                        rowSpacing: 4

                        // row 1
                        RobotoText
                        {
                            height: UISettings.listItemHeight
                            label: qsTr("Label")
                        }
                        CustomTextEdit
                        {
                            Layout.fillWidth: true
                            height: UISettings.listItemHeight
                            //color: UISettings.bgMedium
                            text: wObj ? wObj.caption : ""

                            onTextEdited:
                            {
                                if (!wObj)
                                    return

                                if (selectedWidgetsCount < 2)
                                    wObj.caption = text
                                else
                                    virtualConsole.setWidgetsCaption(text)
                            }
                        }

                        // row 2
                        RobotoText
                        {
                            height: UISettings.listItemHeight
                            label: qsTr("Background color")
                        }
                        Rectangle
                        {
                            Layout.fillWidth: true
                            height: UISettings.listItemHeight
                            color: wObj ? wObj.backgroundColor : "black"

                            MouseArea
                            {
                                anchors.fill: parent
                                onClicked:
                                {
                                    fgColTool.visible = false
                                    bgColTool.visible = !bgColTool.visible
                                }
                            }
                        }

                        // row 3
                        RobotoText
                        {
                            height: UISettings.listItemHeight
                            label: qsTr("Foreground color")
                        }
                        Rectangle
                        {
                            Layout.fillWidth: true
                            height: UISettings.listItemHeight
                            color: wObj ? wObj.foregroundColor : "black"

                            MouseArea
                            {
                                anchors.fill: parent
                                onClicked:
                                {
                                    bgColTool.visible = false
                                    fgColTool.visible = !fgColTool.visible
                                }
                            }
                        }

                        // row 4
                        RobotoText
                        {
                            height: UISettings.listItemHeight
                            label: qsTr("Font")
                        }

                        Rectangle
                        {
                            Layout.fillWidth: true
                            height: UISettings.listItemHeight
                            color: "transparent"

                            Text
                            {
                                anchors.fill: parent
                                font.family: wObj ? wObj.font.family : ""
                                font.bold: wObj ? wObj.font.bold : false
                                font.italic: wObj ? wObj.font.italic : false
                                font.pixelSize: UISettings.textSizeDefault * 0.8
                                text: wObj ? wObj.font.family : ""
                                color: "white"
                                verticalAlignment: Text.AlignVCenter
                            }

                            IconButton
                            {
                                width: UISettings.iconSizeMedium
                                height: width
                                anchors.right: parent.right
                                faSource: FontAwesome.fa_font
                                faColor: "lightcyan"

                                onClicked:
                                {
                                    // assign once (no binding) to avoid a loop with onSelectedFontChanged
                                    fontDialog.selectedFont = wObj ? wObj.font : Qt.font({ family: UISettings.robotoFontName })
                                    fontDialog.visible = true
                                }

                                FontDialog
                                {
                                    id: fontDialog
                                    title: qsTr("Please choose a font")
                                    visible: false

                                    function applyFont(font)
                                    {
                                        if (wObj && selectedWidgetsCount < 2)
                                            wObj.font = font
                                        else
                                            virtualConsole.setWidgetsFont(font)
                                    }

                                    // macOS native dialog has no OK/Cancel buttons, so apply changes live
                                    onSelectedFontChanged: if (visible) applyFont(selectedFont)
                                    onAccepted: applyFont(selectedFont)
                                }
                            }
                        }

                        // row 5
                        RobotoText
                        {
                            height: UISettings.listItemHeight
                            label: qsTr("Background image")
                        }

                        Rectangle
                        {
                            Layout.fillWidth: true
                            height: UISettings.listItemHeight
                            color: "transparent"

                            RobotoText
                            {
                                width: parent.width - imgButton.width - 5
                                height: parent.height
                                label: wObj ? wObj.backgroundImage : ""
                                fontSize: UISettings.textSizeDefault * 0.8
                            }

                            IconButton
                            {
                                id: imgButton
                                width: UISettings.iconSizeMedium
                                height: width
                                anchors.right: parent.right
                                faSource: FontAwesome.fa_image
                                faColor: "lightyellow"
                                tooltip: qsTr("Set a custom background")

                                onClicked: fileDialog.visible = true

                                FileDialog
                                {
                                    id: fileDialog
                                    visible: false
                                    title: qsTr("Select an image")
                                    nameFilters: [ "Image files (*.png *.bmp *.jpg *.jpeg *.gif *.svg)", "All files (*)" ]

                                    onAccepted:
                                    {
                                        if(wObj && selectedWidgetsCount < 2)
                                            wObj.backgroundImage = fileDialog.selectedFile
                                        else
                                            virtualConsole.setWidgetsBackgroundImage(fileDialog.selectedFile)
                                    }
                                }
                            }
                        }

                        // row 6
                        RobotoText
                        {
                            height: UISettings.listItemHeight
                            label: qsTr("Z-Index")
                            visible: selectedWidgetsCount < 2
                        }

                        CustomSpinBox
                        {
                            Layout.fillWidth: true
                            height: UISettings.listItemHeight
                            from: 0
                            to: 1000
                            value: wObj ? wObj.zIndex : 0
                            visible: selectedWidgetsCount < 2

                            onValueChanged: if (wObj) wObj.zIndex = value
                        }

                        // row 7
                        RobotoText
                        {
                            visible: selectedWidgetsCount > 1 ? true : false
                            label: qsTr("Alignment")
                        }

                        Row
                        {
                            Layout.fillWidth: true
                            visible: selectedWidgetsCount > 1 ? true: false

                            IconButton
                            {
                                id: alignLeftBtn
                                width: UISettings.iconSizeDefault
                                height: width
                                bgColor: UISettings.bgLighter
                                imgSource: "qrc:/align-left.svg"
                                tooltip: qsTr("Align the selected widgets to the left")
                                onClicked: virtualConsole.setWidgetsAlignment(wObj, Qt.AlignLeft)
                            }
                            IconButton
                            {
                                id: alignRightBtn
                                width: UISettings.iconSizeDefault
                                height: width
                                bgColor: UISettings.bgLighter
                                imgSource: "qrc:/align-right.svg"
                                tooltip: qsTr("Align the selected widgets to the right")
                                onClicked: virtualConsole.setWidgetsAlignment(wObj, Qt.AlignRight)
                            }
                            IconButton
                            {
                                id: alignTopBtn
                                width: UISettings.iconSizeDefault
                                height: width
                                bgColor: UISettings.bgLighter
                                imgSource: "qrc:/align-top.svg"
                                tooltip: qsTr("Align the selected widgets to the top")
                                onClicked: virtualConsole.setWidgetsAlignment(wObj, Qt.AlignTop)
                            }
                            IconButton
                            {
                                id: alignBottomBtn
                                width: UISettings.iconSizeDefault
                                height: width
                                bgColor: UISettings.bgLighter
                                imgSource: "qrc:/align-bottom.svg"
                                tooltip: qsTr("Align the selected widgets to the bottom")
                                onClicked: virtualConsole.setWidgetsAlignment(wObj, Qt.AlignBottom)
                            }
                        }

                        // row 8
                        RobotoText
                        {
                            visible: selectedWidgetsCount > 2 ? true : false
                            label: qsTr("Distribution")
                        }

                        Row
                        {
                            Layout.fillWidth: true
                            visible: selectedWidgetsCount > 2 ? true : false

                            IconButton
                            {
                                id: distributeXBtn
                                width: UISettings.iconSizeDefault
                                height: width
                                bgColor: UISettings.bgLighter
                                imgSource: "qrc:/distribute-x.svg"
                                tooltip: qsTr("Equally distribute horizontally the selected widgets")
                                onClicked: virtualConsole.setWidgetsDistribution(Qt.Horizontal)
                            }
                            IconButton
                            {
                                id: distributeYBtn
                                width: UISettings.iconSizeDefault
                                height: width
                                bgColor: UISettings.bgLighter
                                imgSource: "qrc:/distribute-y.svg"
                                tooltip: qsTr("Equally distribute vertically the selected widgets")
                                onClicked: virtualConsole.setWidgetsDistribution(Qt.Vertical)
                            }
                        }
                     } // GridLayout
                } // SectionBox

                Loader
                {
                    id: wPropsLoader
                    width: parent.width
                    visible: settingsView.checked ? true : false
                    //source: wObj && virtualConsole.selectedWidgetsCount < 2 ? wObj.propertiesResource : ""

                    onLoaded: item.widgetRef = wObj
                }

                Loader
                {
                    id: presetsLoader
                    width: parent.width
                    visible: presetsView.checked ? true : false
                    source: (wObj && presetsTabVisible) ? wObj.presetsResource : ""

                    onLoaded:
                    {
                        if (item.hasOwnProperty('widgetRef'))
                            item.widgetRef = wObj
                    }
                }

                SectionBox
                {
                    width: parent.width
                    visible: controlsView.checked ? true : false
                    sectionLabel: qsTr("External Controls")
                    //isExpanded: false

                    sectionContents:
                        ExternalControls
                        {
                            width: parent.width
                            objRef: wObj
                        }
                }
              } // end of properties column
              ScrollBar.vertical: CustomScrollBar { id: wpBar }
            } // end of flickable
        } // end of Rectangle
    } // end of SplitView
}
