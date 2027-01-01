/*
  Q Light Controller Plus
  PopupImportProject.qml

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
    width: mainView.width * 0.75
    height: mainView.height * 0.75
    title: qsTr("Import from project")
    standardButtons: Dialog.Cancel | Dialog.Apply
    onVisibleChanged: mainView.setDimScreen(visible)

    onClicked: (role) =>
    {
        if (role === Dialog.Cancel)
            qlcplus.cancelImport()
        else if (role === Dialog.Apply)
            qlcplus.importFromWorkspace()

        close()
    }

    contentItem:
        GridLayout
        {
            columnSpacing: UISettings.iconSizeMedium

            columns: 2
            rows: 2

            // row 1
            RobotoText
            {
                label: qsTr("Fixtures")
            }
            RobotoText
            {
                label: qsTr("Functions")
            }

            // row 2
            Rectangle
            {
                Layout.fillWidth: true
                height: UISettings.iconSizeMedium
                z: 5
                color: UISettings.bgMedium
                radius: 5
                border.width: 2
                border.color: UISettings.borderColorDark

                Text
                {
                    id: fxSearchIcon
                    x: 6
                    width: height
                    height: parent.height - 6
                    anchors.verticalCenter: parent.verticalCenter
                    color: "gray"
                    font.family: UISettings.fontAwesomeFontName
                    font.pixelSize: height - 6
                    text: FontAwesome.fa_magnifying_glass
                }

                TextInput
                {
                    id: fxSearchInput
                    x: fxSearchIcon.width + 14
                    y: 3
                    height: parent.height - 6
                    width: parent.width - x - height - 6
                    color: UISettings.fgMain
                    Component.onCompleted: text = importManager.fixtureSearchFilter
                    font.family: UISettings.robotoFontName
                    font.pixelSize: height - 6
                    selectionColor: UISettings.highlightPressed
                    selectByMouse: true

                    onDisplayTextChanged: importManager.fixtureSearchFilter = displayText.trim()
                }

                MouseArea
                {
                    anchors.right: parent.right
                    anchors.rightMargin: 3
                    anchors.verticalCenter: parent.verticalCenter
                    width: height
                    height: parent.height - 6
                    visible: fxSearchInput.displayText.length > 0
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: fxSearchInput.clear()

                    Text
                    {
                        anchors.centerIn: parent
                        color: parent.pressed ? UISettings.highlight : parent.containsMouse ? UISettings.hover : "gray"
                        font.family: UISettings.fontAwesomeFontName
                        font.pixelSize: parent.height - 6
                        text: FontAwesome.fa_xmark
                    }
                }
            }

            Rectangle
            {
                Layout.fillWidth: true
                height: UISettings.iconSizeMedium
                z: 5
                color: UISettings.bgMedium
                radius: 5
                border.width: 2
                border.color: UISettings.borderColorDark

                Text
                {
                    id: funcSearchIcon
                    x: 6
                    width: height
                    height: parent.height - 6
                    anchors.verticalCenter: parent.verticalCenter
                    color: "gray"
                    font.family: UISettings.fontAwesomeFontName
                    font.pixelSize: height - 6
                    text: FontAwesome.fa_magnifying_glass
                }

                TextInput
                {
                    id: funcSearchInput
                    x: funcSearchIcon.width + 14
                    y: 3
                    height: parent.height - 6
                    width: parent.width - x - height - 6
                    color: UISettings.fgMain
                    Component.onCompleted: text = importManager.functionSearchFilter
                    font.family: UISettings.robotoFontName
                    font.pixelSize: height - 6
                    selectionColor: UISettings.highlightPressed
                    selectByMouse: true

                    onDisplayTextChanged: importManager.functionSearchFilter = displayText.trim()
                }

                MouseArea
                {
                    anchors.right: parent.right
                    anchors.rightMargin: 3
                    anchors.verticalCenter: parent.verticalCenter
                    width: height
                    height: parent.height - 6
                    visible: funcSearchInput.displayText.length > 0
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: funcSearchInput.clear()

                    Text
                    {
                        anchors.centerIn: parent
                        color: parent.pressed ? UISettings.highlight : parent.containsMouse ? UISettings.hover : "gray"
                        font.family: UISettings.fontAwesomeFontName
                        font.pixelSize: parent.height - 6
                        text: FontAwesome.fa_xmark
                    }
                }
            }

            // row 3 - Fixtures tree
            CustomTreeView
            {
                Layout.fillWidth: true
                Layout.fillHeight: true

                model: popupRoot.visible ? importManager.groupsTreeModel : null
                iconBackground: true
                trailingDelegate: FixtureTreeExtras { }
            }

            // Functions tree
            CustomTreeView
            {
                Layout.fillWidth: true
                Layout.fillHeight: true

                model: popupRoot.visible ? importManager.functionsTreeModel : null
            }
        }
}
