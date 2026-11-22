// Copyright (c) 2026 NanoTank
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: editor

    property var keys: []
    property int selectedFrame: -1
    objectName: "forwardSpeedEditor"
    property string errorText: ""
    property real fps: profile.fps
    readonly property bool german: Qt.locale().name.startsWith("de")

    function decimal(text) {
        const value = text.trim();
        return /^(?:\d+(?:[.,]\d*)?|[.,]\d+)(?:[eE][+-]?\d+)?$/.test(value)
            ? Number(value.replace(",", ".")) : NaN;
    }

    function seconds(text) {
        const clock = /^(\d+):([0-5]\d):([0-5]\d(?:[.,]\d+)?)$/.exec(text.trim());
        return clock ? Number(clock[1]) * 3600 + Number(clock[2]) * 60 + decimal(clock[3])
            : decimal(text);
    }

    function clock(frame) {
        const ms = Math.round(frame / fps * 1000);
        return String(Math.floor(ms / 3600000)).padStart(2, "0") + ":"
            + String(Math.floor(ms / 60000) % 60).padStart(2, "0") + ":"
            + String(Math.floor(ms / 1000) % 60).padStart(2, "0")
            + (german ? "," : ".") + String(ms % 1000).padStart(3, "0");
    }

    function speedText(value) {
        const text = value.toString();
        return german ? text.replace(".", ",") : text;
    }

    function loadKey(index) {
        const key = keys[index];
        selectedFrame = key ? key.frame : -1;
        keyTime.text = key ? clock(key.frame) : "";
        keySpeed.text = key ? speedText(key.speed) : "";
    }

    function reloadKeys() {
        const frame = selectedFrame;
        keys = filter ? filter.forwardSpeedKeyframes() : [];
        const index = keys.findIndex(key => key.frame === frame);
        keySelector.currentIndex = index >= 0 ? index : (keys.length ? 0 : -1);
        loadKey(keySelector.currentIndex);
    }

    function frameAt(time) {
        const frame = Math.round(time * fps);
        return Number.isSafeInteger(frame) && frame >= 0 && frame <= 2147483647 ? frame : -1;
    }

    function durationText(frame) {
        return frame < 0 ? "–" : qsTr("%1 s (%2 frames)")
            .arg((frame / fps).toLocaleString(Qt.locale(), "f", 6)).arg(frame);
    }

    Component.onCompleted: {
        reloadKeys();
        const saved = filter.sourceSpeedRampParameters();
        if (saved.source !== undefined) {
            rampButton.checked = true;
            startSpeed.text = speedText(saved.start);
            peakSpeed.text = speedText(saved.peak);
            acceleration.text = speedText(saved.acceleration / fps);
            braking.text = speedText(saved.braking / fps);
            endSpeed.text = speedText(saved.end);
        }
    }

    Connections {
        target: profile

        function onProfileChanged() {
            editor.fps = profile.fps;
            editor.reloadKeys();
        }
    }

    Connections {
        target: filter

        function onChanged(name) {
            if (!name || name === "speed_map")
                editor.reloadKeys();
        }

        function onPropertyChanged(name) {
            if (name === "speed_map")
                editor.reloadKeys();
        }

        function onDurationChanged() {
            editor.reloadKeys();
        }
    }

    RowLayout {
        Button {
            id: rampButton
            objectName: "forwardSpeedRampTab"
            text: qsTr("Speed Ramp")
            checkable: true
            onClicked: {
                keyButton.checked = false;
                editor.errorText = "";
            }
        }

        Button {
            id: keyButton
            objectName: "forwardSpeedKeyTab"
            text: qsTr("Keyframe")
            checkable: true
            onClicked: {
                rampButton.checked = false;
                editor.errorText = "";
                editor.reloadKeys();
            }
        }
    }

    component NumberField: TextField {
        Layout.fillWidth: true
        Layout.preferredWidth: 95
        selectByMouse: true
    }

    GridLayout {
        visible: rampButton.checked
        columns: 2
        Layout.fillWidth: true

        Label { text: qsTr("Phase timing") }
        ComboBox {
            id: rampBasis
            objectName: "forwardSpeedRampBasis"
            Layout.fillWidth: true
            model: [qsTr("Source time"), qsTr("Output time")]
        }

        Label { text: qsTr("Start speed (×)") }
        NumberField { id: startSpeed; text: editor.german ? "1,0" : "1.0"; Accessible.name: qsTr("Start speed") }
        Label { text: qsTr("Peak speed (×)") }
        NumberField { id: peakSpeed; objectName: "forwardSpeedPeak"; text: editor.german ? "20,0" : "20.0"; Accessible.name: qsTr("Peak speed") }
        Label { text: qsTr("Acceleration (s)") }
        NumberField { id: acceleration; text: editor.german ? "5,0" : "5.0"; Accessible.name: qsTr("Acceleration") }
        Label { text: qsTr("Braking (s)") }
        NumberField { id: braking; text: editor.german ? "5,0" : "5.0"; Accessible.name: qsTr("Braking") }
        Label { text: qsTr("End speed (×)") }
        NumberField { id: endSpeed; text: editor.german ? "1,0" : "1.0"; Accessible.name: qsTr("End speed") }

        Label {
            Layout.columnSpan: 2
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: qsTr("Acceleration %1 · braking %2")
                .arg(editor.durationText(editor.frameAt(editor.decimal(acceleration.text))))
                .arg(editor.durationText(editor.frameAt(editor.decimal(braking.text))))
        }

        Label {
            Layout.columnSpan: 2
            Layout.fillWidth: true
            text: qsTr("Current output: %1").arg(editor.durationText(filter ? filter.duration : -1))
        }

        Button {
            Layout.columnSpan: 2
            objectName: "applyForwardSpeedRamp"
            text: qsTr("Apply Ramp")
            onClicked: {
                const start = editor.decimal(startSpeed.text);
                const peak = editor.decimal(peakSpeed.text);
                const up = editor.frameAt(editor.decimal(acceleration.text));
                const down = editor.frameAt(editor.decimal(braking.text));
                const end = editor.decimal(endSpeed.text);
                editor.errorText = rampBasis.currentIndex === 0
                    ? filter.applySourceSpeedRamp(start, peak, up, down, end)
                    : filter.applyForwardSpeedRamp(start, peak, up, down, end);
            }
        }
    }

    GridLayout {
        visible: keyButton.checked
        columns: 2
        Layout.fillWidth: true

        ComboBox {
            id: keySelector
            Layout.columnSpan: 2
            Layout.fillWidth: true
            textRole: "label"
            model: editor.keys.map(key => ({
                label: editor.clock(key.frame) + " · " + editor.speedText(key.speed) + "×"
            }))
            Accessible.name: qsTr("Keyframe")
            onActivated: editor.loadKey(currentIndex)
        }

        Label { text: qsTr("Time in clip") }
        NumberField { id: keyTime; objectName: "forwardSpeedKeyTime"; placeholderText: "00:00:00.000"; enabled: editor.selectedFrame >= 0; Accessible.name: qsTr("Time in clip") }
        Label { text: qsTr("Speed (×)") }
        NumberField { id: keySpeed; objectName: "forwardSpeedKeyValue"; enabled: editor.selectedFrame >= 0; Accessible.name: qsTr("Speed") }

        Label {
            readonly property int requestedFrame: editor.frameAt(editor.seconds(keyTime.text))
            Layout.columnSpan: 2
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            visible: requestedFrame >= 0
            text: qsTr("Frame %1 · %2").arg(requestedFrame).arg(editor.clock(requestedFrame))
        }

        Button {
            Layout.columnSpan: 2
            objectName: "applyForwardSpeedKey"
            enabled: editor.selectedFrame >= 0
            text: qsTr("Apply Keyframe")
            onClicked: {
                const frame = editor.frameAt(editor.seconds(keyTime.text));
                editor.errorText = filter.editForwardSpeedKeyframe(
                    editor.selectedFrame, frame, editor.decimal(keySpeed.text));
                if (!editor.errorText) {
                    editor.selectedFrame = frame;
                    editor.reloadKeys();
                }
            }
        }
    }

    Label {
        visible: editor.errorText.length > 0
        text: editor.errorText
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
    }
}
