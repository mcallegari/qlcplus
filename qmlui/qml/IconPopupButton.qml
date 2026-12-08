/*
  Q Light Controller Plus
  IconPopupButton.qml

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

import "."

CustomComboBox
{
    id: control

    /*! model: provides a data model for the popup.
        A model with icons should look like this:
            ListModel
            {
                ListElement { mLabel: qsTr("Foo"); mIcon:"qrc:/foo.svg"; mValue: 0 }
                ListElement { mLabel: qsTr("Bar"); mIcon:"qrc:/bar.svg"; mValue: 1 }
            }
        A model with text icons should look like this:
            ListModel
            {
                ListElement { mLabel: qsTr("Foo"); mTextIcon: "F"; mValue: 0 }
                ListElement { mLabel: qsTr("Bar"); mTextIcon: "B"; mValue: 1 }
            }
     */

    delegateHeight: UISettings.iconSizeDefault

    property color buttonColor: UISettings.bgLight
    property color textIconColor: UISettings.fgMain

    onDisplayTextChanged: buttonBox.tooltip = displayText
    Component.onCompleted: updateFromValue()

    indicator: null

    contentItem:
        IconButton
        {
            id: buttonBox
            anchors.fill: parent
            bgColor: buttonColor
            imgSource: currentIcon
            faSource: currentFAIcon

            RobotoText
            {
                height: parent.height * 0.75
                anchors.centerIn: parent
                label: currentTextIcon
                labelColor: textIconColor
                fontSize: parent.height * 0.75
                fontBold: true
            }

            Text
            {
                visible: currentFAIcon ? true : false
                height: parent.height * 0.75
                anchors.centerIn: parent
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                font.family: UISettings.fontAwesomeFontName
                font.pixelSize: parent.height * 0.7
                color: UISettings.fgMain
                text: currentFAIcon
            }

            onClicked:
            {
                control.popup.width = UISettings.bigItemHeight * 2
                control.popup.visible ? control.popup.close() : control.popup.open()
            }
        }

    background:
        Rectangle
        {
            color: "transparent"
            implicitWidth: UISettings.iconSizeDefault
            implicitHeight: UISettings.iconSizeDefault
        }
}
