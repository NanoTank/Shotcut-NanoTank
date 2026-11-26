// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 NanoTank.
pragma ComponentBehavior: Bound
import QtQml.Models
import QtQuick
import QtQuick.Controls

Rectangle {
    id: bar

    required property var flashes
    required property real timeScale
    required property real scrollX
    required property color accent
    required property int projectEnd
    signal flashAction(string flashId, string action, int frame)

    property string selectedId: ""
    readonly property int symbolSize: 20
    readonly property var layout: arrange(flashes, timeScale)
    readonly property int lanes: layout.length && layout[layout.length - 1].lane === 1 ? 2 : (layout.length ? 1 : 0)
    readonly property int rowHeight: 24
    objectName: "cameraFlashBar"
    height: lanes * rowHeight
    visible: lanes > 0
    clip: true
    color: palette.alternateBase

    function arrange(events, scale) {
        // Reserve the top row for isolated symbols. Collisions use the second
        // row, where a single popup can address every event in a dense group.
        let top = [];
        let bottom = [];
        let right = -Infinity;
        for (const event of events) {
            const x = event.peak * scale;
            const marker = {x: x, lane: 0, events: [event]};
            if (x >= right) {
                top.push(marker);
                right = x + symbolSize + 2;
            } else {
                let group = bottom[bottom.length - 1];
                if (group && x - group.x < 34) {
                    group.events.push(event);
                } else {
                    marker.lane = 1;
                    bottom.push(marker);
                }
            }
        }
        return top.concat(bottom);
    }

    function select(event) {
        selectedId = event.id;
        flashAction(event.id, "select", event.peak);
    }

    onFlashesChanged: {
        if (selectedId && !flashes.some(event => event.id === selectedId))
            selectedId = "";
    }

    Repeater {
        model: bar.flashes

        Rectangle {
            required property var modelData
            x: modelData.start * bar.timeScale - bar.scrollX
            y: bar.height - height
            width: Math.max(0, (modelData.end - modelData.start) * bar.timeScale)
            height: 3
            visible: !modelData.inactive && bar.timeScale >= 3 && width > 0
            color: modelData.id === bar.selectedId ? bar.accent : palette.highlight
        }
    }

    Repeater {
        model: bar.layout

        Rectangle {
            id: marker
            required property var modelData
            readonly property var event: modelData.events.find(event => event.id === bar.selectedId) || modelData.events[0]
            readonly property bool grouped: modelData.events.length > 1
            readonly property bool selected: modelData.events.some(event => event.id === bar.selectedId)
            readonly property real peakX: (hit.moving ? hit.targetFrame * bar.timeScale : modelData.x) - bar.scrollX

            objectName: "cameraFlashMarker"
            x: Math.max(0, peakX + bar.scrollX - bar.symbolSize / 2) - bar.scrollX
            y: modelData.lane * bar.rowHeight
            width: grouped ? 32 : bar.symbolSize
            opacity: !grouped && event.inactive && !selected ? 0.64 : 1
            height: bar.symbolSize
            radius: 4
            color: selected || hit.containsMouse ? palette.highlight : palette.button
            border.color: selected ? bar.accent : palette.mid
            border.width: selected ? 2 : 1
            z: hit.moving ? 3 : selected ? 2 : 1

            Text {
                anchors.centerIn: parent
                text: marker.grouped ? "⚡︎" + marker.modelData.events.length : "⚡︎"
                font.pixelSize: marker.grouped ? 12 : 15
                color: marker.selected || hit.containsMouse ? palette.highlightedText : palette.buttonText
            }

            Rectangle {
                visible: !marker.grouped && marker.event.bound
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                width: 8
                height: 8
                radius: 4
                color: marker.event.inactive ? palette.mid : bar.accent
                border.color: palette.base

                Text {
                    anchors.centerIn: parent
                    text: marker.event.inactive ? "×" : "•"
                    font.pixelSize: 8
                    color: palette.base
                }
            }

            ToolTip.visible: hit.containsMouse && !hit.pressed
            ToolTip.delay: 450
            ToolTip.text: grouped ? qsTr("%1 camera flashes").arg(modelData.events.length) : event.tooltip

            MouseArea {
                id: hit
                anchors.fill: parent
                hoverEnabled: true
                acceptedButtons: Qt.LeftButton | Qt.RightButton
                preventStealing: true
                cursorShape: moving ? Qt.ClosedHandCursor : Qt.PointingHandCursor
                property bool moving: false
                property real pressX: 0
                property real pressContentX: 0
                property int targetFrame: 0

                onPressed: mouse => {
                    const point = mapToItem(bar, mouse.x, mouse.y);
                    pressX = point.x;
                    pressContentX = point.x + bar.scrollX;
                    targetFrame = marker.event.peak;
                    moving = false;
                }
                onPositionChanged: mouse => {
                    if (!pressed || !(pressedButtons & Qt.LeftButton) || (marker.grouped && !marker.selected))
                        return;
                    const point = mapToItem(bar, mouse.x, mouse.y);
                    if (moving || Math.abs(point.x - pressX) >= drag.threshold) {
                        moving = true;
                        const delta = (point.x + bar.scrollX - pressContentX) / bar.timeScale;
                        targetFrame = Math.max(0, Math.min(bar.projectEnd,
                            Math.round(marker.event.peak + delta)));
                        bar.selectedId = marker.event.id;
                    }
                }
                onReleased: mouse => {
                    if (moving) {
                        const frame = targetFrame;
                        moving = false;
                        bar.flashAction(marker.event.id, "move", frame);
                    } else if (marker.grouped) {
                        groupMenu.contextActions = mouse.button === Qt.RightButton;
                        groupMenu.popup();
                    } else if (mouse.button === Qt.RightButton) {
                        bar.select(marker.event);
                        bar.flashAction(marker.event.id, "menu", marker.event.peak);
                    } else {
                        bar.select(marker.event);
                    }
                }
                onDoubleClicked: mouse => {
                    if ((!marker.grouped || marker.selected) && mouse.button === Qt.LeftButton) {
                        bar.select(marker.event);
                        bar.flashAction(marker.event.id, "edit", marker.event.peak);
                        mouse.accepted = true;
                    }
                }
                onCanceled: moving = false
            }

            Menu {
                id: groupMenu
                property bool contextActions: false
                Instantiator {
                    model: marker.grouped ? marker.modelData.events : []
                    delegate: MenuItem {
                        required property var modelData
                        text: modelData.tooltip.replace("\n", " · ")
                        onTriggered: {
                            bar.select(modelData);
                            if (groupMenu.contextActions)
                                Qt.callLater(bar.flashAction, modelData.id, "menu", modelData.peak);
                        }
                    }
                    onObjectAdded: (index, item) => groupMenu.insertItem(index, item)
                    onObjectRemoved: (index, item) => groupMenu.removeItem(item)
                }
            }
        }
    }
}
