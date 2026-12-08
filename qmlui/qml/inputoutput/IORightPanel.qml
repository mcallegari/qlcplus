/*
  Q Light Controller Plus
  IORightPanel.qml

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

SidePanel
{
    id: rightSidePanel

    property int universeIndex
    property bool showAudioButton: false
    property bool showPluginsButton: false

    onUniverseIndexChanged:
    {
        if (isOpen == true)
        {
            var tmpSource = loaderSource
            loaderSource = ""
            loaderSource = tmpSource
        }
    }

    onContentLoaded: (item, ID) =>
    {
        item.universeIndex = universeIndex
        item.loadSources(false)
    }

    Rectangle
    {
        width: collapseWidth
        height: parent.height
        color: "transparent"
        z: 2

        ColumnLayout
        {
            anchors.horizontalCenter: parent.horizontalCenter
            height: parent.height
            width: iconSize
            spacing: 3

            ButtonGroup { id: iorButtonsGroup }

            IconButton
            {
                id: audioOutputButton
                z: 2
                visible: showAudioButton
                width: iconSize
                height: iconSize
                ButtonGroup.group: iorButtonsGroup
                imgSource: "qrc:/audiocard.svg"
                tooltip: qsTr("Show the audio output sources")
                onClicked:
                {
                    checked = !checked
                    if (checked === true)
                        loaderSource = "qrc:/AudioCardsList.qml"
                    animatePanel(checked)
                }
            }

            IconButton
            {
                id: uniOutputButton
                z: 2
                visible: showPluginsButton
                width: iconSize
                height: iconSize
                ButtonGroup.group: iorButtonsGroup
                imgSource: "qrc:/inputoutput.svg"
                tooltip: qsTr("Show the universe output sources")
                onClicked:
                {
                    checked = !checked
                    if (checked === true)
                        loaderSource = "qrc:/PluginsList.qml"
                    animatePanel(checked)
                }
            }

            IconButton
            {
                z: 2
                visible: showPluginsButton
                width: iconSize
                height: iconSize
                faSource: FontAwesome.fa_arrows_rotate
                faColor: UISettings.fgMain
                tooltip: qsTr("Rescan the input/output devices")
                onClicked:
                {
                    ioManager.rescanDevices()
                    // reload the open sources lists
                    for (const panel of [leftPanel, rightSidePanel])
                    {
                        if (panel.isOpen)
                        {
                            const tmpSource = panel.loaderSource
                            panel.loaderSource = ""
                            panel.loaderSource = tmpSource
                        }
                    }
                }
            }

            IconButton
            {
                faSource: checked ? FontAwesome.fa_eye_slash : FontAwesome.fa_eye
                faColor: UISettings.fgMain
                bgColor: "green"
                checkedColor: "red"
                checkable: true
                checked: ioManager.blackout
                tooltip: qsTr("Enable/Disable blackout on all the output patches")
                onToggled: ioManager.blackout = checked
            }

            IconButton
            {
                id: outputConfigureButton
                z: 2
                visible: ioManager.outputCanConfigure
                width: iconSize
                height: iconSize
                imgSource: "qrc:/configure.svg"
                tooltip: qsTr("Open the plugin configuration")
                onClicked: ioManager.configurePlugin(false)
            }

            IconButton
            {
                id: audioOutputConfigureButton
                z: 2
                visible: showAudioButton
                width: iconSize
                height: iconSize
                imgSource: "qrc:/configure.svg"
                tooltip: qsTr("Open the audio output configuration")
                onClicked: ioMgrContainer.showAudioConfiguration(false)
            }

            /* filler object */
            Rectangle
            {
                Layout.fillHeight: true
                width: iconSize
                color: "transparent"
            }

            IconButton
            {
                z: 2
                width: iconSize
                height: iconSize
                faSource: FontAwesome.fa_plus
                faColor: "limegreen"
                tooltip: qsTr("Add a new universe")
                onClicked: ioManager.addUniverse()
            }

            IconButton
            {
                z: 2
                visible: ioManager.selectedIndex === ioManager.universeNames.length - 1
                width: iconSize
                height: iconSize
                faSource: FontAwesome.fa_minus
                faColor: "crimson"
                tooltip: qsTr("Remove the selected universe")
                onClicked: ioManager.removeLastUniverse()
            }
        }
    }
}

