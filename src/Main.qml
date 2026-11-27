import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

ApplicationWindow {
    id: root
    width: 1180; height: 720; minimumWidth: 1040; minimumHeight: 660
    visible: true
    title: "SL Beat3000 — beat workstation"
    color: "#303032"

    // Classic FL-era visual language, drawn from scratch: grey brushed panels,
    // raised bevels, yellow step LEDs, green transport, inset LCD readouts.
    // This is an original homage, not FL Studio artwork or branding.
    readonly property color yellow: "#ffcc33"
    readonly property color green: "#7bd34b"
    readonly property color red: "#d85d43"
    readonly property color ink: "#161718"
    readonly property color muted: "#a8a8a8"
    readonly property color lineDark: "#1e1f21"
    readonly property color lineLight: "#757575"

    property int revision: 0
    property url pendingSave: ""
    property int exportBars: 1

    Connections { target: backend; function onChanged() { root.revision++ } }

    component RackButton: Item {
        id: button
        property string label: ""
        property bool active: false
        property string tone: "neutral"
        signal clicked()
        implicitWidth: 82
        implicitHeight: 34

        property color topColor: button.tone === "green" ? (button.active ? "#b6f07c" : "#5f6a5f")
                               : button.tone === "yellow" ? (button.active ? "#ffe494" : "#6d654f")
                               : button.tone === "red" ? (button.active ? "#f08a72" : "#6b514a")
                               : (button.active ? "#d8d8d8" : "#585858")
        property color bottomColor: button.tone === "green" ? (button.active ? "#4e9f2c" : "#283328")
                                  : button.tone === "yellow" ? (button.active ? "#c78916" : "#363227")
                                  : button.tone === "red" ? (button.active ? "#a63a26" : "#352724")
                                  : (button.active ? "#8d8d8d" : "#303030")

        Rectangle {
            anchors.fill: parent
            radius: 3
            border.width: 1
            border.color: root.lineDark
            gradient: Gradient {
                GradientStop { position: 0; color: button.topColor }
                GradientStop { position: 1; color: button.bottomColor }
            }
        }
        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.leftMargin: 1
            anchors.rightMargin: 1
            anchors.topMargin: 1
            height: 1
            color: "#ffffff"
            opacity: button.active ? 0.45 : 0.22
        }
        Label {
            anchors.centerIn: parent
            text: button.label
            font.pixelSize: 12
            font.bold: true
            color: button.active ? root.ink : "#e6e6e6"
        }
        MouseArea {
            anchors.fill: parent
            onClicked: button.clicked()
        }
    }

    component GainKnob: Item {
        id: knob
        property real value: 0.85
        signal changed(real newValue)
        implicitWidth: 44
        implicitHeight: 44

        property real angle: -135 + knob.value * 270
        property real radians: (knob.angle - 90) * Math.PI / 180

        Rectangle {
            anchors.centerIn: parent
            width: 36; height: 36; radius: 18
            border.width: 1
            border.color: root.lineDark
            gradient: Gradient {
                GradientStop { position: 0; color: "#6b6b6b" }
                GradientStop { position: 1; color: "#2e2e2e" }
            }
        }
        Rectangle {
            x: parent.width / 2 + Math.cos(knob.radians) * 11 - 2
            y: parent.height / 2 + Math.sin(knob.radians) * 11 - 2
            width: 4; height: 4; radius: 2
            color: knob.value > 0.01 ? root.yellow : "#9a9a9a"
        }
        MouseArea {
            id: knobArea
            anchors.fill: parent
            hoverEnabled: true
            property real startY: 0
            property real startValue: 0
            onPressed: {
                startY = mouseY
                startValue = knob.value
                mouse.accepted = true
            }
            onPositionChanged: {
                if (!pressed) return
                const next = Math.max(0.0, Math.min(1.0, startValue + (startY - mouseY) / 140.0))
                if (Math.abs(next - knob.value) > 0.001) knob.changed(next)
            }
            onWheel: {
                const next = Math.max(0.0, Math.min(1.0, knob.value + (wheel.angleDelta.y > 0 ? 0.05 : -0.05)))
                knob.changed(next)
            }
        }
        ToolTip.visible: knobArea.hovered
        ToolTip.text: qsTr("Channel gain %1%").arg(Math.round(knob.value * 100))
    }

    onClosing: function(close) {
        close.accepted = false
        if (backend.dirty) quitDialog.open()
        else Qt.quit()
    }

    Shortcut { sequence: "Space"; context: Qt.ApplicationShortcut; onActivated: backend.togglePlayback() }
    Shortcut { sequence: "Ctrl+Z"; context: Qt.ApplicationShortcut; onActivated: backend.undo() }
    Shortcut { sequence: "Ctrl+Y"; context: Qt.ApplicationShortcut; onActivated: backend.redo() }
    Shortcut { sequence: "Ctrl+Shift+Z"; context: Qt.ApplicationShortcut; onActivated: backend.redo() }
    Shortcut { sequence: "Ctrl+S"; context: Qt.ApplicationShortcut; onActivated: backend.saveCurrent() }
    Shortcut { sequence: "Ctrl+Shift+S"; context: Qt.ApplicationShortcut; onActivated: saveDialog.open() }
    Shortcut { sequence: "Ctrl+O"; context: Qt.ApplicationShortcut; onActivated: openDialog.open() }
    Shortcut { sequence: "Ctrl+E"; context: Qt.ApplicationShortcut; onActivated: exportDialog.open() }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 8

        // Title bar with a small logo tile and classic bracketed labels.
        Rectangle {
            Layout.fillWidth: true
            height: 46
            radius: 3
            border.width: 1
            border.color: root.lineDark
            gradient: Gradient {
                GradientStop { position: 0; color: "#4c4c4c" }
                GradientStop { position: 1; color: "#2c2c2c" }
            }
            RowLayout {
                anchors.fill: parent
                anchors.margins: 7
                spacing: 8
                Rectangle {
                    width: 30; height: 30; radius: 3
                    color: root.yellow
                    border.color: root.lineDark
                    Label {
                        anchors.centerIn: parent
                        text: "B3"
                        font.pixelSize: 13
                        font.bold: true
                        color: root.ink
                    }
                }
                Label {
                    text: "SL BEAT3000"
                    font.pixelSize: 17
                    font.bold: true
                    font.letterSpacing: 1.5
                    color: "#f0f0f0"
                }
                Rectangle {
                    width: 74; height: 20; radius: 2
                    color: "#232323"
                    border.color: root.lineLight
                    border.width: 1
                    Label {
                        anchors.centerIn: parent
                        text: "PATTERN"
                        font.pixelSize: 9
                        font.bold: true
                        color: root.yellow
                    }
                }
                Label {
                    text: backend.dirty ? "[ UNSAVED ]" : "[ SAVED ]"
                    font.pixelSize: 10
                    font.bold: true
                    color: backend.dirty ? "#ff9d7c" : root.green
                }
                Item { Layout.fillWidth: true }
                Label {
                    text: backend.projectPath ? backend.projectPath : qsTr("New project")
                    color: "#bdbdbd"
                    font.pixelSize: 11
                    elide: Text.ElideLeft
                    Layout.maximumWidth: 340
                }
            }
        }

        // Transport: chunky raised buttons and inset LCD counters.
        Rectangle {
            Layout.fillWidth: true
            height: 64
            radius: 3
            border.width: 1
            border.color: root.lineDark
            gradient: Gradient {
                GradientStop { position: 0; color: "#555555" }
                GradientStop { position: 1; color: "#333333" }
            }
            RowLayout {
                anchors.fill: parent
                anchors.margins: 9
                spacing: 7

                RackButton {
                    label: backend.playing ? "■ STOP" : "▶ PLAY"
                    tone: "green"
                    active: backend.playing
                    implicitWidth: 92
                    onClicked: backend.togglePlayback()
                }
                RackButton {
                    label: "↺ RESTART"
                    tone: "yellow"
                    implicitWidth: 98
                    onClicked: { backend.stop(); backend.togglePlayback() }
                }
                RackButton {
                    label: "■"
                    tone: "red"
                    implicitWidth: 38
                    onClicked: backend.stop()
                }
                Rectangle { width: 1; height: 38; color: root.lineDark }

                Label { text: "TEMPO"; color: "#d2d2d2"; font.pixelSize: 10; font.bold: true }
                SpinBox {
                    from: 40; to: 240; value: backend.tempo; editable: true
                    Layout.preferredWidth: 112
                    onValueModified: backend.tempo = value
                    background: Rectangle {
                        radius: 2
                        color: "#0d0f0e"
                        border.color: root.lineDark
                        border.width: 2
                    }
                    contentItem: TextInput {
                        text: displayText
                        color: root.green
                        font.family: "monospace"
                        font.pixelSize: 17
                        font.bold: true
                        horizontalAlignment: Text.AlignRight
                        verticalAlignment: Text.AlignVCenter
                        readOnly: !editable
                        onEditingFinished: value = text
                    }
                }
                Label { text: "BPM"; color: "#8fbf72"; font.pixelSize: 10; font.bold: true }

                Rectangle { width: 1; height: 38; color: root.lineDark }
                Label { text: "LOOP"; color: "#d2d2d2"; font.pixelSize: 10; font.bold: true }
                SpinBox {
                    from: 1; to: 4; value: backend.loopBars
                    Layout.preferredWidth: 66
                    onValueModified: backend.loopBars = value
                    background: Rectangle {
                        radius: 2
                        color: "#0d0f0e"
                        border.color: root.lineDark
                        border.width: 2
                    }
                    contentItem: TextInput {
                        text: displayText
                        color: root.green
                        font.family: "monospace"
                        font.pixelSize: 17
                        font.bold: true
                        horizontalAlignment: Text.AlignRight
                        verticalAlignment: Text.AlignVCenter
                        readOnly: true
                    }
                }
                Label { text: "BARS"; color: "#8fbf72"; font.pixelSize: 10; font.bold: true }

                Rectangle {
                    width: 34; height: 34; radius: 17
                    color: backend.playing ? root.green : "#1b1c1d"
                    border.color: root.lineDark
                    border.width: 2
                    Label {
                        anchors.centerIn: parent
                        text: backend.playing ? String(backend.playhead + 1) : "·"
                        color: backend.playing ? root.ink : "#7d7d7d"
                        font.family: "monospace"
                        font.pixelSize: 14
                        font.bold: true
                    }
                }

                Item { Layout.fillWidth: true }
                RackButton {
                    label: "UNDO"
                    implicitWidth: 66
                    onClicked: backend.undo()
                    opacity: backend.canUndo ? 1 : 0.5
                }
                RackButton {
                    label: "REDO"
                    implicitWidth: 66
                    onClicked: backend.redo()
                    opacity: backend.canRedo ? 1 : 0.5
                }
                RackButton {
                    label: "AUTOSAVE"
                    tone: "yellow"
                    implicitWidth: 94
                    onClicked: backend.autosaveNow()
                }
            }
        }

        // File strip, styled like a compact toolbar.
        Rectangle {
            Layout.fillWidth: true
            height: 46
            radius: 3
            border.width: 1
            border.color: root.lineDark
            gradient: Gradient {
                GradientStop { position: 0; color: "#424242" }
                GradientStop { position: 1; color: "#292929" }
            }
            RowLayout {
                anchors.fill: parent
                anchors.margins: 7
                spacing: 5
                RackButton { label: "OPEN"; implicitWidth: 66; onClicked: openDialog.open() }
                RackButton { label: "SAVE"; implicitWidth: 66; onClicked: backend.saveCurrent() }
                RackButton { label: "SAVE AS"; implicitWidth: 82; onClicked: saveDialog.open() }
                RackButton {
                    label: "EXPORT WAV"
                    tone: "yellow"
                    active: true
                    implicitWidth: 112
                    onClicked: exportDialog.open()
                }
                Label { text: "BARS"; color: "#bdbdbd"; font.pixelSize: 10; font.bold: true; Layout.leftMargin: 8 }
                SpinBox {
                    from: 1; to: 16; value: root.exportBars
                    Layout.preferredWidth: 64
                    onValueModified: root.exportBars = value
                    background: Rectangle { radius: 2; color: "#0d0f0e"; border.color: root.lineDark; border.width: 2 }
                    contentItem: TextInput {
                        text: displayText
                        color: root.green
                        font.family: "monospace"
                        font.pixelSize: 14
                        font.bold: true
                        horizontalAlignment: Text.AlignRight
                        verticalAlignment: Text.AlignVCenter
                        readOnly: true
                    }
                }
                Item { Layout.fillWidth: true }
                Label {
                    text: "CLICK step  •  RIGHT-CLICK / WHEEL velocity"
                    color: "#b5b5b5"
                    font.pixelSize: 11
                }
            }
        }

        // Recovery / status strip.
        Rectangle {
            Layout.fillWidth: true
            height: backend.hasRecovery || backend.status.length > 0 ? 36 : 0
            visible: height > 0
            radius: 3
            border.width: 1
            border.color: backend.hasRecovery ? "#a06a22" : root.lineDark
            gradient: Gradient {
                GradientStop { position: 0; color: backend.hasRecovery ? "#5a4327" : "#3a3a3a" }
                GradientStop { position: 1; color: backend.hasRecovery ? "#3d2e1c" : "#262626" }
            }
            RowLayout {
                anchors.fill: parent
                anchors.margins: 6
                spacing: 8
                Rectangle { width: 8; height: 8; radius: 4; color: backend.hasRecovery ? root.yellow : root.green }
                Label {
                    text: backend.status
                    color: "#efefef"
                    font.pixelSize: 11
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
                RackButton {
                    visible: backend.hasRecovery
                    label: "RESTORE"
                    tone: "yellow"
                    implicitWidth: 82
                    onClicked: backend.restoreRecovery()
                }
                RackButton {
                    visible: backend.hasRecovery
                    label: "DISCARD"
                    implicitWidth: 82
                    onClicked: backend.dismissRecovery()
                }
            }
        }

        // Channel rack.
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: 3
            border.width: 1
            border.color: root.lineDark
            gradient: Gradient {
                GradientStop { position: 0; color: "#4a4a4a" }
                GradientStop { position: 1; color: "#2a2a2a" }
            }
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 11
                spacing: 7

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 7
                    Rectangle { width: 6; height: 20; color: root.yellow }
                    Label {
                        text: "CHANNEL RACK"
                        font.pixelSize: 13
                        font.bold: true
                        font.letterSpacing: 1.2
                        color: "#f0f0f0"
                    }
                    Rectangle {
                        width: 74; height: 20; radius: 2
                        color: "#171819"; border.color: root.lineLight; border.width: 1
                        Label {
                            anchors.centerIn: parent
                            text: "PAT 01"
                            font.family: "monospace"
                            font.pixelSize: 10
                            color: root.green
                        }
                    }
                    Item { Layout.fillWidth: true }
                    Label {
                        text: qsTr("Pattern steps 1–16 · loop %1 bar(s)").arg(backend.loopBars)
                        color: "#c0c0c0"
                        font.pixelSize: 11
                    }
                }

                // Step ruler, aligned with the channel controls.
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    Item { Layout.preferredWidth: 242 }
                    Repeater {
                        model: stepsPerBar
                        delegate: Item {
                            required property int index
                            Layout.preferredWidth: index % 4 === 0 ? 54 : 46
                            Layout.fillWidth: true
                            Label {
                                anchors.centerIn: parent
                                text: String(index + 1)
                                font.family: "monospace"
                                font.pixelSize: 10
                                color: index % 4 === 0 ? root.yellow : "#b0b0b0"
                            }
                        }
                    }
                }

                Repeater {
                    model: channelCount
                    delegate: RowLayout {
                        required property int index
                        property int channel: index
                        Layout.fillWidth: true
                        spacing: 6

                        // Channel name button with a colored strip.
                        Rectangle {
                            Layout.preferredWidth: 112
                            Layout.preferredHeight: 42
                            radius: 3
                            border.width: 1
                            border.color: root.lineDark
                            gradient: Gradient {
                                GradientStop { position: 0; color: "#6a6a6a" }
                                GradientStop { position: 1; color: "#353535" }
                            }
                            RowLayout {
                                anchors.fill: parent
                                anchors.margins: 5
                                spacing: 6
                                Rectangle {
                                    width: 5; height: 28; radius: 2
                                    color: channel === 0 ? root.yellow
                                         : channel === 1 ? "#e07a52"
                                         : channel === 2 ? "#6fb7dd"
                                         : "#b79be8"
                                }
                                Label {
                                    text: backend.channelName(channel)
                                    color: "#f2f2f2"
                                    font.pixelSize: 11
                                    font.bold: true
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                            }
                        }

                        RackButton {
                            label: "M"
                            tone: "red"
                            active: backend.channelMute(channel)
                            implicitWidth: 34
                            onClicked: backend.toggleMute(channel)
                        }
                        RackButton {
                            label: "S"
                            tone: "yellow"
                            active: backend.channelSolo(channel)
                            implicitWidth: 34
                            onClicked: backend.toggleSolo(channel)
                        }
                        GainKnob {
                            value: backend.channelGain(channel)
                            onChanged: function(newValue) { backend.setChannelGain(channel, newValue) }
                        }

                        Row {
                            Layout.fillWidth: true
                            spacing: 0
                            Repeater {
                                model: stepsPerBar
                                delegate: Item {
                                    required property int index
                                    property bool active: { root.revision; return backend.stepOn(channel, index) }
                                    property bool current: backend.playing && backend.playhead === index
                                    property int level: backend.velocity(channel, index)
                                    width: index % 4 === 0 ? 54 : 46
                                    height: 42

                                    Rectangle {
                                        x: index % 4 === 0 ? 8 : 0
                                        width: 42; height: 38; radius: 2
                                        border.width: current ? 2 : 1
                                        border.color: current ? root.green
                                                             : (active ? "#ffe08a" : root.lineDark)
                                        gradient: Gradient {
                                            GradientStop {
                                                position: 0
                                                color: active ? "#ffe184" : "#454545"
                                            }
                                            GradientStop {
                                                position: 1
                                                color: active ? "#c78a17" : "#212121"
                                            }
                                        }
                                        Rectangle {
                                            anchors.left: parent.left
                                            anchors.right: parent.right
                                            anchors.top: parent.top
                                            anchors.leftMargin: 1
                                            anchors.rightMargin: 1
                                            anchors.topMargin: 1
                                            height: 1
                                            color: "#ffffff"
                                            opacity: active ? 0.55 : 0.18
                                        }
                                        Label {
                                            anchors.centerIn: parent
                                            text: active ? String(level) : "·"
                                            color: active ? root.ink : "#8d8d8d"
                                            font.family: "monospace"
                                            font.pixelSize: 11
                                            font.bold: active
                                        }
                                        ToolTip.visible: hovered
                                        ToolTip.text: qsTr("Step %1, velocity %2").arg(index + 1).arg(level)
                                    }
                                    MouseArea {
                                        anchors.fill: parent
                                        acceptedButtons: Qt.LeftButton | Qt.RightButton
                                        onClicked: function(mouse) {
                                            if (mouse.button === Qt.RightButton) {
                                                const next = level >= 120 ? 32 : Math.min(127, level + 32)
                                                backend.setVelocity(channel, index, next)
                                            } else {
                                                backend.toggleStep(channel, index)
                                            }
                                        }
                                        onWheel: function(wheel) {
                                            backend.setVelocity(channel, index, level + (wheel.angleDelta.y > 0 ? 8 : -8))
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                Item { Layout.fillHeight: true }
                Label {
                    text: "Space play/stop · Ctrl+Z undo · Ctrl+Y redo · Ctrl+S save · Ctrl+Shift+S save as · Ctrl+O open · Ctrl+E export"
                    color: "#a6a6a6"
                    font.pixelSize: 10
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }
            }
        }
    }

    FileDialog {
        id: openDialog
        title: qsTr("Open project")
        nameFilters: [qsTr("SL Beat3000 project (*.slb)")]
        onAccepted: {
            if (backend.dirty) openConfirm.open()
            else backend.load(selectedFile)
        }
    }
    Dialog {
        id: openConfirm
        title: qsTr("Discard unsaved changes?")
        modal: true; anchors.centerIn: parent
        standardButtons: Dialog.Ok | Dialog.Cancel
        Label { text: qsTr("Opening another project discards unsaved changes.") }
        onAccepted: backend.load(openDialog.selectedFile)
    }

    FileDialog {
        id: saveDialog
        title: qsTr("Save project as")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "slb"
        nameFilters: [qsTr("SL Beat3000 project (*.slb)")]
        onAccepted: {
            root.pendingSave = selectedFile
            if (fileExists(selectedFile)) overwriteConfirm.open()
            else backend.save(selectedFile, false)
        }
    }
    Dialog {
        id: overwriteConfirm
        title: qsTr("Overwrite existing file?")
        modal: true; anchors.centerIn: parent
        standardButtons: Dialog.Ok | Dialog.Cancel
        Label { text: qsTr("This replaces %1").arg(root.pendingSave) }
        onAccepted: backend.save(root.pendingSave, true)
    }

    FileDialog {
        id: exportDialog
        title: qsTr("Export WAV")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "wav"
        nameFilters: [qsTr("WAV audio (*.wav)")]
        onAccepted: {
            root.pendingSave = selectedFile
            if (fileExists(selectedFile)) exportOverwriteConfirm.open()
            else backend.exportWav(selectedFile, root.exportBars, false)
        }
    }
    Dialog {
        id: exportOverwriteConfirm
        title: qsTr("Overwrite existing WAV?")
        modal: true; anchors.centerIn: parent
        standardButtons: Dialog.Ok | Dialog.Cancel
        Label { text: qsTr("This replaces %1").arg(root.pendingSave) }
        onAccepted: backend.exportWav(root.pendingSave, root.exportBars, true)
    }

    Dialog {
        id: quitDialog
        title: qsTr("Quit with unsaved changes?")
        modal: true; anchors.centerIn: parent
        standardButtons: Dialog.Ok | Dialog.Cancel
        Label { text: qsTr("Save your work first if you want to keep it.") }
        onAccepted: Qt.quit()
    }

    function fileExists(url) {
        return backend.fileExists(url)
    }
}
