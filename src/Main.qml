import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Dialogs

ApplicationWindow {
    id: root
    width: 1180; height: 720; minimumWidth: 940; minimumHeight: 620
    visible: true
    title: "SL Beat3000 — beat workstation"
    Material.theme: Material.Dark
    Material.accent: "#ffd60a"
    color: "#15171c"

    property int revision: 0
    property url pendingSave: ""
    property int exportBars: 1

    Connections { target: backend; function onChanged() { root.revision++ } }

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
        anchors.margins: 16
        spacing: 10

        RowLayout {
            spacing: 14
            Label { text: "SL BEAT3000"; font.pixelSize: 24; font.bold: true; color: "#ffd60a" }
            Label { text: backend.dirty ? qsTr(" Unsaved") : qsTr(" Saved"); color: backend.dirty ? "#ff8a65" : "#81c784" }
            Item { Layout.fillWidth: true }
            Label { text: backend.projectPath ? backend.projectPath : qsTr("New project"); color: "#9aa0a6"; elide: Text.ElideLeft; Layout.maximumWidth: 320 }
        }

        Rectangle {
            Layout.fillWidth: true
            height: 52
            radius: 6
            color: "#20242c"
            RowLayout {
                anchors.fill: parent
                anchors.margins: 8
                spacing: 10
                Button {
                    text: backend.playing ? qsTr("Stop") : qsTr("Play")
                    highlighted: backend.playing
                    onClicked: backend.togglePlayback()
                }
                Button { text: qsTr("Restart"); onClicked: { backend.stop(); backend.togglePlayback() } }
                Label { text: qsTr("Tempo") }
                SpinBox {
                    from: 40; to: 240; value: backend.tempo; editable: true
                    onValueModified: backend.tempo = value
                }
                Label { text: "BPM" }
                Label { text: qsTr("Loop"); Layout.leftMargin: 8 }
                SpinBox {
                    from: 1; to: 4; value: backend.loopBars
                    onValueModified: backend.loopBars = value
                }
                Label { text: qsTr("bars") }
                Rectangle {
                    width: 28; height: 28; radius: 14
                    color: backend.playing ? "#ffd60a" : "#444a54"
                    Label {
                        anchors.centerIn: parent
                        text: backend.playing ? String(backend.playhead + 1) : "·"
                        color: backend.playing ? "#15171c" : "#aaa"
                        font.bold: true
                    }
                }
                Item { Layout.fillWidth: true }
                Button { text: qsTr("Undo"); enabled: backend.canUndo; onClicked: backend.undo() }
                Button { text: qsTr("Redo"); enabled: backend.canRedo; onClicked: backend.redo() }
                Button { text: qsTr("Autosave"); onClicked: backend.autosaveNow() }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            height: 40
            radius: 6
            color: backend.hasRecovery ? "#5d4037" : "#20242c"
            visible: backend.hasRecovery || backend.status.length > 0
            RowLayout {
                anchors.fill: parent
                anchors.margins: 6
                Label { text: backend.status; elide: Text.ElideRight; Layout.fillWidth: true }
                Button {
                    visible: backend.hasRecovery
                    text: qsTr("Restore")
                    onClicked: backend.restoreRecovery()
                }
                Button {
                    visible: backend.hasRecovery
                    text: qsTr("Discard")
                    onClicked: backend.dismissRecovery()
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Button { text: qsTr("Open…"); onClicked: openDialog.open() }
            Button { text: qsTr("Save"); onClicked: backend.saveCurrent() }
            Button { text: qsTr("Save as…"); onClicked: saveDialog.open() }
            Button { text: qsTr("Export WAV…"); onClicked: exportDialog.open() }
            Label { text: qsTr("Bars"); Layout.leftMargin: 8 }
            SpinBox { from: 1; to: 16; value: root.exportBars; onValueModified: root.exportBars = value }
            Item { Layout.fillWidth: true }
            Label { text: qsTr("Click: toggle  •  Right-click / wheel: velocity"); color: "#9aa0a6" }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: 6
            color: "#1b1e24"
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 8

                RowLayout {
                    Layout.fillWidth: true
                    Label { text: qsTr("CHANNEL RACK"); font.bold: true; color: "#ffd60a" }
                    Item { Layout.fillWidth: true }
                    Label { text: qsTr("Pattern steps 1–16 · loop %1 bar(s)").arg(backend.loopBars); color: "#9aa0a6" }
                }

                Repeater {
                    model: channelCount
                    delegate: RowLayout {
                        required property int index
                        property int channel: index
                        Layout.fillWidth: true
                        spacing: 6

                        Label {
                            text: backend.channelName(channel)
                            Layout.preferredWidth: 105
                            font.bold: true
                        }
                        Button {
                            text: "M"; checkable: true; checked: backend.channelMute(channel)
                            width: 36
                            onClicked: backend.toggleMute(channel)
                        }
                        Button {
                            text: "S"; checkable: true; checked: backend.channelSolo(channel)
                            width: 36
                            onClicked: backend.toggleSolo(channel)
                        }
                        Slider {
                            from: 0; to: 1; value: backend.channelGain(channel)
                            Layout.preferredWidth: 90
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
                                    height: 40

                                    Rectangle {
                                        x: index % 4 === 0 ? 8 : 0
                                        width: 42; height: 36; radius: 4
                                        color: active ? "#ffd60a" : (current ? "#4a4f59" : "#2c313a")
                                        border.color: current ? "#ffffff" : (active ? "#ffb300" : "#444a54")
                                        border.width: current ? 2 : 1
                                        Label {
                                            anchors.centerIn: parent
                                            text: active ? String(level) : "·"
                                            color: active ? "#15171c" : "#9aa0a6"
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
                    text: qsTr("Shortcuts: Space play/stop · Ctrl+Z undo · Ctrl+Y redo · Ctrl+S save · Ctrl+Shift+S save as · Ctrl+O open · Ctrl+E export")
                    color: "#8d949e"; wrapMode: Text.Wrap; Layout.fillWidth: true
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
