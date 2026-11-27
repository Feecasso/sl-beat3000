import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

ApplicationWindow {
    id: root
    width: 1320; height: 780; minimumWidth: 1120; minimumHeight: 680
    visible: true
    title: "SL Beat3000 — music workstation"
    color: "#303032"

    readonly property color yellow: "#ffcc33"
    readonly property color green: "#7bd34b"
    readonly property color red: "#d85d43"
    readonly property color ink: "#161718"
    readonly property color lineDark: "#1e1f21"
    readonly property color lineLight: "#757575"

    property int revision: 0
    property int workspace: 0
    property int selectedChannel: 0
    property int pianoLow: 48
    property int pianoRows: 36
    property int viewBars: 8
    property int exportBars: 1
    property url pendingSave: ""

    Connections {
        target: backend
        function onChanged() { root.revision++ }
    }

    function clamp(value, low, high) { return Math.max(low, Math.min(high, value)) }

    function noteIndexAt(channel, step) {
        root.revision
        for (var i = 0; i < backend.noteCount(); ++i)
            if (backend.noteChannel(i) === channel && backend.noteStart(i) === step) return i
        return -1
    }

    function ghostAt(pitch, step) {
        root.revision
        for (var i = 0; i < backend.noteCount(); ++i)
            if (backend.noteChannel(i) !== root.selectedChannel &&
                backend.notePitch(i) === pitch && backend.noteStart(i) === step) return true
        return false
    }

    function clipAt(track, bar) {
        root.revision
        for (var i = 0; i < backend.clipCount(); ++i)
            if (backend.clipTrack(i) === track && backend.clipStartBar(i) === bar) return i
        return -1
    }

    component RackButton: Item {
        id: button
        property string label: ""
        property bool active: false
        property string tone: "neutral"
        signal clicked()
        implicitWidth: 82
        implicitHeight: 32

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
                font.pixelSize: 11
                font.bold: true
                color: button.active ? root.ink : "#e6e6e6"
            }
        }
        MouseArea { anchors.fill: parent; onClicked: button.clicked() }
    }

    component Knob: Item {
        id: knob
        property real value: 0.5
        property real minimum: 0.0
        property real maximum: 1.0
        property string label: ""
        signal changed(real newValue)
        implicitWidth: 46
        implicitHeight: 48

        property real normalized: (knob.value - knob.minimum) /
                                  Math.max(0.0001, knob.maximum - knob.minimum)
        property real angle: -135 + knob.normalized * 270
        property real radians: (knob.angle - 90) * Math.PI / 180

        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            y: 1
            width: 34; height: 34; radius: 17
            border.width: 1
            border.color: root.lineDark
            gradient: Gradient {
                GradientStop { position: 0; color: "#6b6b6b" }
                GradientStop { position: 1; color: "#2e2e2e" }
            }
            Rectangle {
                x: parent.width / 2 + Math.cos(knob.radians) * 11 - 2
                y: parent.height / 2 + Math.sin(knob.radians) * 11 - 2
                width: 4; height: 4; radius: 2
                color: knob.normalized > 0.01 ? root.yellow : "#9a9a9a"
            }
        }
        Label {
            anchors.bottom: parent.bottom
            anchors.horizontalCenter: parent.horizontalCenter
            text: knob.label
            color: "#c8c8c8"
            font.pixelSize: 9
        }
        MouseArea {
            id: knobArea
            anchors.fill: parent
            hoverEnabled: true
            property real startY: 0
            property real startValue: 0
            onPressed: {
                startY = mouseY
                startValue = knob.normalized
                mouse.accepted = true
            }
            onPositionChanged: {
                if (!pressed) return
                const next = root.clamp(startValue + (startY - mouseY) / 140.0, 0, 1)
                knob.changed(knob.minimum + next * (knob.maximum - knob.minimum))
            }
            onWheel: {
                const next = root.clamp(knob.normalized +
                                        (wheel.angleDelta.y > 0 ? 0.05 : -0.05), 0, 1)
                knob.changed(knob.minimum + next * (knob.maximum - knob.minimum))
            }
        }
        ToolTip.visible: knobArea.hovered
        ToolTip.text: "%1 %2".arg(knob.label).arg(Math.round(knob.value * 100) / 100)
    }

    onClosing: function(close) {
        close.accepted = false
        if (backend.dirty) quitDialog.open()
        else Qt.quit()
    }

    Shortcut { sequence: "Space"; context: Qt.ApplicationShortcut; onActivated: backend.togglePlayback() }
    Shortcut { sequence: "L"; context: Qt.ApplicationShortcut; onActivated: backend.stop() }
    Shortcut { sequence: "R"; context: Qt.ApplicationShortcut; onActivated: { backend.stop(); backend.togglePlayback() } }
    Shortcut { sequence: "Ctrl+Z"; context: Qt.ApplicationShortcut; onActivated: backend.undo() }
    Shortcut { sequence: "Ctrl+Y"; context: Qt.ApplicationShortcut; onActivated: backend.redo() }
    Shortcut { sequence: "Ctrl+Shift+Z"; context: Qt.ApplicationShortcut; onActivated: backend.redo() }
    Shortcut { sequence: "Ctrl+S"; context: Qt.ApplicationShortcut; onActivated: backend.saveCurrent() }
    Shortcut { sequence: "Ctrl+Shift+S"; context: Qt.ApplicationShortcut; onActivated: saveDialog.open() }
    Shortcut { sequence: "Ctrl+O"; context: Qt.ApplicationShortcut; onActivated: openDialog.open() }
    Shortcut { sequence: "Ctrl+E"; context: Qt.ApplicationShortcut; onActivated: exportDialog.open() }
    Shortcut { sequence: "F5"; context: Qt.ApplicationShortcut; onActivated: root.workspace = 2 }
    Shortcut { sequence: "F6"; context: Qt.ApplicationShortcut; onActivated: root.workspace = 0 }
    Shortcut { sequence: "F7"; context: Qt.ApplicationShortcut; onActivated: root.workspace = 1 }
    Shortcut { sequence: "F9"; context: Qt.ApplicationShortcut; onActivated: root.workspace = 3 }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 10
        spacing: 7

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
                anchors.margins: 6
                spacing: 7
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
                    font.pixelSize: 15
                    font.bold: true
                    font.letterSpacing: 1.2
                    color: "#f0f0f0"
                }
                RackButton {
                    label: backend.playing ? "■ STOP" : "▶ PLAY"
                    tone: "green"; active: backend.playing
                    implicitWidth: 88
                    onClicked: backend.togglePlayback()
                }
                RackButton {
                    label: "↺"
                    tone: "yellow"; implicitWidth: 36
                    onClicked: { backend.stop(); backend.togglePlayback() }
                }
                RackButton {
                    label: backend.songMode ? "SONG" : "PAT"
                    tone: "yellow"; active: true; implicitWidth: 58
                    onClicked: backend.setSongMode(!backend.songMode)
                }
                Label { text: "PATTERN"; font.pixelSize: 9; color: "#d2d2d2"; font.bold: true }
                SpinBox {
                    from: 1; to: Math.max(1, backend.patternCount)
                    value: backend.activePattern + 1
                    implicitWidth: 62
                    onValueModified: backend.selectPattern(value - 1)
                    background: Rectangle { radius: 2; color: "#0d0f0e"; border.color: root.lineDark; border.width: 2 }
                    contentItem: TextInput {
                        text: displayText; color: root.green
                        font.family: "monospace"; font.pixelSize: 14; font.bold: true
                        horizontalAlignment: Text.AlignRight; verticalAlignment: Text.AlignVCenter
                        readOnly: true
                    }
                }
                Label {
                    text: backend.patternName(backend.activePattern)
                    color: "#e8e8e8"; font.pixelSize: 11
                    elide: Text.ElideRight; Layout.maximumWidth: 130
                }
                RackButton { label: "+"; implicitWidth: 32; onClicked: backend.addPattern() }
                RackButton { label: "CPY"; implicitWidth: 42; onClicked: backend.duplicatePattern() }
                Rectangle { width: 1; height: 30; color: root.lineDark }
                Label { text: "BPM"; font.pixelSize: 9; color: "#d2d2d2"; font.bold: true }
                SpinBox {
                    from: 40; to: 240; value: backend.tempo; editable: true
                    implicitWidth: 74
                    onValueModified: backend.tempo = value
                    background: Rectangle { radius: 2; color: "#0d0f0e"; border.color: root.lineDark; border.width: 2 }
                    contentItem: TextInput {
                        text: displayText; color: root.green
                        font.family: "monospace"; font.pixelSize: 14; font.bold: true
                        horizontalAlignment: Text.AlignRight; verticalAlignment: Text.AlignVCenter
                        readOnly: !editable
                        onEditingFinished: value = text
                    }
                }
                Item { Layout.fillWidth: true }
                Label {
                    text: backend.dirty ? "[ UNSAVED ]" : "[ SAVED ]"
                    color: backend.dirty ? "#ff9d7c" : root.green
                    font.pixelSize: 10; font.bold: true
                }
                RackButton { label: "UNDO"; implicitWidth: 58; onClicked: backend.undo(); opacity: backend.canUndo ? 1 : 0.5 }
                RackButton { label: "REDO"; implicitWidth: 58; onClicked: backend.redo(); opacity: backend.canRedo ? 1 : 0.5 }
                RackButton { label: "SAVE"; implicitWidth: 58; onClicked: backend.saveCurrent() }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            height: 38
            radius: 3
            border.width: 1
            border.color: root.lineDark
            color: "#373739"
            RowLayout {
                anchors.fill: parent
                anchors.margins: 5
                spacing: 5
                RackButton { label: "F6 RACK"; active: root.workspace === 0; implicitWidth: 82; onClicked: root.workspace = 0 }
                RackButton { label: "F7 PIANO"; active: root.workspace === 1; implicitWidth: 88; onClicked: root.workspace = 1 }
                RackButton { label: "F5 PLAYLIST"; active: root.workspace === 2; implicitWidth: 100; onClicked: root.workspace = 2 }
                RackButton { label: "F9 MIXER"; active: root.workspace === 3; implicitWidth: 90; onClicked: root.workspace = 3 }
                Rectangle { width: 1; height: 24; color: root.lineDark }
                RackButton { label: "OPEN"; implicitWidth: 58; onClicked: openDialog.open() }
                RackButton { label: "SAVE AS"; implicitWidth: 72; onClicked: saveDialog.open() }
                RackButton { label: "EXPORT WAV"; tone: "yellow"; active: true; implicitWidth: 104; onClicked: exportDialog.open() }
                SpinBox {
                    from: 1; to: 16; value: root.exportBars
                    implicitWidth: 56
                    onValueModified: root.exportBars = value
                    background: Rectangle { radius: 2; color: "#0d0f0e"; border.color: root.lineDark; border.width: 2 }
                    contentItem: TextInput {
                        text: displayText; color: root.green
                        font.family: "monospace"; font.pixelSize: 12; font.bold: true
                        horizontalAlignment: Text.AlignRight; verticalAlignment: Text.AlignVCenter
                        readOnly: true
                    }
                }
                Label { text: "BARS EXPORT"; color: "#bdbdbd"; font.pixelSize: 10 }
                Item { Layout.fillWidth: true }
                RackButton { label: "AUTOSAVE"; tone: "yellow"; implicitWidth: 86; onClicked: backend.autosaveNow() }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            height: backend.hasRecovery || backend.status.length > 0 ? 30 : 0
            visible: height > 0
            radius: 3
            border.width: 1
            border.color: backend.hasRecovery ? "#a06a22" : root.lineDark
            color: backend.hasRecovery ? "#4a3722" : "#333335"
            RowLayout {
                anchors.fill: parent
                anchors.margins: 4
                spacing: 7
                Rectangle { width: 7; height: 7; radius: 4; color: backend.hasRecovery ? root.yellow : root.green }
                Label { text: backend.status; color: "#efefef"; font.pixelSize: 10; elide: Text.ElideRight; Layout.fillWidth: true }
                RackButton { visible: backend.hasRecovery; label: "RESTORE"; tone: "yellow"; implicitWidth: 76; onClicked: backend.restoreRecovery() }
                RackButton { visible: backend.hasRecovery; label: "DISCARD"; implicitWidth: 76; onClicked: backend.dismissRecovery() }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 7

            Rectangle {
                Layout.preferredWidth: 176
                Layout.fillHeight: true
                radius: 3
                border.width: 1
                border.color: root.lineDark
                color: "#3a3a3c"
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 8
                    spacing: 5
                    Label { text: "BROWSER"; color: root.yellow; font.pixelSize: 11; font.bold: true; font.letterSpacing: 1 }
                    Rectangle { Layout.fillWidth: true; height: 1; color: root.lineDark }
                    Label { text: "PATTERNS"; color: "#c8c8c8"; font.pixelSize: 9; font.bold: true }
                    Repeater {
                        model: backend.patternCount
                        delegate: RackButton {
                            required property int index
                            Layout.fillWidth: true
                            label: backend.patternName(index)
                            active: backend.activePattern === index
                            tone: "yellow"
                            onClicked: backend.selectPattern(index)
                        }
                    }
                    Rectangle { Layout.fillWidth: true; height: 1; color: root.lineDark }
                    Label { text: "CHANNELS"; color: "#c8c8c8"; font.pixelSize: 9; font.bold: true }
                    Repeater {
                        model: backend.channelCount
                        delegate: RackButton {
                            required property int index
                            Layout.fillWidth: true
                            label: backend.channelName(index)
                            active: root.selectedChannel === index
                            onClicked: { root.selectedChannel = index }
                        }
                    }
                    Item { Layout.fillHeight: true }
                    Label {
                        text: "Drag-free workflow:\nclick place · right-click erase\nwheel edits value"
                        color: "#a8a8a8"; font.pixelSize: 9; wrapMode: Text.Wrap
                    }
                }
            }

            StackLayout {
                id: pages
                Layout.fillWidth: true
                Layout.fillHeight: true
                currentIndex: root.workspace

                // Channel rack + step sequencer.
                Rectangle {
                    radius: 3
                    border.width: 1
                    border.color: root.lineDark
                    color: "#343436"
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 9
                        spacing: 6
                        RowLayout {
                            Layout.fillWidth: true
                            Rectangle { width: 5; height: 18; color: root.yellow }
                            Label { text: "CHANNEL RACK"; font.pixelSize: 12; font.bold: true; color: "#f0f0f0" }
                            Label {
                                text: "Pattern %1 · %2 steps".arg(backend.activePattern + 1).arg(backend.stepsPerBar)
                                color: "#bdbdbd"; font.pixelSize: 10
                            }
                            Item { Layout.fillWidth: true }
                            Label { text: "SWING"; font.pixelSize: 9; color: "#d2d2d2"; font.bold: true }
                            SpinBox {
                                from: 0; to: 60; value: backend.patternSwing(backend.activePattern)
                                implicitWidth: 56
                                onValueModified: backend.setSwing(value)
                                background: Rectangle { radius: 2; color: "#0d0f0e"; border.color: root.lineDark; border.width: 2 }
                                contentItem: TextInput {
                                    text: displayText; color: root.green
                                    font.family: "monospace"; font.pixelSize: 12; font.bold: true
                                    horizontalAlignment: Text.AlignRight; verticalAlignment: Text.AlignVCenter
                                    readOnly: true
                                }
                            }
                            RackButton { label: "+ CHANNEL"; tone: "yellow"; implicitWidth: 98; onClicked: backend.addChannel() }
                        }
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            radius: 2
                            color: "#262628"
                            Flickable {
                                anchors.fill: parent
                                anchors.margins: 5
                                contentWidth: rackColumns.implicitWidth
                                contentHeight: rackRows.implicitHeight
                                clip: true
                                Column {
                                    id: rackRows
                                    spacing: 3
                                    Row {
                                        spacing: 3
                                        Item { width: 108; height: 18 }
                                        Item { width: 34; height: 18 }
                                        Item { width: 34; height: 18 }
                                        Item { width: 46; height: 18 }
                                        Item { width: 46; height: 18 }
                                        Repeater {
                                            model: backend.stepsPerBar
                                            delegate: Label {
                                                required property int index
                                                width: 34; height: 18
                                                text: String(index + 1)
                                                color: index % 4 === 0 ? root.yellow : "#a8a8a8"
                                                font.family: "monospace"; font.pixelSize: 9
                                                horizontalAlignment: Text.AlignCenter
                                            }
                                        }
                                    }
                                    Repeater {
                                        model: backend.channelCount
                                        delegate: Row {
                                            required property int index
                                            property int channel: index
                                            spacing: 3
                                            Rectangle {
                                                width: 108; height: 34; radius: 2
                                                border.width: 1; border.color: root.lineDark
                                                color: root.selectedChannel === channel ? "#5c5232" : "#4a4a4c"
                                                RowLayout {
                                                    anchors.fill: parent
                                                    anchors.margins: 3
                                                    Rectangle { width: 4; height: 24; color: channel % 2 === 0 ? root.yellow : "#8fb7d8" }
                                                    Label {
                                                        text: backend.channelName(channel)
                                                        color: "#f2f2f2"; font.pixelSize: 9; font.bold: true
                                                        elide: Text.ElideRight; Layout.fillWidth: true
                                                    }
                                                }
                                                MouseArea {
                                                    anchors.fill: parent
                                                    onClicked: root.selectedChannel = channel
                                                }
                                            }
                                            RackButton {
                                                label: "M"; tone: "red"; active: backend.channelMute(channel)
                                                width: 34; onClicked: backend.toggleMute(channel)
                                            }
                                            RackButton {
                                                label: "S"; tone: "yellow"; active: backend.channelSolo(channel)
                                                width: 34; onClicked: backend.toggleSolo(channel)
                                            }
                                            Knob {
                                                value: backend.channelGain(channel)
                                                onChanged: function(v) { backend.setChannelGain(channel, v) }
                                            }
                                            Knob {
                                                value: backend.channelPan(channel); minimum: -1; maximum: 1; label: "PAN"
                                                onChanged: function(v) { backend.setChannelPan(channel, v) }
                                            }
                                            Repeater {
                                                model: backend.stepsPerBar
                                                delegate: Item {
                                                    required property int index
                                                    property bool on: { root.revision; return backend.stepOn(channel, index) }
                                                    property int level: { root.revision; return backend.velocity(channel, index) }
                                                    property bool current: backend.playing && backend.playhead === index
                                                    width: 34; height: 34
                                                    Rectangle {
                                                        anchors.fill: parent
                                                        anchors.margins: 2
                                                        radius: 2
                                                        border.width: current ? 2 : 1
                                                        border.color: current ? root.green : (on ? "#ffe08a" : root.lineDark)
                                                        color: on ? (index % 4 === 0 ? "#ffd35e" : "#e9a832")
                                                                   : (index % 4 === 0 ? "#3b3b3d" : "#2d2d2f")
                                                        Label {
                                                            anchors.centerIn: parent
                                                            text: on ? String(level) : "·"
                                                            font.family: "monospace"; font.pixelSize: 9
                                                            color: on ? root.ink : "#777"
                                                        }
                                                    }
                                                    MouseArea {
                                                        anchors.fill: parent
                                                        acceptedButtons: Qt.LeftButton | Qt.RightButton
                                                        onClicked: function(mouse) {
                                                            if (mouse.button === Qt.RightButton)
                                                                backend.setStepVelocity(channel, index, level >= 120 ? 32 : level + 32)
                                                            else
                                                                backend.toggleStep(channel, index)
                                                        }
                                                        onWheel: function(wheel) {
                                                            backend.setStepVelocity(channel, index, level + (wheel.angleDelta.y > 0 ? 8 : -8))
                                                        }
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                                Component.onCompleted: rackColumns.implicitWidth = rackRows.implicitWidth
                            }
                            Item { id: rackColumns; property int implicitWidth: 600 }
                        }
                        Label {
                            text: "Click toggles steps · right-click / wheel sets velocity · knobs set gain and pan"
                            color: "#a6a6a6"; font.pixelSize: 9
                        }
                    }
                }

                // Piano roll.
                Rectangle {
                    radius: 3
                    border.width: 1
                    border.color: root.lineDark
                    color: "#343436"
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 9
                        spacing: 6
                        RowLayout {
                            Layout.fillWidth: true
                            Rectangle { width: 5; height: 18; color: root.green }
                            Label { text: "PIANO ROLL"; font.pixelSize: 12; font.bold: true; color: "#f0f0f0" }
                            Label {
                                text: "Channel: " + backend.channelName(root.selectedChannel)
                                color: "#bdbdbd"; font.pixelSize: 10
                            }
                            Item { Layout.fillWidth: true }
                            Label { text: "STEP RESOLUTION"; font.pixelSize: 9; color: "#d2d2d2"; font.bold: true }
                            SpinBox {
                                from: 16; to: 64; value: backend.stepsPerBar
                                implicitWidth: 62
                                onValueModified: backend.setStepsPerBar(value)
                                background: Rectangle { radius: 2; color: "#0d0f0e"; border.color: root.lineDark; border.width: 2 }
                                contentItem: TextInput {
                                    text: displayText; color: root.green
                                    font.family: "monospace"; font.pixelSize: 12; font.bold: true
                                    horizontalAlignment: Text.AlignRight; verticalAlignment: Text.AlignVCenter
                                    readOnly: true
                                }
                            }
                            RackButton { label: "LOGIC"; tone: "yellow"; implicitWidth: 62; onClicked: backend.duplicatePattern() }
                        }
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            radius: 2
                            color: "#242426"
                            Flickable {
                                anchors.fill: parent
                                anchors.margins: 4
                                contentWidth: 92 + backend.stepsPerBar * 30
                                contentHeight: root.pianoRows * 18
                                clip: true
                                Column {
                                    Repeater {
                                        model: root.pianoRows
                                        delegate: Row {
                                            required property int index
                                            property int pitch: root.pianoLow + root.pianoRows - 1 - index
                                            property bool black: [1, 3, 6, 8, 10].includes(pitch % 12)
                                            Rectangle {
                                                width: 88; height: 18
                                                color: black ? "#1b1b1d" : "#d7d7d3"
                                                Label {
                                                    anchors.right: parent.right
                                                    anchors.rightMargin: 4
                                                    anchors.verticalCenter: parent.verticalCenter
                                                    text: pitch % 12 === 0 ? "C" + Math.floor(pitch / 12 - 1) : ""
                                                    color: "#333"; font.pixelSize: 8; font.bold: true
                                                }
                                            }
                                            Repeater {
                                                model: backend.stepsPerBar
                                                delegate: Item {
                                                    required property int index
                                                    property int noteIndex: root.noteIndexAt(root.selectedChannel, index)
                                                    property bool ghost: root.ghostAt(pitch, index)
                                                    property int velocity: noteIndex >= 0 ? backend.noteVelocity(noteIndex) : 0
                                                    width: 30; height: 18
                                                    Rectangle {
                                                        anchors.fill: parent
                                                        anchors.margins: 1
                                                        color: noteIndex >= 0 ? root.yellow
                                                             : ghost ? "#6d5f34"
                                                             : black ? "#29292b" : "#3a3a3c"
                                                        border.width: backend.playing && backend.playhead === index ? 1 : 0
                                                        border.color: root.green
                                                        Label {
                                                            anchors.centerIn: parent
                                                            visible: noteIndex >= 0
                                                            text: String(velocity)
                                                            font.pixelSize: 7; font.bold: true; color: root.ink
                                                        }
                                                    }
                                                    MouseArea {
                                                        anchors.fill: parent
                                                        acceptedButtons: Qt.LeftButton | Qt.RightButton
                                                        onClicked: function(mouse) {
                                                            if (mouse.button === Qt.RightButton) {
                                                                if (noteIndex >= 0) backend.removeNote(noteIndex)
                                                            } else if (noteIndex >= 0) {
                                                                if (mouse.modifiers & Qt.ShiftModifier)
                                                                    backend.removeNote(noteIndex)
                                                                else
                                                                    backend.setNotePitch(noteIndex, pitch)
                                                            } else {
                                                                backend.addNote(root.selectedChannel, index, 2, pitch, 96)
                                                            }
                                                        }
                                                        onWheel: function(wheel) {
                                                            if (noteIndex >= 0)
                                                                backend.setNoteVelocity(noteIndex, velocity + (wheel.angleDelta.y > 0 ? 8 : -8))
                                                        }
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                        Label {
                            text: "Click draws/moves notes · Shift+click erases · right-click erases · wheel sets velocity · yellow = active channel, brown = ghost notes"
                            color: "#a6a6a6"; font.pixelSize: 9; wrapMode: Text.Wrap
                        }
                    }
                }

                // Playlist arrangement.
                Rectangle {
                    radius: 3
                    border.width: 1
                    border.color: root.lineDark
                    color: "#343436"
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 9
                        spacing: 6
                        RowLayout {
                            Layout.fillWidth: true
                            Rectangle { width: 5; height: 18; color: root.yellow }
                            Label { text: "PLAYLIST"; font.pixelSize: 12; font.bold: true; color: "#f0f0f0" }
                            Label {
                                text: backend.songMode ? "SONG MODE" : "PATTERN MODE — clips audible in Song mode"
                                color: backend.songMode ? root.green : "#bdbdbd"; font.pixelSize: 10
                            }
                            Item { Layout.fillWidth: true }
                            RackButton { label: "−"; implicitWidth: 30; onClicked: root.viewBars = Math.max(4, root.viewBars - 4) }
                            Label { text: "BARS " + root.viewBars; font.pixelSize: 10; color: "#d2d2d2" }
                            RackButton { label: "+"; implicitWidth: 30; onClicked: root.viewBars = Math.min(32, root.viewBars + 4) }
                        }
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            radius: 2
                            color: "#242426"
                            Flickable {
                                anchors.fill: parent
                                anchors.margins: 4
                                contentWidth: 88 + root.viewBars * 46
                                contentHeight: Math.max(1, backend.mixerTrackCount - 1) * 36
                                clip: true
                                Column {
                                    Repeater {
                                        model: Math.max(1, backend.mixerTrackCount - 1)
                                        delegate: Row {
                                            required property int index
                                            property int track: index + 1
                                            Rectangle {
                                                width: 84; height: 36
                                                color: "#3b3b3d"
                                                Label {
                                                    anchors.left: parent.left
                                                    anchors.leftMargin: 5
                                                    anchors.verticalCenter: parent.verticalCenter
                                                    text: backend.mixerName(track)
                                                    font.pixelSize: 9; color: "#e0e0e0"; elide: Text.ElideRight
                                                    width: 74
                                                }
                                            }
                                            Repeater {
                                                model: root.viewBars
                                                delegate: Item {
                                                    required property int index
                                                    property int clipIndex: root.clipAt(track, index)
                                                    width: 46; height: 36
                                                    Rectangle {
                                                        anchors.fill: parent
                                                        anchors.margins: 2
                                                        radius: 2
                                                        color: clipIndex >= 0
                                                               ? ["#ffcc33", "#e07a52", "#6fb7dd", "#b79be8", "#7bd34b",
                                                                  "#d85d43", "#8ec5a1", "#c6a3d8"][backend.clipColor(clipIndex) % 8]
                                                               : (index % 4 === 0 ? "#343436" : "#2c2c2e")
                                                        opacity: clipIndex >= 0 && backend.clipMute(clipIndex) ? 0.35 : 1
                                                        Label {
                                                            anchors.centerIn: parent
                                                            visible: clipIndex >= 0
                                                            text: backend.patternName(backend.clipPattern(clipIndex))
                                                            font.pixelSize: 8; font.bold: true; color: root.ink
                                                            elide: Text.ElideRight; width: 40
                                                            horizontalAlignment: Text.AlignCenter
                                                        }
                                                    }
                                                    MouseArea {
                                                        anchors.fill: parent
                                                        acceptedButtons: Qt.LeftButton | Qt.RightButton
                                                        onClicked: function(mouse) {
                                                            if (mouse.button === Qt.RightButton) {
                                                                if (clipIndex >= 0) backend.removeClip(clipIndex)
                                                            } else if (clipIndex >= 0) {
                                                                backend.resizeClip(clipIndex, backend.clipLengthBars(clipIndex) + 1)
                                                            } else {
                                                                backend.addClip(track, backend.activePattern, index, 1)
                                                            }
                                                        }
                                                        onWheel: function(wheel) {
                                                            if (clipIndex >= 0)
                                                                backend.resizeClip(clipIndex, backend.clipLengthBars(clipIndex) + (wheel.angleDelta.y > 0 ? 1 : -1))
                                                        }
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                        Label {
                            text: "Click places active pattern · click existing clip extends it · right-click deletes · wheel resizes · F5/F6/F7/F9 switch windows"
                            color: "#a6a6a6"; font.pixelSize: 9; wrapMode: Text.Wrap
                        }
                    }
                }

                // Mixer console.
                Rectangle {
                    radius: 3
                    border.width: 1
                    border.color: root.lineDark
                    color: "#343436"
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 9
                        spacing: 6
                        RowLayout {
                            Layout.fillWidth: true
                            Rectangle { width: 5; height: 18; color: root.green }
                            Label { text: "MIXER"; font.pixelSize: 12; font.bold: true; color: "#f0f0f0" }
                            Label { text: backend.mixerTrackCount + " tracks · master at left"; color: "#bdbdbd"; font.pixelSize: 10 }
                            Item { Layout.fillWidth: true }
                        }
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            radius: 2
                            color: "#262628"
                            Flickable {
                                anchors.fill: parent
                                anchors.margins: 5
                                contentWidth: backend.mixerTrackCount * 108
                                contentHeight: 300
                                clip: true
                                Row {
                                    Repeater {
                                        model: backend.mixerTrackCount
                                        delegate: Rectangle {
                                            required property int index
                                            property int track: index
                                            width: 104; height: 290
                                            radius: 2
                                            border.width: 1
                                            border.color: root.lineDark
                                            color: track === 0 ? "#3f3a2a" : "#373739"
                                            ColumnLayout {
                                                anchors.fill: parent
                                                anchors.margins: 6
                                                spacing: 6
                                                Label {
                                                    text: backend.mixerName(track)
                                                    font.pixelSize: 9; font.bold: true; color: "#f0f0f0"
                                                    elide: Text.ElideRight; Layout.fillWidth: true
                                                }
                                                Rectangle { Layout.fillWidth: true; height: 1; color: root.lineDark }
                                                Knob {
                                                    Layout.alignment: Qt.AlignHCenter
                                                    value: backend.mixerVolume(track); minimum: 0; maximum: 1.5; label: "VOL"
                                                    onChanged: function(v) { backend.setMixerVolume(track, v) }
                                                }
                                                Knob {
                                                    Layout.alignment: Qt.AlignHCenter
                                                    value: backend.mixerPan(track); minimum: -1; maximum: 1; label: "PAN"
                                                    onChanged: function(v) { backend.setMixerPan(track, v) }
                                                }
                                                RowLayout {
                                                    Layout.fillWidth: true
                                                    RackButton {
                                                        label: "M"; tone: "red"; active: backend.mixerMute(track)
                                                        implicitWidth: 36; onClicked: backend.toggleMixerMute(track)
                                                    }
                                                    RackButton {
                                                        label: "S"; tone: "yellow"; active: backend.mixerSolo(track)
                                                        implicitWidth: 36; onClicked: backend.toggleMixerSolo(track)
                                                    }
                                                }
                                                Rectangle {
                                                    Layout.fillWidth: true
                                                    height: 92
                                                    radius: 2
                                                    color: "#141515"
                                                    border.width: 1
                                                    border.color: root.lineDark
                                                    Rectangle {
                                                        anchors.bottom: parent.bottom
                                                        anchors.left: parent.left
                                                        anchors.right: parent.right
                                                        anchors.margins: 3
                                                        height: Math.max(2, (parent.height - 6) * root.clamp(backend.meter(track), 0, 1))
                                                        color: track === 0 ? root.green : root.yellow
                                                    }
                                                }
                                                Item { Layout.fillHeight: true }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                        Label {
                            text: "Meter reflects the live 32-bit float render · FX slots are reserved but not yet implemented"
                            color: "#a6a6a6"; font.pixelSize: 9; wrapMode: Text.Wrap
                        }
                    }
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
            if (backend.fileExists(selectedFile)) overwriteConfirm.open()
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
            if (backend.fileExists(selectedFile)) exportOverwriteConfirm.open()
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
}
