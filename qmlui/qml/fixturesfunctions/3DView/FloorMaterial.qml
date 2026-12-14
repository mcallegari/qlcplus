/*
  Q Light Controller Plus
  FloorMaterial.qml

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

import Qt3D.Core
import Qt3D.Render
import org.qlcplus.classes 1.0

Material
{
    readonly property vector3d gridSize: contextManager ? contextManager.environmentSize : Qt.vector3d(5, 3, 5)
    readonly property real gridSpacing: View2D && View2D.gridUnits === MonitorProperties.Feet ? 0.3048 : 1.0

    parameters: [
        Parameter { name: "diffuse"; value: Qt.color("lightgray") },
        Parameter { name: "specular"; value: Qt.color("black") },
        Parameter { name: "shininess"; value: 1.0 },
        Parameter { name: "bloom"; value: 0 },
        Parameter
        {
            name: "floorGrid"
            value: Qt.vector3d(gridSize.x / 2, gridSize.z / 2, View3D && View3D.showFloorGrid ? gridSpacing : 0)
        }
    ]
}
