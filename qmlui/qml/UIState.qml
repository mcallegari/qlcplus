/*
  Q Light Controller Plus
  UIState.qml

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

pragma Singleton

import QtQuick

/** In-memory store of the UI state that has to survive context switches,
  * which destroy the QML views. It is never written to disk and it is
  * cleared when the project is closed or another one is created/opened.
  * Save values when they change and read them back on Component.onCompleted:
  * the store does not notify changes, so don't use it in bindings */
QtObject
{
    property var store: ({})

    function get(key, defaultValue) { return key in store ? store[key] : defaultValue }
    function set(key, value) { store[key] = value }
    function reset() { store = ({}) }
}
