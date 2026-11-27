import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

ApplicationWindow {
    id: root
    width: 1180; height: 720; minimumWidth: 1000; minimumHeight: 660
    visible: true
    title: "SL Beat3000 — beat workstation"
    color: "#0f1012"

    // FL-inspired original skin: dark brushed panels, lime LEDs, amber steps.
    // No FL Studio code, artwork, fonts, or branding is used.
    readonly property color lime: "#a8f043"
    readonly property color amber: "#ffc938"
    readonly property color ink: "#0f1012"
    readonly property color panel: "#23262c"
    readonly property color panelDark: "#181a1f"
    readonly property color line: "#3b414b"
    readonly property color muted: "#8b939e"

    property int revision: 0
    property url pendingSave: ""
    property int exportBars: 1

    Connections { target: backend; function onChanged() { root.revision++ } }

    component RackButton: Item {
        id: button
        property string label: ""
        property bool active: false
        property bool warm: false
        signal clicked()
        implicitWidth: 84
        implicitHeight: 34

        Rectangle {
            anchors.fill: parent
            radius: 4
            border.width: 1
            border.color: button.active ? "#d8ff9b" : (button.warm ? "#a86a24" : "#4c535e")
            gradient: Gradient {
                GradientStop {
                    position: 0
                    color: button.active ? (button.warm ? "#ffb64a" : "#c8ff74") : "#343a43"
                }
                GradientStop {
                    position: 1
                    color: button.active ? (button.warm ? "#d98428" : "#79c427") : "#20242a"
                }
            }
        }
        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            height: 1
            color: button.active ? "#e8ffc4" : "#555c67"
            opacity: 0.8
        }
        Label {
            anchors.centerIn: parent
            text: button.label
            font.pixelSize: 12
            font.bold: true
            color: button.active ? "#101410" : "#d8dde4"
        }
        MouseArea {
            anchors.fill: parent
            onClicked: button.clicked()
        }
    }

    component LedDisplay: Rectangle {
        id: display
        property string value: ""
        property string unit: ""
        property int boxWidth: 84
        implicitWidth: boxWidth
        implicitHeight: 34
        radius: 3
        color: "#080a0b"
        border.color: "#3f474f"
        border.width: 1

        RowLayout {
            anchors.centerIn: parent
            spacing: 4
            Label {
                text: display.value
                color: root.lime
                font.family: "monospace"
                font.pixelSize: 16
                font.bold: true
            }
            Label {
                text: display.unit
                color: "#6f8b4c"
                font.family: "monospace"
                font.pixelSize: 9
            }
        }
        Rectangle {
            anchors.fill: parent
            anchors.margins: 2
            radius: 2
            color: "transparent"
            border.color: "#ffffff"
            border.width: 1
            opacity: 0.05
        }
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
        anchors.margins: 14
        spacing: 10

        // Title / status strip.
        Rectangle {
            Layout.fillWidth: true
            height: 48
            radius: 5
            color: root.panelDark
            border.color: root.line
            border.width: 1
            RowLayout {
                anchors.fill: parent
                anchors.margins: 8
                spacing: 10
                Rectangle { width: 6; height: 26; radius: 3; color: root.lime }
                Label {
                    text: "SL BEAT3000"
                    font.pixelSize: 20
                    font.bold: true
                    font.letterSpacing: 2
                    color: root.lime
                }
                Rectangle {
                    width: 78; height: 22; radius: 3
                    color: "#2c3138"; border.color: root.line; border.width: 1
                    Label {
                        anchors.centerIn: parent
                        text: "CH RACK"
                        font.pixelSize: 10
                        font.bold: true
                        color: "#c9d0d8"
                    }
                }
                Label {
                    text: backend.dirty ? qsTr("UNSAVED") : qsTr("SAVED")
                    font.pixelSize: 10
                    font.bold: true
                    color: backend.dirty ? "#ff9c6e" : root.lime
                }
                Item { Layout.fillWidth: true }
                Label {
                    text: backend.projectPath ? backend.projectPath : qsTr("New project")
                    color: root.muted
                    font.pixelSize: 11
                    elide: Text.ElideLeft
                    Layout.maximumWidth: 330
                }
            }
        }

        // Transport bar.
        Rectangle {
            Layout.fillWidth: true
            height: 62
            radius: 5
            color: root.panel
            border.color: root.line
            border.width: 1
            gradient: Gradient {
                GradientStop { position: 0; color: "#2b3037" }
                GradientStop { position: 1; color: "#1d2025" }
            }
            RowLayout {
                anchors.fill: parent
                anchors.margins: 10
                spacing: 8

                RackButton {
                    label: backend.playing ? qsTr("STOP") : qsTr("PLAY")
                    active: backend.playing
                    onClicked: backend.togglePlayback()
                }
                RackButton {
                    label: qsTr("RESTART")
                    onClicked: { backend.stop(); backend.togglePlayback() }
                }
                Rectangle { width: 1; height: 34; color: root.line }

                Label { text: qsTr("TEMPO"); color: root.muted; font.pixelSize: 10; font.bold: true }
                SpinBox {
                    from: 40; to: 240; value: backend.tempo; editable: true
                    Layout.preferredWidth: 110
                    onValueModified: backend.tempo = value
                    background: Rectangle {
                        radius: 3
                        color: "#080a0b"
                        border.color: root.line
                        border.width: 1
                    }
                    contentItem: TextInput {
                        text: displayText
                        color: root.lime
                        font.family: "monospace"
                        font.pixelSize: 15
                        font.bold: true
                        horizontalAlignment: Text.AlignRight
                        verticalAlignment: Text.AlignVCenter
                        readOnly: !editable
                        onEditingFinished: value = text
                    }
                }
                Label { text: "BPM"; color: "#6f8b4c"; font.pixelSize: 10; font.bold: true }

                Rectangle { width: 1; height: 34; color: root.line }
                Label { text: qsTr("LOOP"); color: root.muted; font.pixelSize: 10; font.bold: true }
                SpinBox {
                    from: 1; to: 4; value: backend.loopBars
                    Layout.preferredWidth: 70
                    onValueModified: backend.loopBars = value
                    background: Rectangle {
                        radius: 3
                        color: "#080a0b"
                        border.color: root.line
                        border.width: 1
                    }
                    contentItem: TextInput {
                        text: displayText
                        color: root.lime
                        font.family: "monospace"
                        font.pixelSize: 15
                        font.bold: true
                        horizontalAlignment: Text.AlignRight
                        verticalAlignment: Text.AlignVCenter
                        readOnly: true
                    }
                }
                Label { text: qsTr("BARS"); color: "#6f8b4c"; font.pixelSize: 10; font.bold: true }

                Rectangle {
                    width: 34; height: 34; radius: 17
                    color: backend.playing ? root.lime : "#20242a"
                    border.color: backend.playing ? "#e8ffc4" : root.line
                    border.width: 2
                    Label {
                        anchors.centerIn: parent
                        text: backend.playing ? String(backend.playhead + 1) : "·"
                        color: backend.playing ? root.ink : root.muted
                        font.family: "monospace"
                        font.pixelSize: 14
                        font.bold: true
                    }
                }

                Item { Layout.fillWidth: true }
                RackButton {
                    label: qsTr("UNDO")
                    onClicked: backend.undo()
                    opacity: backend.canUndo ? 1 : 0.45
                }
                RackButton {
                    label: qsTr("REDO")
                    onClicked: backend.redo()
                    opacity: backend.canRedo ? 1 : 0.45
                }
                RackButton {
                    label: qsTr("AUTOSAVE")
                    onClicked: backend.autosaveNow()
                }
            }
        }

        // File / export strip.
        Rectangle {
            Layout.fillWidth: true
            height: 48
            radius: 5
            color: root.panelDark
            border.color: root.line
            border.width: 1
            RowLayout {
                anchors.fill: parent
                anchors.margins: 8
                spacing: 6
                RackButton { label: qsTr("OPEN"); onClicked: openDialog.open() }
                RackButton { label: qsTr("SAVE"); onClicked: backend.saveCurrent() }
                RackButton { label: qsTr("SAVE AS"); onClicked: saveDialog.open() }
                RackButton { label: qsTr("EXPORT WAV"); active: true; onClicked: exportDialog.open() }
                Label { text: qsTr("BARS"); color: root.muted; font.pixelSize: 10; font.bold: true; Layout.leftMargin: 8 }
                SpinBox {
                    from: 1; to: 16; value: root.exportBars
                    Layout.preferredWidth: 70
                    onValueModified: root.exportBars = value
                    background: Rectangle { radius: 3; color: "#080a0b"; border.color: root.line; border.width: 1 }
                    contentItem: TextInput {
                        text: displayText
                        color: root.lime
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
                    text: qsTr("CLICK step  •  RIGHT-CLICK / WHEEL velocity")
                    color: root.muted
                    font.pixelSize: 11
                }
            }
        }

        // Recovery / status strip.
        Rectangle {
            Layout.fillWidth: true
            height: backend.hasRecovery || backend.status.length > 0 ? 38 : 0
            visible: height > 0
            radius: 4
            color: backend.hasRecovery ? "#4d3527" : root.panelDark
            border.color: backend.hasRecovery ? "#a86a24" : root.line
            border.width: 1
            RowLayout {
                anchors.fill: parent
                anchors.margins: 6
                spacing: 8
                Rectangle {
                    width: 8; height: 8; radius: 4
                    color: backend.hasRecovery ? root.amber : root.lime
                }
                Label {
                    text: backend.status
                    color: "#e4e9ee"
                    font.pixelSize: 11
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
                RackButton {
                    visible: backend.hasRecovery
                    label: qsTr("RESTORE")
                    warm: true
                    onClicked: backend.restoreRecovery()
                }
                RackButton {
                    visible: backend.hasRecovery
                    label: qsTr("DISCARD")
                    onClicked: backend.dismissRecovery()
                }
            }
        }

        // Channel rack.
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: 5
            color: root.panel
            border.color: root.line
            border.width: 1
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 8

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    Rectangle { width: 6; height: 20; radius: 3; color: root.amber }
                    Label {
                        text: qsTr("CHANNEL RACK")
                        font.pixelSize: 14
                        font.bold: true
                        font.letterSpacing: 1.5
                        color: "#e7ecf1"
                    }
                    Rectangle {
                        width: 70; height: 20; radius: 3
                        color: "#121417"; border.color: root.line; border.width: 1
                        Label {
                            anchors.centerIn: parent
                            text: "PAT 01"
                            font.family: "monospace"
                            font.pixelSize: 10
                            color: root.lime
                        }
                    }
                    Item { Layout.fillWidth: true }
                    Label {
                        text: qsTr("Pattern steps 1–16 · loop %1 bar(s)").arg(backend.loopBars)
                        color: root.muted
                        font.pixelSize: 11
                    }
                }

                // 16-step ruler.
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    Item { Layout.preferredWidth: 308 }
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
                                color: index % 4 === 0 ? root.amber : root.muted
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

                        // Channel button.
                        Rectangle {
                            Layout.preferredWidth: 118
                            Layout.preferredHeight: 42
                            radius: 4
                            color: "#171a1f"
                            border.color: "#4a515c"
                            border.width: 1
                            RowLayout {
                                anchors.fill: parent
                                anchors.margins: 6
                                spacing: 6
                                Rectangle {
                                    width: 5; height: 26; radius: 2
                                    color: channel === 0 ? root.lime
                                         : channel === 1 ? "#ff8a65"
                                         : channel === 2 ? "#64b5f6"
                                         : "#ba9cff"
                                }
                                Label {
                                    text: backend.channelName(channel)
                                    color: "#e9eef3"
                                    font.pixelSize: 11
                                    font.bold: true
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                            }
                        }

                        RackButton {
                            label: "M"
                            active: backend.channelMute(channel)
                            warm: true
                            implicitWidth: 36
                            onClicked: backend.toggleMute(channel)
                        }
                        RackButton {
                            label: "S"
                            active: backend.channelSolo(channel)
                            implicitWidth: 36
                            onClicked: backend.toggleSolo(channel)
                        }

                        Slider {
                            from: 0; to: 1
                            value: backend.channelGain(channel)
                            Layout.preferredWidth: 100
                            Layout.preferredHeight: 28
                            background: Rectangle {
                                anchors.centerIn: parent
                                width: parent.width - 10
                                height: 6
                                radius: 3
                                color: "#0a0c0e"
                                border.color: root.line
                                border.width: 1
                            }
                            handle: Rectangle {
                                x: parent.leftPadding + value * (parent.availableWidth - width)
                                y: parent.topPadding + availableHeight / 2 - height / 2
                                width: 13; height: 22; radius: 3
                                color: "#cdd4dc"
                                border.color: "#6a737f"
                                border.width: 1
                            }
                            onValueChanged: backend.setChannelGain(channel, value)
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
                                        width: 42; height: 38; radius: 3
                                        border.width: current ? 2 : 1
                                        border.color: current ? "#ffffff"
                                                             : (active ? "#ffdd7a" : "#454c56")
                                        gradient: Gradient {
                                            GradientStop {
                                                position: 0
                                                color: active ? "#ffe073" : "#2b3037"
                                            }
                                            GradientStop {
                                                position: 1
                                                color: active ? "#d99a1f" : "#1a1d22"
                                            }
                                        }
                                        Rectangle {
                                            anchors.left: parent.left
                                            anchors.right: parent.right
                                            anchors.top: parent.top
                                            height: 1
                                            color: active ? "#fff3c4" : "#515965"
                                            opacity: 0.75
                                        }
                                        Label {
                                            anchors.centerIn: parent
                                            text: active ? String(level) : "·"
                                            color: active ? root.ink : "#6f7782"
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
                    text: qsTr("Space play/stop · Ctrl+Z undo · Ctrl+Y redo · Ctrl+S save · Ctrl+Shift+S save as · Ctrl+O open · Ctrl+E export")
                    color: "#737b86"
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
