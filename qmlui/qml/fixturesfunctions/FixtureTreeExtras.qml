/*
  Q Light Controller Plus
  FixtureTreeExtras.qml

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
import "."

/** The right side of the rows of a fixture tree. To be used as the
  * trailingDelegate of a CustomTreeView.
  * It displays the DMX address of fixtures or, when editing,
  * the properties of fixtures and channels */
Row
{
    id: extrasRoot
    height: UISettings.listItemHeight

    /** Display the controls to edit the fixtures/channels properties */
    property bool editing: false

    readonly property int nodeType: parent ? parent.nodeType : 0
    readonly property var nodeID: parent ? parent.nodeID : 0
    readonly property string nodeLabel: parent ? parent.nodeLabel : ""
    readonly property var nodeData: parent && parent.nodeData ? parent.nodeData : ({})

    /** The selected mode cannot be used, since it overlaps another fixture */
    signal modeRejected(string name, string mode)

    Text
    {
        visible: extrasRoot.nodeData.linkedIndex > 0
        height: parent.height
        width: height
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        color: UISettings.fgMain
        font.family: UISettings.fontAwesomeFontName
        font.pixelSize: height * 0.6
        text: FontAwesome.fa_link
    }

    // DMX address range
    RobotoText
    {
        visible: !extrasRoot.editing && label !== ""
        height: parent.height
        rightMargin: 4
        label: extrasRoot.nodeData.address || ""
    }

    // Rows are recycled while scrolling, so the controls below
    // are created only for the type of item that needs them
    Loader
    {
        height: parent.height
        sourceComponent: !extrasRoot.editing ? null :
                         extrasRoot.nodeType === App.FixtureDragItem ? fixtureProperties :
                         extrasRoot.nodeType === App.ChannelDragItem ? channelProperties : null
    }

    component Divider: Rectangle { width: 1; height: extrasRoot.height }

    component FlagButton: IconButton
    {
        property int flag
        /** The flag is set when the button is not checked */
        property bool inverted: false
        readonly property int flags: extrasRoot.nodeData.flags || 0

        height: extrasRoot.height - 2
        width: height
        border.width: 0
        faColor: checked ? "#00FF00" : UISettings.fgMedium
        bgColor: "transparent"
        checkedColor: "transparent"
        checkable: true
        checked: ((flags & flag) !== 0) !== inverted
        onToggled: fixtureManager.setItemRoleData(extrasRoot.nodeID, -1, "flags", flags ^ flag)
    }

    Component
    {
        id: fixtureProperties

        Row
        {
            Divider { }

            CustomComboBox
            {
                id: modesCombo
                width: UISettings.chPropsModesWidth
                height: extrasRoot.height - 1
                textRole: ""
                model: null

                property var fixtureItem: extrasRoot.nodeID

                // set both together, as changing the modes resets the index
                function update()
                {
                    model = fixtureManager.fixtureModes(fixtureItem)
                    currentIndex = fixtureManager.fixtureModeIndex(fixtureItem)
                }

                Component.onCompleted: update()
                onFixtureItemChanged: update()

                onActivated: (index) =>
                {
                    if (fixtureManager.setFixtureModeIndex(fixtureItem, index) === false)
                    {
                        extrasRoot.modeRejected(extrasRoot.nodeLabel, currentText)
                        update()
                    }
                }
            }

            Divider { }

            Row
            {
                width: UISettings.chPropsFlagsWidth
                spacing: 2

                FlagButton
                {
                    flag: MonitorProperties.HiddenFlag
                    inverted: true
                    faSource: checked ? FontAwesome.fa_eye : FontAwesome.fa_eye_slash
                    tooltip: qsTr("Show/Hide this fixture")
                }
                FlagButton
                {
                    flag: MonitorProperties.LockedFlag
                    faSource: checked ? FontAwesome.fa_lock : FontAwesome.fa_lock_open
                    tooltip: qsTr("Lock/Unlock position")
                }
                FlagButton
                {
                    flag: MonitorProperties.InvertedPanFlag
                    faSource: FontAwesome.fa_arrows_left_right
                    tooltip: qsTr("Invert Pan")
                }
                FlagButton
                {
                    flag: MonitorProperties.InvertedTiltFlag
                    faSource: FontAwesome.fa_arrows_up_down
                    tooltip: qsTr("Invert Tilt")
                }
            }

            // empty channel columns
            Divider { }
            Item { width: UISettings.chPropsCanFadeWidth; height: 1 }
            Divider { }
            Item { width: UISettings.chPropsPrecedenceWidth; height: 1 }
            Divider { }
            Item { width: UISettings.chPropsModifierWidth; height: 1 }
        }
    }

    Component
    {
        id: channelProperties

        Row
        {
            id: channelRow
            readonly property int chIdx: extrasRoot.nodeData.chIdx || 0

            // empty flags column
            Divider { }
            Item { width: UISettings.chPropsFlagsWidth; height: 1 }
            Divider { }

            // can fade
            Item
            {
                width: UISettings.chPropsCanFadeWidth
                height: extrasRoot.height

                CustomCheckBox
                {
                    anchors.centerIn: parent
                    implicitHeight: extrasRoot.height - 2
                    implicitWidth: implicitHeight
                    checked: extrasRoot.nodeData.canFade === true
                    onToggled: fixtureManager.setItemRoleData(extrasRoot.nodeID, channelRow.chIdx, "canFade", checked)
                }
            }

            Divider { }

            CustomComboBox
            {
                width: UISettings.chPropsPrecedenceWidth
                height: extrasRoot.height - 1
                model: [
                    { mLabel: qsTr("Auto (HTP)"), mValue: FixtureManager.AutoHTP },
                    { mLabel: qsTr("Auto (LTP)"), mValue: FixtureManager.AutoLTP },
                    { mLabel: qsTr("Forced HTP"), mValue: FixtureManager.ForcedHTP },
                    { mLabel: qsTr("Forced LTP"), mValue: FixtureManager.ForcedLTP }
                ]

                // not a binding, since it would be lost when the user picks another value
                property var rowData: extrasRoot.nodeData
                onRowDataChanged:
                {
                    if (rowData.precedence !== undefined)
                        currValue = rowData.precedence
                }

                onActivated: fixtureManager.setItemRoleData(extrasRoot.nodeID, channelRow.chIdx, "precedence", currValue)
            }

            Divider { }

            // modifier
            Button
            {
                id: cmBtn
                width: UISettings.chPropsModifierWidth
                height: extrasRoot.height - 1
                padding: 0
                text: extrasRoot.nodeData.modifier || "..."
                hoverEnabled: true

                ToolTip.delay: 1000
                ToolTip.timeout: 5000
                ToolTip.visible: hovered
                ToolTip.text: text

                onClicked: fixtureManager.showModifierEditor(extrasRoot.nodeID, channelRow.chIdx)

                contentItem:
                    Text
                    {
                        text: cmBtn.text
                        color: UISettings.fgMain
                        font.family: UISettings.robotoFontName
                        font.pixelSize: UISettings.textSizeDefault
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                        elide: Text.ElideRight
                    }

                background:
                    Rectangle
                    {
                        border.width: 2
                        border.color: UISettings.bgStrong
                        color: cmBtn.hovered ? (cmBtn.down ? UISettings.highlightPressed : UISettings.highlight) : UISettings.bgControl
                    }
            }
        }
    }
}
