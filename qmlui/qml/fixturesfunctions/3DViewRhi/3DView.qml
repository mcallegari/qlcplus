/*
  Q Light Controller Plus
  3DView.qml (RHI backend)
*/

import QtQuick
import QtQuick.Controls
import QLCPlus.Rhi3D 1.0
import org.qlcplus.classes 1.0
import ".."

Rectangle {
    id: root
    anchors.fill: parent
    color: "black"
    clip: true

    property string contextName: "3D"
    property alias contextItem: renderer
    property real unitScale: (View2D && View2D.gridUnits === MonitorProperties.Feet) ? 0.3048 : 1.0
    property vector3d envMeters: {
        var env = contextManager ? contextManager.environmentSize : Qt.vector3d(5, 3, 5)
        return Qt.vector3d(env.x * unitScale, env.y * unitScale, env.z * unitScale)
    }

    // Smoke volume, in monitor coordinates (mm, corner with the lowest coordinates).
    // Unless a custom one is set, it is the environment box grown by 10% on
    // each side, so beams of fixtures hung on trusses around the environment
    // start inside the smoke
    readonly property vector3d envSmokePosition: Qt.vector3d(-envMeters.x * 100, -envMeters.y * 100, -envMeters.z * 100)
    readonly property vector3d envSmokeSize: Qt.vector3d(envMeters.x * 1200, envMeters.y * 1200, envMeters.z * 1200)
    readonly property vector3d smokeBoxPosition: View3D.smokeVolumeCustom ? View3D.smokeVolumePosition : envSmokePosition
    readonly property vector3d smokeBoxSize: View3D.smokeVolumeCustom ? View3D.smokeVolumeSize : envSmokeSize

    function hasSettings() { return true }
    function showSettings(show) { settingsPanel.visible = show }
    // positive amounts zoom in: zoomAlongView moves the camera forward
    function setZoom(amount) { renderer.zoomAlongView(amount) }

    Component.onCompleted: {
        renderer.cameraPosition = View3D.cameraPosition
        renderer.cameraTarget = View3D.cameraViewCenter
        if (contextManager)
            contextManager.enableContext("3D", true, renderer)
    }

    Component.onDestruction: {
        if (contextManager)
            contextManager.enableContext("3D", false, renderer)
    }

    RhiQmlSceneItem {
        id: renderer
        objectName: "sceneRenderer"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: groupsBar.visible ? groupsBar.bottom : parent.top
        anchors.bottom: parent.bottom
        focus: true

        freeCameraEnabled: true
        positionPicking: contextManager ? contextManager.positionPicking : false
        beamModel: Scene.SoftHaze
        volumetricEnabled: true
        shadowsEnabled: true
        wireframe: View3D.wireframe
        // no noise: uniform smoke, nothing to animate
        smokeNoiseEnabled: View3D.smokeNoiseAmount > 0
        smokeNoiseAmount: View3D.smokeNoiseAmount
        // monitor coordinates (mm from the environment corner) to world
        // coordinates (meters, environment centered on x/z, floor at y = 0)
        smokeVolumeEnabled: true
        smokeVolumeCenter: Qt.vector3d((root.smokeBoxPosition.x + root.smokeBoxSize.x / 2) / 1000 - root.envMeters.x / 2,
                                       (root.smokeBoxPosition.y + root.smokeBoxSize.y / 2) / 1000,
                                       (root.smokeBoxPosition.z + root.smokeBoxSize.z / 2) / 1000 - root.envMeters.z / 2)
        smokeVolumeSize: Qt.vector3d(root.smokeBoxSize.x / 1000, root.smokeBoxSize.y / 1000, root.smokeBoxSize.z / 1000)
        smokeVolumeFalloff: View3D.smokeVolumeFalloff / 1000
        smokeVolumeVisible: View3D.smokeVolumeVisible
        bloomIntensity: 2.0
        bloomRadius: 2.0

        ambientLight: Qt.vector3d(1.0, 1.0, 1.0)
        ambientIntensity: View3D.ambientIntensity
        smokeAmount: View3D.smokeAmount

        Camera {
            position: renderer.cameraPosition
            target: renderer.cameraTarget
            fov: 60
            nearPlane: 0.01
            farPlane: 500
        }

        Light {
            type: Light.Directional
            direction: Qt.vector3d(0.2, -1.0, -0.3)
            color: Qt.vector3d(1.0, 1.0, 1.0)
            intensity: View3D.ambientIntensity
            castShadows: true
        }

        StageSimpleRhi {
            envMeters: root.envMeters
            active: View3D.stageIndex === 0
        }

        StageBoxRhi {
            envMeters: root.envMeters
            active: View3D.stageIndex === 1
        }

        StageRockRhi {
            envMeters: root.envMeters
            active: View3D.stageIndex === 2
        }

        StageTheatreRhi {
            envMeters: root.envMeters
            active: View3D.stageIndex === 3
        }

        WheelHandler {
            target: renderer
            onWheel: function(wheel) {
                var step = wheel.angleDelta.y / 120.0
                var dx = renderer.cameraTarget.x - renderer.cameraPosition.x
                var dy = renderer.cameraTarget.y - renderer.cameraPosition.y
                var dz = renderer.cameraTarget.z - renderer.cameraPosition.z
                var dist = Math.sqrt(dx * dx + dy * dy + dz * dz)
                dist = Math.max(dist, 0.5)
                var factor = Math.pow(1.12, step)
                renderer.zoomAlongView((factor - 1.0) * dist)
            }
        }

        onCameraPositionChanged: View3D.cameraPosition = cameraPosition
        onCameraTargetChanged: View3D.cameraViewCenter = cameraTarget

        onMeshPicked: function(item, worldPos, hit, modifiers) {
            // mark the preview as the last clicked area, so CTRL+A
            // is handled here instead of being stolen from other
            // focused widgets like text fields
            if (contextManager)
                contextManager.setLastClickedType(App.FixtureDragItem)

            if (contextManager && contextManager.positionPicking && hit)
                contextManager.setPositionPickPoint(worldPos)

            if (!contextManager)
            {
                handlePick(item, hit, modifiers)
                return
            }

            var multi = (modifiers & Qt.ShiftModifier) !== 0
            if (hit && item && item.itemID !== undefined && item.selectable !== false)
            {
                var itemId = Number(View3D.sceneItemMonitorID(item))
                var isSelected = (item.isSelected === true)
                var select = !isSelected
                var isGeneric = View3D.isGenericSceneItem(item)
                var isFixture = View3D.isFixtureSceneItem(item)
                var domain = isGeneric ? "generic" : (isFixture ? "fixture" : "")
                console.log("[RHI pick]", "itemId:", itemId, "isSelected:", isSelected,
                            "rawItemID:", item.itemID,
                            "resolvedMonitorItemID:", itemId,
                            "select:", select, "domain:", domain,
                            "modifiers:", modifiers, "multi:", multi)

                if (isGeneric && itemId >= 0)
                {
                    if (select)
                        contextManager.resetFixtureSelection()
                    View3D.setItemSelection(itemId, select, modifiers)
                }
                else if (isFixture && itemId >= 0)
                {
                    if (select)
                        View3D.setItemSelection(-1, false, modifiers)
                    contextManager.setItemSelection(itemId, select, modifiers)
                }
                else
                    console.warn("[RHI pick] unknown selection domain for item", item)
            }
        }
    }

    Rectangle {
        visible: View3D.frameCountEnabled
        z: 4
        // top-left corner of the 3D area
        anchors.top: renderer.top
        anchors.left: parent.left
        opacity: 0.6
        color: UISettings.bgMedium
        width: height
        height: UISettings.bigItemHeight

        Column {
            RobotoText { height: UISettings.bigItemHeight / 4; label: "FPS: " + View3D.FPS }
            RobotoText { height: UISettings.bigItemHeight / 4; label: "Min: " + View3D.minFPS }
            RobotoText { height: UISettings.bigItemHeight / 4; label: "Max: " + View3D.maxFPS }
            RobotoText { height: UISettings.bigItemHeight / 4; label: "Avg: " + View3D.avgFPS.toFixed(1) }
        }
    }

    ViewGizmo {
        id: viewGizmo
        // top-right corner of the 3D area, left of the settings panel when open
        anchors.right: settingsPanel.visible ? settingsPanel.left : parent.right
        anchors.top: renderer.top
        anchors.margins: 8
        renderer: renderer
        z: 6

        onHomeRequested: {
            View3D.resetCameraPosition()
            animateCamera(View3D.cameraPosition, View3D.cameraViewCenter)
        }
    }

    SettingsView3DRhi {
        id: settingsPanel
        envSmokePosition: root.envSmokePosition
        envSmokeSize: root.envSmokeSize
        smokeBoxPosition: root.smokeBoxPosition
        smokeBoxSize: root.smokeBoxSize
        visible: false
        x: parent.width - width
        z: 5
    }

    FixtureGroupsBar {
        id: groupsBar
        visible: contextManager ? contextManager.showFixtureGroups : false
        anchors.left: parent.left
        // leave the side settings panel space untouched when it is open
        anchors.right: settingsPanel.visible ? settingsPanel.left : parent.right
        anchors.top: parent.top
        z: 6
    }
}
