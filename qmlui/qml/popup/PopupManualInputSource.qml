/*
  Q Light Controller Plus
  PopupManualInputSource.qml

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

CustomPopupDialog
{
    id: popupRoot
    width: mainView.width / 2
    title: qsTr("Manual input source selection")
    standardButtons: Dialog.Cancel | Dialog.Ok

    property var wRef: null
    property int universe
    property int channel

    onOpened:
    {
        channelsTree.model = virtualConsole.inputChannelsModel()
        uniCombo.model = virtualConsole.universeListModel()
    }

    onAccepted:
    {
        if (manualCheck.checked)
        {
            universe = uniCombo.currentValue
            channel = channelSpin.value - 1
        }
        else
        {
            var items = channelsTree.model.selectedItems()
            if (items.length === 0 || items[0].type !== App.ChannelDragItem)
                return
            universe = items[0].nodeID >> 16
            channel = items[0].nodeID & 0x0000FFFF
        }

        virtualConsole.createAndAddInputSource(wRef, universe, channel)
    }

    contentItem:
        GridLayout
        {
            columnSpacing: UISettings.iconSizeMedium

            columns: 2
            rows: 2

            ButtonGroup { id: checkGroup }

            // row 1
            Row
            {
                Layout.columnSpan: 2
                Layout.fillWidth: true
                spacing: 5

                CustomCheckBox
                {
                    id: profileCheck
                    implicitHeight: UISettings.listItemHeight
                    implicitWidth: height
                    checked: true
                    ButtonGroup.group: checkGroup
                }
                RobotoText
                {
                    height: UISettings.listItemHeight
                    Layout.fillWidth: true
                    label: qsTr("Input profiles")
                }
            }

            // row 2
            CustomTreeView
            {
                id: channelsTree
                Layout.columnSpan: 2
                Layout.fillWidth: true
                height: mainView.height * 0.6
                singleSelection: true
                model: null

                onItemActivated: popupRoot.accept()

                Rectangle
                {
                    anchors.fill: parent
                    z: 3
                    color: "black"
                    opacity: 0.6
                    visible: manualCheck.checked
                }
            }

            // row 3
            Row
            {
                Layout.columnSpan: 2
                Layout.fillWidth: true
                spacing: 5

                CustomCheckBox
                {
                    id: manualCheck
                    implicitHeight: UISettings.listItemHeight
                    implicitWidth: height
                    ButtonGroup.group: checkGroup
                }
                RobotoText
                {
                    height: UISettings.listItemHeight
                    Layout.fillWidth: true
                    label: qsTr("Manual selection")
                }
            }

            // row 4
            RobotoText
            {
                height: UISettings.listItemHeight
                label: qsTr("Universe")
            }
            CustomComboBox
            {
                id: uniCombo
                enabled: manualCheck.checked
                Layout.fillWidth: true
                height: UISettings.listItemHeight
            }

            // row 5
            RobotoText
            {
                height: UISettings.listItemHeight
                label: qsTr("Channel")
            }
            CustomSpinBox
            {
                id: channelSpin
                enabled: manualCheck.checked
                Layout.fillWidth: true
                height: UISettings.listItemHeight
                from: 1
                to: 65535
            }
        } // GridLayout
}
