import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

// Original clean-room interface: FL-12-era workflow density and panel layout,
// drawn from scratch. No FL Studio branding, artwork, presets or assets.
ApplicationWindow {
    id: root
    width: 1440; height: 880; minimumWidth: 1120; minimumHeight: 680
    visible: true
    title: "SL Beat3000 — open-source music workstation"
    color: "#242528"

    palette: Palette {
        window: "#242528"
        windowText: "#ececec"
        base: "#121315"
        text: "#ececec"
        button: "#3a3b3e"
        buttonText: "#ececec"
        highlight: "#ffb642"
        highlightedText: "#161718"
        placeholderText: "#8a8b8d"
    }

    readonly property color amber: "#ffb642"
    readonly property color amberDark: "#a86b1c"
    readonly property color yellow: "#ffcc33"
    readonly property color green: "#86d64a"
    readonly property color red: "#e2644a"
    readonly property color purple: "#c6a3d8"
    readonly property color ink: "#161718"
    readonly property color lineDark: "#121316"
    readonly property color lineLight: "#6d6e72"

    readonly property var clipColors: ["#ffcc33", "#e07a52", "#6fb7dd", "#b79be8",
                                       "#7bd34b", "#d85d43", "#8ec5a1", "#c6a3d8"]
    readonly property var instrumentNames: ["Kick", "Snare", "Closed hat", "Open hat",
                                            "Subtractive", "FM", "Additive", "Bass"]

    property int revision: 0
    property int workspace: 0
    property int selectedChannel: 0
    property int pianoLow: 48
    property int pianoRows: 36
    property int pianoCellWidth: 26
    property int viewBars: 8
    property int exportBars: 1
    property int playlistTool: 0 // 0 = pattern clips, 1 = automation clips
    property int automationTargetType: 0
    property int automationTargetIndex: 1
    property int selectedAutomationClip: -1
    property int renameKind: 0 // 0 pattern, 1 channel, 2 mixer track
    property int renameIndex: -1
    property string browserFilter: ""
    property string hoveredMenu: ""
    property string activeMenuTitle: ""
    property var activeMenuItems: []
    property int menuX: 0
    property int menuY: 0
    property url pendingSave: ""

    Connections {
        target: backend
        function onChanged() {
            root.revision++
            if (root.selectedAutomationClip >= 0) {
                if (root.selectedAutomationClip >= backend.clipCount() ||
                    backend.clipType(root.selectedAutomationClip) !== 2)
                    root.selectedAutomationClip = -1
                else {
                    root.automationTargetType = backend.automationType(root.selectedAutomationClip)
                    root.automationTargetIndex = backend.automationIndex(root.selectedAutomationClip)
                }
            }
            if (automationCanvas) automationCanvas.requestPaint()
        }
    }

    function clamp(value, low, high) { return Math.max(low, Math.min(high, value)) }

    function pad(value, width) {
        var text = String(value)
        while (text.length < width) text = "0" + text
        return text
    }

    function colorFor(index) {
        return root.clipColors[Math.abs(index) % root.clipColors.length]
    }

    function positionText() {
        const step = Math.max(0, backend.playhead)
        const bar = Math.floor(step / 16) + 1
        const beat = Math.floor((step % 16) / 4) + 1
        const tick = (step % 4) * 96
        return root.pad(bar, 2) + ":" + root.pad(beat, 2) + ":" + root.pad(tick, 3)
    }

    function matchesFilter(text) {
        const filter = root.browserFilter.toLowerCase()
        return filter.length === 0 || text.toLowerCase().indexOf(filter) >= 0
    }

    function browserPatterns() {
        root.revision
        const filter = root.browserFilter
        var result = []
        for (var i = 0; i < backend.patternCount; ++i)
            if (root.matchesFilter(backend.patternName(i))) result.push(i)
        return result
    }

    function browserChannels() {
        root.revision
        const filter = root.browserFilter
        var result = []
        for (var i = 0; i < backend.channelCount; ++i)
            if (root.matchesFilter(backend.channelName(i))) result.push(i)
        return result
    }

    function channelNames() {
        root.revision
        var result = []
        for (var i = 0; i < backend.channelCount; ++i) result.push(backend.channelName(i))
        return result
    }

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

    function clipSpanning(track, bar) {
        root.revision
        for (var i = 0; i < backend.clipCount(); ++i) {
            const start = backend.clipStartBar(i)
            if (backend.clipTrack(i) === track && bar >= start &&
                bar < start + backend.clipLengthBars(i)) return i
        }
        return -1
    }

    function automationTargetName(type) {
        return ["Mixer volume", "Mixer pan", "Channel gain", "Channel pan"][type] || "Unknown"
    }

    function automationTargetShort(type) {
        return ["MIXV", "MIXP", "CHG", "CHP"][type] || "AUTO"
    }

    function automationTargetLimit(type) {
        return type <= 1 ? backend.mixerTrackCount : backend.channelCount
    }

    function automationTargetLabel(type, index) {
        return root.automationTargetName(type) + " " + (index + 1)
    }

    function selectAutomationClip(index) {
        root.selectedAutomationClip = index
        if (index >= 0) {
            root.playlistTool = 1
            root.automationTargetType = backend.automationType(index)
            root.automationTargetIndex = backend.automationIndex(index)
            if (automationCanvas) automationCanvas.requestPaint()
        }
    }

    function automationStepFromX(x, width, bars) {
        const maxStep = Math.max(1, bars * 16 - 1)
        return root.clamp(Math.round(x / Math.max(1, width) * maxStep), 0, maxStep)
    }

    function automationValueFromY(y, height) {
        return root.clamp(Math.round((1 - y / Math.max(1, height)) * 100), 0, 100)
    }

    function automationX(step, width, bars) {
        return step / Math.max(1, bars * 16 - 1) * width
    }

    function automationY(value, height) {
        return (1 - value / 100) * height
    }

    function automationPointNear(clip, x, y, width, height) {
        root.revision
        if (clip < 0) return -1
        const bars = backend.clipLengthBars(clip)
        const count = backend.automationPointCount(clip)
        var best = -1
        var bestDistance = 144
        for (var i = 0; i < count; ++i) {
            const px = root.automationX(backend.automationPointStep(clip, i), width, bars)
            const py = root.automationY(backend.automationPointValue(clip, i), height)
            const distance = (px - x) * (px - x) + (py - y) * (py - y)
            if (distance < bestDistance) {
                bestDistance = distance
                best = i
            }
        }
        return best
    }

    function flattenAutomation() {
        const clip = root.selectedAutomationClip
        if (clip < 0) return
        for (var i = 0; i < backend.automationPointCount(clip); ++i)
            backend.setAutomationPointValue(clip, backend.automationPointStep(clip, i), 50)
    }

    function openRename(kind, index, initial) {
        root.renameKind = kind
        root.renameIndex = index
        renameField.text = initial
        renameDialog.open()
    }

    function menuTitles() {
        return ["FILE", "EDIT", "PAT", "VIEW", "OPTIONS", "TOOLS", "HELP"]
    }

    function menuItems(title) {
        switch (title) {
        case "FILE":
            return [
                { label: "Open project…", action: "open" },
                { label: "Save project", action: "save" },
                { label: "Save project as…", action: "saveas" },
                { sep: true },
                { label: "Export WAV…", action: "export" }
            ]
        case "EDIT":
            return [
                { label: "Undo", action: "undo", enabled: backend.canUndo },
                { label: "Redo", action: "redo", enabled: backend.canRedo },
                { sep: true },
                { label: "Rename selected pattern…", action: "renamepattern" },
                { label: "Rename selected channel…", action: "renamechannel" }
            ]
        case "PAT":
            return [
                { label: "Add pattern", action: "addpattern" },
                { label: "Duplicate pattern", action: "duplicatepattern" },
                { sep: true },
                { label: "Previous pattern", action: "prevpattern" },
                { label: "Next pattern", action: "nextpattern" }
            ]
        case "VIEW":
            return [
                { label: "Channel Rack   F6", action: "viewrack" },
                { label: "Piano Roll   F7", action: "viewpiano" },
                { label: "Playlist   F5", action: "viewplaylist" },
                { label: "Mixer   F9", action: "viewmixer" }
            ]
        case "OPTIONS":
            return [
                { label: backend.songMode ? "Switch to Pattern mode" : "Switch to Song mode",
                  action: "togglesong" },
                { sep: true },
                { label: "Autosave now", action: "autosave" },
                { label: "Restore recovery", action: "restore", enabled: backend.hasRecovery },
                { label: "Discard recovery", action: "discard", enabled: backend.hasRecovery }
            ]
        case "TOOLS":
            return [
                { label: "Flatten automation to 50", action: "flatten",
                  enabled: root.selectedAutomationClip >= 0 },
                { label: "Close automation editor", action: "closeautomation",
                  enabled: root.selectedAutomationClip >= 0 }
            ]
        default:
            return [{ label: "About this build", action: "about" }]
        }
    }

    function runMenuAction(action) {
        switch (action) {
        case "open": openDialog.open(); break
        case "save": backend.saveCurrent(); break
        case "saveas": saveDialog.open(); break
        case "export": exportDialog.open(); break
        case "undo": backend.undo(); break
        case "redo": backend.redo(); break
        case "renamepattern":
            root.openRename(0, backend.activePattern, backend.patternName(backend.activePattern))
            break
        case "renamechannel":
            root.openRename(1, root.selectedChannel, backend.channelName(root.selectedChannel))
            break
        case "addpattern": backend.addPattern(); break
        case "duplicatepattern": backend.duplicatePattern(); break
        case "prevpattern":
            backend.selectPattern(Math.max(0, backend.activePattern - 1)); break
        case "nextpattern":
            backend.selectPattern(Math.min(backend.patternCount - 1, backend.activePattern + 1)); break
        case "viewrack": root.workspace = 0; break
        case "viewpiano": root.workspace = 1; break
        case "viewplaylist": root.workspace = 2; break
        case "viewmixer": root.workspace = 3; break
        case "togglesong": backend.setSongMode(!backend.songMode); break
        case "autosave": backend.autosaveNow(); break
        case "restore": backend.restoreRecovery(); break
        case "discard": backend.dismissRecovery(); break
        case "flatten": root.flattenAutomation(); break
        case "closeautomation": root.selectedAutomationClip = -1; break
        case "about": aboutDialog.open(); break
        }
    }

    function showMenu(title, items, source) {
        root.activeMenuTitle = title
        root.activeMenuItems = items
        const globalPoint = source.mapToGlobal(Qt.point(0, source.height))
        const localPoint = root.mapFromGlobal(globalPoint)
        root.menuX = root.clamp(localPoint.x, 0, Math.max(0, root.width - 224))
        root.menuY = root.clamp(localPoint.y, 0, Math.max(0, root.height - 340))
        menuPopup.open()
    }

    component ChromeButton: Item {
        id: b
        property string label: ""
        property string glyph: ""
        property string tip: ""
        property bool active: false
        property bool accent: false
        property bool buttonEnabled: true
        property int buttonWidth: 76
        signal clicked()
        implicitWidth: buttonWidth
        implicitHeight: 28

        Rectangle {
            anchors.fill: parent
            radius: 2
            border.width: 1
            border.color: b.active ? "#ffd36e" : (b.accent ? root.amberDark : root.lineDark)
            gradient: Gradient {
                GradientStop {
                    position: 0
                    color: !b.buttonEnabled ? "#3b3c3e"
                         : b.active ? "#9a6c24"
                         : b.accent ? "#65502f" : "#505154"
                }
                GradientStop {
                    position: 1
                    color: !b.buttonEnabled ? "#2f3032"
                         : b.active ? "#654718"
                         : b.accent ? "#3f3525" : "#38393c"
                }
            }
            opacity: b.buttonEnabled ? 1 : 0.55
        }
        Row {
            anchors.centerIn: parent
            spacing: 5
            Label {
                visible: b.glyph.length > 0
                text: b.glyph
                color: b.active ? root.ink : root.amber
                font.pixelSize: 12
                font.bold: true
            }
            Label {
                visible: b.label.length > 0
                text: b.label
                color: b.active ? root.ink : "#f0f0f0"
                font.pixelSize: 10
                font.bold: true
            }
        }
        MouseArea {
            id: bArea
            anchors.fill: parent
            enabled: b.buttonEnabled
            hoverEnabled: true
            onClicked: b.clicked()
        }
        ToolTip.visible: bArea.hovered === true && (b.tip.length > 0 || b.label.length > 0)
        ToolTip.text: b.tip.length > 0 ? b.tip : b.label
    }

    component NumberBox: SpinBox {
        id: box
        property color displayColor: root.amber
        implicitWidth: 66
        implicitHeight: 24
        editable: false
        background: Rectangle {
            radius: 2
            color: "#111214"
            border.color: root.lineDark
            border.width: 1
        }
        contentItem: TextInput {
            text: box.displayText
            color: box.displayColor
            font.family: "monospace"
            font.pixelSize: 12
            font.bold: true
            horizontalAlignment: Text.AlignRight
            verticalAlignment: Text.AlignVCenter
            readOnly: !box.editable
            onEditingFinished: if (box.editable) box.value = Number(text)
        }
    }

    component DarkCombo: ComboBox {
        id: combo
        implicitHeight: 24
        background: Rectangle {
            radius: 2
            color: "#111214"
            border.color: root.lineDark
            border.width: 1
        }
        contentItem: Label {
            text: combo.displayText
            color: root.amber
            font.pixelSize: 10
            elide: Text.ElideRight
            verticalAlignment: Text.AlignVCenter
            leftPadding: 6
        }
        popup: Popup {
            y: combo.height + 2
            width: combo.width
            padding: 2
            background: Rectangle {
                color: "#2b2c2e"
                border.color: root.amberDark
                border.width: 1
            }
            contentItem: ListView {
                implicitHeight: Math.min(240, contentHeight)
                model: combo.model
                currentIndex: combo.currentIndex
                delegate: ItemDelegate {
                    width: ListView.view.width
                    height: 24
                    contentItem: Label {
                        text: modelData
                        color: root.amber
                        font.pixelSize: 10
                        elide: Text.ElideRight
                    }
                    background: Rectangle {
                        color: highlighted ? "#5c4a2c" : "transparent"
                    }
                    onClicked: combo.currentIndex = index
                }
            }
        }
    }

    component Knob: Item {
        id: knob
        property real value: 0.5
        property real minimum: 0.0
        property real maximum: 1.0
        property string label: ""
        signal changed(real newValue)
        implicitWidth: 42
        implicitHeight: 44

        property real normalized: (knob.value - knob.minimum) /
                                  Math.max(0.0001, knob.maximum - knob.minimum)
        property real angle: -135 + knob.normalized * 270
        property real radians: (knob.angle - 90) * Math.PI / 180

        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            y: 0
            width: 30; height: 30; radius: 15
            border.width: 1
            border.color: root.lineDark
            gradient: Gradient {
                GradientStop { position: 0; color: "#737477" }
                GradientStop { position: 1; color: "#303133" }
            }
            Rectangle {
                x: parent.width / 2 + Math.cos(knob.radians) * 9 - 2
                y: parent.height / 2 + Math.sin(knob.radians) * 9 - 2
                width: 4; height: 4; radius: 2
                color: knob.normalized > 0.01 ? root.amber : "#9a9b9d"
            }
        }
        Label {
            anchors.bottom: parent.bottom
            anchors.horizontalCenter: parent.horizontalCenter
            text: knob.label
            color: "#c4c5c7"
            font.pixelSize: 8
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
                const next = root.clamp(startValue + (startY - mouseY) / 130.0, 0, 1)
                knob.changed(knob.minimum + next * (knob.maximum - knob.minimum))
            }
            onWheel: {
                const next = root.clamp(knob.normalized +
                                        (wheel.angleDelta.y > 0 ? 0.05 : -0.05), 0, 1)
                knob.changed(knob.minimum + next * (knob.maximum - knob.minimum))
            }
        }
        ToolTip.visible: knobArea.hovered === true
        ToolTip.text: knob.label + " " + (Math.round(knob.value * 100) / 100)
    }

    component Fader: Item {
        id: fader
        property real value: 0.8
        property real minimum: 0.0
        property real maximum: 1.5
        property string label: "VOL"
        signal changed(real newValue)
        implicitWidth: 48
        implicitHeight: 200

        property real normalized: (fader.value - fader.minimum) /
                                  Math.max(0.0001, fader.maximum - fader.minimum)

        Rectangle {
            id: faderTrack
            anchors.horizontalCenter: parent.horizontalCenter
            y: 8
            width: 10
            height: parent.height - 16
            radius: 2
            color: "#0e0f10"
            border.color: root.lineDark
            border.width: 1
            Rectangle {
                anchors.bottom: parent.bottom
                anchors.horizontalCenter: parent.horizontalCenter
                width: 6
                height: Math.max(2, (faderTrack.height - 4) * fader.normalized)
                color: "#8a6425"
            }
        }
        Rectangle {
            id: faderHandle
            width: 34
            height: 12
            radius: 2
            x: (parent.width - width) / 2
            y: faderTrack.y + (1 - fader.normalized) * (faderTrack.height - height)
            border.color: "#0d0e0f"
            border.width: 1
            gradient: Gradient {
                GradientStop { position: 0; color: "#b9babd" }
                GradientStop { position: 1; color: "#6c6d70" }
            }
            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.centerIn: parent
                height: 2
                color: root.amber
            }
        }
        MouseArea {
            id: faderArea
            anchors.fill: parent
            hoverEnabled: true
            function updateFromY(y) {
                const usable = Math.max(1, faderTrack.height - faderHandle.height)
                const next = root.clamp((faderTrack.y + usable - y) / usable, 0, 1)
                fader.changed(fader.minimum + next * (fader.maximum - fader.minimum))
            }
            onPressed: {
                updateFromY(mouseY)
                mouse.accepted = true
            }
            onPositionChanged: if (pressed) updateFromY(mouseY)
            onWheel: {
                const next = root.clamp(fader.normalized +
                                        (wheel.angleDelta.y > 0 ? 0.04 : -0.04), 0, 1)
                fader.changed(fader.minimum + next * (fader.maximum - fader.minimum))
            }
        }
        ToolTip.visible: faderArea.hovered === true
        ToolTip.text: fader.label + " " + (Math.round(fader.value * 100) / 100)
    }

    component Led: Rectangle {
        property bool lit: false
        property color onColor: root.green
        width: 8
        height: 8
        radius: 4
        color: lit ? onColor : "#3b3c3e"
        border.color: root.lineDark
        border.width: 1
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
        spacing: 0

        Rectangle {
            Layout.fillWidth: true
            height: 24
            color: "#2a2b2d"
            Row {
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                anchors.leftMargin: 8
                spacing: 2
                Repeater {
                    model: root.menuTitles()
                    delegate: Item {
                        required property var modelData
                        property string menuTitle: modelData
                        property bool isActive: root.activeMenuTitle === menuTitle && menuPopup.opened
                        width: menuText.implicitWidth + 20
                        height: 24
                        Rectangle {
                            anchors.fill: parent
                            color: isActive ? "#5c4a2c" : (menuHover.hovered ? "#3c3d40" : "transparent")
                        }
                        Label {
                            id: menuText
                            anchors.centerIn: parent
                            text: menuTitle
                            color: isActive ? root.amber : "#d8d9da"
                            font.pixelSize: 10
                            font.bold: true
                            font.letterSpacing: 0.8
                        }
                        MouseArea {
                            id: menuHover
                            anchors.fill: parent
                            hoverEnabled: true
                            onEntered: {
                                root.hoveredMenu = menuTitle
                                if (menuPopup.opened)
                                    root.showMenu(menuTitle, root.menuItems(menuTitle), parent)
                            }
                            onClicked: root.showMenu(menuTitle, root.menuItems(menuTitle), parent)
                        }
                    }
                }
            }
            Label {
                anchors.right: parent.right
                anchors.rightMargin: 10
                anchors.verticalCenter: parent.verticalCenter
                text: "clean-room workstation · v4"
                color: "#7e7f81"
                font.pixelSize: 9
            }
        }

        Popup {
            id: menuPopup
            x: root.menuX
            y: root.menuY
            width: 224
            height: Math.min(340, menuColumn.implicitHeight + 8)
            closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
            background: Rectangle {
                color: "#2b2c2e"
                border.color: root.amberDark
                border.width: 1
            }
            contentItem: Column {
                id: menuColumn
                Repeater {
                    model: root.activeMenuItems
                    delegate: Item {
                        required property var modelData
                        width: menuColumn.width
                        height: modelData.sep === true ? 1 : 24
                        Rectangle {
                            anchors.fill: parent
                            anchors.margins: 4
                            visible: modelData.sep === true
                            color: "#454647"
                        }
                        Rectangle {
                            anchors.fill: parent
                            visible: modelData.sep !== true
                            color: itemArea.hovered && modelData.enabled !== false ? "#5c4a2c" : "transparent"
                        }
                        Label {
                            anchors.left: parent.left
                            anchors.leftMargin: 12
                            anchors.verticalCenter: parent.verticalCenter
                            visible: modelData.sep !== true
                            text: modelData.label
                            color: modelData.enabled === false ? "#747576" : "#ededed"
                            font.pixelSize: 10
                        }
                        MouseArea {
                            id: itemArea
                            anchors.fill: parent
                            enabled: modelData.sep !== true && modelData.enabled !== false
                            hoverEnabled: true
                            onClicked: {
                                root.runMenuAction(modelData.action)
                                menuPopup.close()
                            }
                        }
                    }
                }
            }
            onOpened: root.hoveredMenu = root.activeMenuTitle
            onClosed: root.hoveredMenu = ""
        }

        Rectangle {
            Layout.fillWidth: true
            height: 54
            gradient: Gradient {
                GradientStop { position: 0; color: "#4b4c4f" }
                GradientStop { position: 1; color: "#2d2e31" }
            }
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 10
                anchors.rightMargin: 10
                spacing: 7

                ChromeButton {
                    glyph: "■"; buttonWidth: 34; tip: "Stop"; accent: true
                    onClicked: backend.stop()
                }
                ChromeButton {
                    glyph: backend.playing ? "■" : "▶"
                    label: backend.playing ? "STOP" : "PLAY"
                    buttonWidth: 86; accent: true; active: backend.playing
                    onClicked: backend.togglePlayback()
                }
                ChromeButton {
                    glyph: "↺"; buttonWidth: 34; tip: "Return to start and play"
                    onClicked: { backend.stop(); backend.togglePlayback() }
                }
                ChromeButton {
                    label: backend.songMode ? "SONG" : "PAT"
                    buttonWidth: 58; accent: true; active: true
                    onClicked: backend.setSongMode(!backend.songMode)
                }
                Rectangle { width: 1; height: 32; color: root.lineDark }

                Label { text: "PAT"; color: "#d2d3d4"; font.pixelSize: 9; font.bold: true }
                NumberBox {
                    from: 1; to: Math.max(1, backend.patternCount)
                    value: backend.activePattern + 1
                    implicitWidth: 58
                    onValueModified: backend.selectPattern(value - 1)
                }
                Label {
                    text: backend.patternName(backend.activePattern)
                    color: "#ececec"; font.pixelSize: 10; elide: Text.ElideRight
                    Layout.maximumWidth: 130
                }
                ChromeButton { label: "+"; buttonWidth: 28; tip: "Add pattern"; onClicked: backend.addPattern() }
                ChromeButton { label: "CPY"; buttonWidth: 40; tip: "Duplicate pattern"; onClicked: backend.duplicatePattern() }

                Rectangle { width: 1; height: 32; color: root.lineDark }
                Label { text: "BPM"; color: "#d2d3d4"; font.pixelSize: 9; font.bold: true }
                NumberBox {
                    from: 40; to: 240; value: backend.tempo; editable: true
                    implicitWidth: 64
                    onValueModified: backend.tempo = value
                }
                Label { text: "LOOP"; color: "#d2d3d4"; font.pixelSize: 9; font.bold: true }
                NumberBox {
                    from: 1; to: 32; value: backend.loopBars
                    implicitWidth: 52
                    onValueModified: backend.setLoopBars(value)
                }

                Rectangle { width: 1; height: 32; color: root.lineDark }
                Label { text: "POS"; color: "#d2d3d4"; font.pixelSize: 9; font.bold: true }
                Rectangle {
                    width: 96; height: 24; radius: 2
                    color: "#0f1012"; border.color: root.lineDark; border.width: 1
                    Label {
                        anchors.centerIn: parent
                        text: root.positionText()
                        color: root.amber
                        font.family: "monospace"; font.pixelSize: 12; font.bold: true
                    }
                }

                Item { Layout.fillWidth: true }
                Led { lit: backend.outputReady; onColor: root.green }
                Label {
                    text: backend.outputReady ? "AUDIO READY" : "AUDIO OFF"
                    color: backend.outputReady ? root.green : "#d28472"
                    font.pixelSize: 9; font.bold: true
                }
                Rectangle { width: 8; height: 1; color: "transparent" }
                Led { lit: backend.dirty; onColor: root.red }
                Label {
                    text: backend.dirty ? "UNSAVED" : "SAVED"
                    color: backend.dirty ? "#ff9d7c" : "#b7b8ba"
                    font.pixelSize: 9; font.bold: true
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            height: 38
            color: "#353639"
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 10
                anchors.rightMargin: 10
                spacing: 6

                ChromeButton { label: "F6 RACK"; glyph: "▦"; buttonWidth: 82; active: root.workspace === 0; onClicked: root.workspace = 0 }
                ChromeButton { label: "F7 PIANO"; glyph: "▤"; buttonWidth: 88; active: root.workspace === 1; onClicked: root.workspace = 1 }
                ChromeButton { label: "F5 PLAYLIST"; glyph: "▥"; buttonWidth: 104; active: root.workspace === 2; onClicked: root.workspace = 2 }
                ChromeButton { label: "F9 MIXER"; glyph: "▧"; buttonWidth: 90; active: root.workspace === 3; onClicked: root.workspace = 3 }
                Rectangle { width: 1; height: 24; color: root.lineDark }
                ChromeButton { label: "OPEN"; buttonWidth: 58; onClicked: openDialog.open() }
                ChromeButton { label: "SAVE"; buttonWidth: 58; onClicked: backend.saveCurrent() }
                ChromeButton { label: "SAVE AS"; buttonWidth: 72; onClicked: saveDialog.open() }
                ChromeButton { label: "EXPORT WAV"; buttonWidth: 106; accent: true; onClicked: exportDialog.open() }
                NumberBox {
                    from: 1; to: 16; value: root.exportBars
                    implicitWidth: 48
                    onValueModified: root.exportBars = value
                }
                Label { text: "BARS"; color: "#c4c5c7"; font.pixelSize: 9 }
                Item { Layout.fillWidth: true }
                ChromeButton { label: "AUTOSAVE"; buttonWidth: 84; accent: true; onClicked: backend.autosaveNow() }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            height: backend.hasRecovery || backend.status.length > 0 ? 28 : 0
            visible: height > 0
            color: backend.hasRecovery ? "#4a3722" : "#2d2e30"
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 10
                anchors.rightMargin: 10
                spacing: 8
                Led { lit: true; onColor: backend.hasRecovery ? root.amber : root.green }
                Label {
                    text: backend.status
                    color: "#efefef"
                    font.pixelSize: 10
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
                ChromeButton {
                    visible: backend.hasRecovery
                    label: "RESTORE"; buttonWidth: 78; accent: true
                    onClicked: backend.restoreRecovery()
                }
                ChromeButton {
                    visible: backend.hasRecovery
                    label: "DISCARD"; buttonWidth: 78
                    onClicked: backend.dismissRecovery()
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.margins: 6
            spacing: 6

            Rectangle {
                Layout.preferredWidth: 190
                Layout.fillHeight: true
                color: "#2e2f31"
                border.color: root.lineDark
                border.width: 1
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 8
                    spacing: 4

                    RowLayout {
                        Layout.fillWidth: true
                        Rectangle { width: 4; height: 14; color: root.amber }
                        Label {
                            text: "BROWSER"
                            color: root.amber
                            font.pixelSize: 11
                            font.bold: true
                            font.letterSpacing: 1
                        }
                        Item { Layout.fillWidth: true }
                        Label { text: backend.channelCount + " ch"; color: "#8c8d8f"; font.pixelSize: 9 }
                    }
                    Rectangle { Layout.fillWidth: true; height: 1; color: root.lineDark }
                    TextField {
                        id: filterField
                        Layout.fillWidth: true
                        height: 24
                        padding: 5
                        color: "#ececec"
                        selectedTextColor: root.ink
                        selectionColor: root.amber
                        placeholderText: "Filter patterns / channels…"
                        onTextChanged: root.browserFilter = text
                        background: Rectangle {
                            color: "#121315"
                            border.color: root.lineDark
                            border.width: 1
                            radius: 2
                        }
                    }

                    Flickable {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        contentWidth: browserTree.implicitWidth
                        contentHeight: browserTree.implicitHeight
                        clip: true
                        Column {
                            id: browserTree
                            width: parent.width
                            spacing: 2

                            Label {
                                text: "PATTERNS"
                                color: "#a8a9ab"
                                font.pixelSize: 9
                                font.bold: true
                                font.letterSpacing: 0.8
                            }
                            Repeater {
                                model: root.browserPatterns()
                                delegate: Item {
                                    required property int modelData
                                    property int patternIndex: modelData
                                    width: browserTree.width
                                    height: 24
                                    Rectangle {
                                        anchors.fill: parent
                                        radius: 2
                                        color: backend.activePattern === patternIndex
                                             ? "#5c4a2c" : (rowMouse.hovered ? "#3c3d40" : "transparent")
                                    }
                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: 4
                                        anchors.rightMargin: 4
                                        spacing: 6
                                        Rectangle {
                                            width: 17; height: 17; radius: 2
                                            color: root.colorFor(patternIndex)
                                            Label {
                                                anchors.centerIn: parent
                                                text: patternIndex + 1
                                                color: root.ink
                                                font.pixelSize: 9
                                                font.bold: true
                                            }
                                        }
                                        Label {
                                            text: backend.patternName(patternIndex)
                                            color: "#ececec"
                                            font.pixelSize: 10
                                            elide: Text.ElideRight
                                            Layout.fillWidth: true
                                        }
                                    }
                                    MouseArea {
                                        id: rowMouse
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        onClicked: backend.selectPattern(patternIndex)
                                        onDoubleClicked: root.openRename(0, patternIndex,
                                                                          backend.patternName(patternIndex))
                                    }
                                }
                            }

                            Item { width: 1; height: 7 }
                            Rectangle { width: browserTree.width; height: 1; color: "#1c1d1f" }
                            Item { width: 1; height: 7 }
                            Label {
                                text: "CHANNELS"
                                color: "#a8a9ab"
                                font.pixelSize: 9
                                font.bold: true
                                font.letterSpacing: 0.8
                            }
                            Repeater {
                                model: root.browserChannels()
                                delegate: Item {
                                    required property int modelData
                                    property int channelIndex: modelData
                                    width: browserTree.width
                                    height: 24
                                    Rectangle {
                                        anchors.fill: parent
                                        radius: 2
                                        color: root.selectedChannel === channelIndex
                                             ? "#3f4a36" : (channelMouse.hovered ? "#3c3d40" : "transparent")
                                    }
                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: 4
                                        anchors.rightMargin: 4
                                        spacing: 6
                                        Rectangle {
                                            width: 8; height: 8; radius: 4
                                            color: backend.channelMute(channelIndex) ? root.red : root.colorFor(channelIndex)
                                        }
                                        Label {
                                            text: backend.channelName(channelIndex)
                                            color: "#ececec"
                                            font.pixelSize: 10
                                            elide: Text.ElideRight
                                            Layout.fillWidth: true
                                        }
                                        Label {
                                            text: root.instrumentNames[backend.channelInstrument(channelIndex)] || ""
                                            color: "#8c8d8f"
                                            font.pixelSize: 8
                                            elide: Text.ElideRight
                                            Layout.maximumWidth: 56
                                        }
                                    }
                                    MouseArea {
                                        id: channelMouse
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        acceptedButtons: Qt.LeftButton | Qt.RightButton
                                        onClicked: function(mouse) {
                                            if (mouse.button === Qt.RightButton)
                                                backend.toggleMute(channelIndex)
                                            else
                                                root.selectedChannel = channelIndex
                                        }
                                        onDoubleClicked: root.openRename(1, channelIndex,
                                                                          backend.channelName(channelIndex))
                                    }
                                }
                            }
                        }
                    }

                    Rectangle { Layout.fillWidth: true; height: 1; color: root.lineDark }
                    Label {
                        text: "click selects · double-click renames\nright-click a channel mutes it"
                        color: "#8c8d8f"
                        font.pixelSize: 9
                        wrapMode: Text.Wrap
                    }
                }
                Rectangle {
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    anchors.right: parent.right
                    width: 1
                    color: "#18191b"
                }
            }

            StackLayout {
                id: pages
                Layout.fillWidth: true
                Layout.fillHeight: true
                currentIndex: root.workspace

                Rectangle {
                    color: "#2f3032"
                    border.color: root.lineDark
                    border.width: 1
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 8
                        spacing: 6

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6
                            Rectangle { width: 4; height: 18; color: root.amber }
                            Label {
                                text: "CHANNEL RACK"
                                color: "#f0f0f0"
                                font.pixelSize: 12
                                font.bold: true
                            }
                            Label {
                                text: "Pattern " + (backend.activePattern + 1) +
                                      " · " + backend.stepsPerBar + " steps"
                                color: "#bdbdbd"
                                font.pixelSize: 10
                            }
                            Item { Layout.fillWidth: true }
                            Label { text: "INST"; color: "#cfd0d1"; font.pixelSize: 9; font.bold: true }
                            DarkCombo {
                                model: root.instrumentNames
                                currentIndex: backend.channelInstrument(root.selectedChannel)
                                implicitWidth: 124
                                onActivated: backend.setChannelInstrument(root.selectedChannel, index)
                            }
                            Label { text: "STEPS"; color: "#cfd0d1"; font.pixelSize: 9; font.bold: true }
                            NumberBox {
                                from: 4; to: 64; value: backend.stepsPerBar
                                implicitWidth: 54
                                onValueModified: backend.setStepsPerBar(value)
                            }
                            Label { text: "SWING"; color: "#cfd0d1"; font.pixelSize: 9; font.bold: true }
                            NumberBox {
                                from: 0; to: 60; value: backend.patternSwing(backend.activePattern)
                                implicitWidth: 50
                                onValueModified: backend.setSwing(value)
                            }
                            ChromeButton {
                                label: "+ CHANNEL"; buttonWidth: 98; accent: true
                                onClicked: backend.addChannel()
                            }
                            ChromeButton {
                                label: "PIANO"; buttonWidth: 64
                                onClicked: root.workspace = 1
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            radius: 2
                            color: "#222326"
                            border.color: root.lineDark
                            border.width: 1
                            Flickable {
                                anchors.fill: parent
                                anchors.margins: 4
                                contentWidth: rackRows.implicitWidth
                                contentHeight: rackRows.implicitHeight
                                clip: true
                                Column {
                                    id: rackRows
                                    spacing: 2
                                    Row {
                                        spacing: 2
                                        Item { width: 130; height: 18 }
                                        Item { width: 28; height: 18 }
                                        Item { width: 28; height: 18 }
                                        Item { width: 42; height: 18 }
                                        Item { width: 42; height: 18 }
                                        Repeater {
                                            model: backend.stepsPerBar
                                            delegate: Label {
                                                required property int index
                                                width: 28; height: 18
                                                text: index % 4 === 0 ? String(index / 4 + 1) : "·"
                                                color: index % 4 === 0 ? root.amber : "#858687"
                                                font.family: "monospace"
                                                font.pixelSize: 9
                                                horizontalAlignment: Text.AlignCenter
                                            }
                                        }
                                    }
                                    Repeater {
                                        model: backend.channelCount
                                        delegate: Row {
                                            required property int index
                                            property int channel: index
                                            spacing: 2

                                            Rectangle {
                                                width: 130; height: 28
                                                radius: 2
                                                border.color: root.lineDark
                                                border.width: 1
                                                color: root.selectedChannel === channel ? "#5c4a2c" : "#414244"
                                                RowLayout {
                                                    anchors.fill: parent
                                                    anchors.leftMargin: 4
                                                    anchors.rightMargin: 4
                                                    spacing: 5
                                                    Rectangle {
                                                        width: 4; height: 20; radius: 1
                                                        color: root.colorFor(channel)
                                                    }
                                                    Label {
                                                        text: backend.channelName(channel)
                                                        color: "#f2f2f2"
                                                        font.pixelSize: 9
                                                        font.bold: true
                                                        elide: Text.ElideRight
                                                        Layout.fillWidth: true
                                                    }
                                                    Label {
                                                        text: root.instrumentNames[backend.channelInstrument(channel)] || ""
                                                        color: "#9b9c9e"
                                                        font.pixelSize: 8
                                                        elide: Text.ElideRight
                                                        Layout.maximumWidth: 46
                                                    }
                                                }
                                                MouseArea {
                                                    anchors.fill: parent
                                                    hoverEnabled: true
                                                    onClicked: root.selectedChannel = channel
                                                    onDoubleClicked: root.openRename(1, channel,
                                                                                      backend.channelName(channel))
                                                }
                                            }
                                            ChromeButton {
                                                label: "M"; buttonWidth: 28; active: backend.channelMute(channel)
                                                onClicked: backend.toggleMute(channel)
                                            }
                                            ChromeButton {
                                                label: "S"; buttonWidth: 28; active: backend.channelSolo(channel)
                                                onClicked: backend.toggleSolo(channel)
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
                                                    width: 28; height: 28
                                                    Rectangle {
                                                        id: stepFace
                                                        anchors.fill: parent
                                                        anchors.margins: 1
                                                        radius: 2
                                                        border.width: current ? 2 : 1
                                                        border.color: current ? root.green
                                                                     : on ? "#ffd36e" : root.lineDark
                                                        color: on ? (index % 4 === 0 ? "#f0b944" : "#d5902c")
                                                                  : (index % 4 === 0 ? "#353639" : "#292a2d")
                                                        Rectangle {
                                                            anchors.bottom: stepFace.bottom
                                                            anchors.left: stepFace.left
                                                            anchors.right: stepFace.right
                                                            anchors.margins: 1
                                                            height: (stepFace.height - 2) * (level / 127)
                                                            color: "#7a4a12"
                                                            opacity: on ? 0.55 : 0
                                                        }
                                                        Label {
                                                            anchors.centerIn: parent
                                                            text: on ? String(level) : "·"
                                                            font.family: "monospace"
                                                            font.pixelSize: 8
                                                            color: on ? root.ink : "#777879"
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
                                                            backend.setStepVelocity(channel, index,
                                                                                    level + (wheel.angleDelta.y > 0 ? 8 : -8))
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
                            text: "click toggles steps · right-click / wheel edits velocity · knobs set gain and pan · double-click a channel renames it"
                            color: "#9b9c9e"
                            font.pixelSize: 9
                            elide: Text.ElideRight
                        }
                    }
                }

                Rectangle {
                    color: "#2f3032"
                    border.color: root.lineDark
                    border.width: 1
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 8
                        spacing: 6

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6
                            Rectangle { width: 4; height: 18; color: root.green }
                            Label {
                                text: "PIANO ROLL"
                                color: "#f0f0f0"
                                font.pixelSize: 12
                                font.bold: true
                            }
                            Label { text: "CH"; color: "#cfd0d1"; font.pixelSize: 9; font.bold: true }
                            DarkCombo {
                                model: root.channelNames()
                                currentIndex: root.selectedChannel
                                implicitWidth: 132
                                onActivated: root.selectedChannel = index
                            }
                            Item { Layout.fillWidth: true }
                            Label { text: "SNAP"; color: "#cfd0d1"; font.pixelSize: 9; font.bold: true }
                            NumberBox {
                                from: 16; to: 64; value: backend.stepsPerBar
                                implicitWidth: 54
                                onValueModified: backend.setStepsPerBar(value)
                            }
                            Label { text: "ZOOM"; color: "#cfd0d1"; font.pixelSize: 9; font.bold: true }
                            ChromeButton {
                                label: "−"; buttonWidth: 28
                                onClicked: root.pianoCellWidth = Math.max(18, root.pianoCellWidth - 4)
                            }
                            ChromeButton {
                                label: "+"; buttonWidth: 28
                                onClicked: root.pianoCellWidth = Math.min(40, root.pianoCellWidth + 4)
                            }
                            ChromeButton {
                                label: "RACK"; buttonWidth: 62
                                onClicked: root.workspace = 0
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            radius: 2
                            color: "#212225"
                            border.color: root.lineDark
                            border.width: 1
                            Flickable {
                                anchors.fill: parent
                                anchors.margins: 4
                                contentWidth: 92 + backend.stepsPerBar * root.pianoCellWidth
                                contentHeight: 22 + root.pianoRows * 16
                                clip: true
                                Column {
                                    Row {
                                        spacing: 0
                                        Rectangle {
                                            width: 92; height: 22
                                            color: "#343538"
                                            Label {
                                                anchors.centerIn: parent
                                                text: "NOTE"
                                                color: "#9b9c9e"
                                                font.pixelSize: 8
                                                font.bold: true
                                            }
                                        }
                                        Repeater {
                                            model: backend.stepsPerBar
                                            delegate: Rectangle {
                                                required property int index
                                                width: root.pianoCellWidth; height: 22
                                                color: index % 4 === 0 ? "#4a4028" : "#2b2c2f"
                                                border.color: "#1b1c1e"
                                                border.width: 1
                                                Label {
                                                    anchors.centerIn: parent
                                                    text: index % 4 === 0 ? String(index / 4 + 1) : ""
                                                    color: root.amber
                                                    font.family: "monospace"
                                                    font.pixelSize: 8
                                                }
                                            }
                                        }
                                    }
                                    Repeater {
                                        model: root.pianoRows
                                        delegate: Row {
                                            required property int index
                                            property int pitch: root.pianoLow + root.pianoRows - 1 - index
                                            property bool blackKey: [1, 3, 6, 8, 10].includes(pitch % 12)
                                            Rectangle {
                                                width: 92; height: 16
                                                color: blackKey ? "#1b1c1e" : "#d7d7d3"
                                                border.color: "#111214"
                                                border.width: 1
                                                Label {
                                                    anchors.right: parent.right
                                                    anchors.rightMargin: 4
                                                    anchors.verticalCenter: parent.verticalCenter
                                                    text: pitch % 12 === 0 ? "C" + Math.floor(pitch / 12 - 1) : ""
                                                    color: "#333"
                                                    font.pixelSize: 8
                                                    font.bold: true
                                                }
                                            }
                                            Repeater {
                                                model: backend.stepsPerBar
                                                delegate: Item {
                                                    required property int index
                                                    property int noteIndex: root.noteIndexAt(root.selectedChannel, index)
                                                    property bool ghost: root.ghostAt(pitch, index)
                                                    property int velocity: noteIndex >= 0 ? backend.noteVelocity(noteIndex) : 0
                                                    width: root.pianoCellWidth; height: 16
                                                    Rectangle {
                                                        anchors.fill: parent
                                                        anchors.margins: 1
                                                        radius: 1
                                                        color: noteIndex >= 0 ? root.amber
                                                             : ghost ? "#6d5f34"
                                                             : blackKey ? "#26272a" : "#3a3b3d"
                                                        border.width: backend.playing && backend.playhead === index ? 1 : 0
                                                        border.color: root.green
                                                        Label {
                                                            anchors.centerIn: parent
                                                            visible: noteIndex >= 0 && root.pianoCellWidth >= 24
                                                            text: String(velocity)
                                                            font.pixelSize: 7
                                                            font.bold: true
                                                            color: root.ink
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
                                                                backend.setNoteVelocity(noteIndex,
                                                                                        velocity + (wheel.angleDelta.y > 0 ? 8 : -8))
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
                            text: "click draws/moves notes · Shift/right-click erases · wheel sets velocity · amber = active channel, brown = ghost notes"
                            color: "#9b9c9e"
                            font.pixelSize: 9
                            elide: Text.ElideRight
                        }
                    }
                }

                Rectangle {
                    color: "#2f3032"
                    border.color: root.lineDark
                    border.width: 1
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 8
                        spacing: 6

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6
                            Rectangle { width: 4; height: 18; color: root.amber }
                            Label {
                                text: "PLAYLIST"
                                color: "#f0f0f0"
                                font.pixelSize: 12
                                font.bold: true
                            }
                            Label {
                                text: backend.songMode ? "SONG MODE" : "PATTERN MODE"
                                color: backend.songMode ? root.green : "#bdbdbd"
                                font.pixelSize: 10
                                font.bold: true
                            }
                            Rectangle { width: 1; height: 24; color: root.lineDark }
                            ChromeButton {
                                label: "PATTERN"; buttonWidth: 92; active: root.playlistTool === 0
                                onClicked: { root.playlistTool = 0; root.selectedAutomationClip = -1 }
                            }
                            ChromeButton {
                                label: "AUTO"; buttonWidth: 62; active: root.playlistTool === 1
                                onClicked: root.playlistTool = 1
                            }
                            Label { text: "TARGET"; color: "#cfd0d1"; font.pixelSize: 9; font.bold: true }
                            DarkCombo {
                                id: automationTargetCombo
                                model: ["Mixer volume", "Mixer pan", "Channel gain", "Channel pan"]
                                currentIndex: root.automationTargetType
                                implicitWidth: 128
                                onActivated: function(index) {
                                    root.automationTargetType = index
                                    root.automationTargetIndex = Math.min(root.automationTargetIndex,
                                                                          root.automationTargetLimit(index) - 1)
                                    if (root.selectedAutomationClip >= 0)
                                        backend.setAutomationTarget(root.selectedAutomationClip, index,
                                                                    root.automationTargetIndex)
                                }
                            }
                            NumberBox {
                                from: 0
                                to: Math.max(0, root.automationTargetLimit(root.automationTargetType) - 1)
                                value: Math.min(root.automationTargetIndex, to)
                                implicitWidth: 56
                                onValueModified: {
                                    root.automationTargetIndex = value
                                    if (root.selectedAutomationClip >= 0)
                                        backend.setAutomationTarget(root.selectedAutomationClip,
                                                                    root.automationTargetType, value)
                                }
                            }
                            Item { Layout.fillWidth: true }
                            ChromeButton {
                                label: "−"; buttonWidth: 28
                                onClicked: root.viewBars = Math.max(4, root.viewBars - 4)
                            }
                            Label { text: "BARS " + root.viewBars; color: "#cfd0d1"; font.pixelSize: 9; font.bold: true }
                            ChromeButton {
                                label: "+"; buttonWidth: 28
                                onClicked: root.viewBars = Math.min(32, root.viewBars + 4)
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            radius: 2
                            color: "#222326"
                            border.color: root.lineDark
                            border.width: 1
                            Flickable {
                                anchors.fill: parent
                                anchors.margins: 4
                                contentWidth: 100 + root.viewBars * 44
                                contentHeight: 22 + Math.max(1, backend.mixerTrackCount - 1) * 36
                                clip: true
                                Column {
                                    Row {
                                        spacing: 0
                                        Rectangle {
                                            width: 100; height: 22
                                            color: "#343538"
                                            Label {
                                                anchors.centerIn: parent
                                                text: "TRACK"
                                                color: "#9b9c9e"
                                                font.pixelSize: 8
                                                font.bold: true
                                            }
                                        }
                                        Repeater {
                                            model: root.viewBars
                                            delegate: Rectangle {
                                                required property int index
                                                width: 44; height: 22
                                                color: index % 4 === 0 ? "#4a4028" : "#2b2c2f"
                                                border.color: "#1b1c1e"
                                                border.width: 1
                                                Label {
                                                    anchors.centerIn: parent
                                                    text: index % 4 === 0 ? String(index + 1) : ""
                                                    color: root.amber
                                                    font.family: "monospace"
                                                    font.pixelSize: 8
                                                }
                                            }
                                        }
                                    }
                                    Repeater {
                                        model: Math.max(1, backend.mixerTrackCount - 1)
                                        delegate: Row {
                                            required property int index
                                            property int track: index + 1
                                            Rectangle {
                                                width: 100; height: 36
                                                color: "#3b3c3e"
                                                border.color: "#1b1c1e"
                                                border.width: 1
                                                RowLayout {
                                                    anchors.fill: parent
                                                    anchors.leftMargin: 4
                                                    anchors.rightMargin: 4
                                                    spacing: 5
                                                    Rectangle {
                                                        width: 4; height: 24; radius: 1
                                                        color: root.colorFor(track)
                                                    }
                                                    Label {
                                                        text: backend.mixerName(track)
                                                        color: "#e0e0e0"
                                                        font.pixelSize: 9
                                                        elide: Text.ElideRight
                                                        Layout.fillWidth: true
                                                    }
                                                }
                                                MouseArea {
                                                    anchors.fill: parent
                                                    onDoubleClicked: root.openRename(2, track,
                                                                                      backend.mixerName(track))
                                                }
                                            }
                                            Repeater {
                                                model: root.viewBars
                                                delegate: Item {
                                                    required property int index
                                                    property int clipIndex: root.clipSpanning(track, index)
                                                    property bool isAutomation: clipIndex >= 0 &&
                                                                                backend.clipType(clipIndex) === 2
                                                    property bool startsHere: clipIndex >= 0 &&
                                                                              backend.clipStartBar(clipIndex) === index
                                                    property bool endsHere: clipIndex >= 0 &&
                                                                            backend.clipStartBar(clipIndex) +
                                                                            backend.clipLengthBars(clipIndex) - 1 === index
                                                    width: 44; height: 36
                                                    Rectangle {
                                                        anchors.fill: parent
                                                        anchors.margins: 1
                                                        radius: startsHere || endsHere ? 3 : 0
                                                        border.width: clipIndex >= 0 ? 1 : 0
                                                        border.color: isAutomation && root.selectedAutomationClip === clipIndex
                                                                      ? "#ffffff" : "#191a1c"
                                                        color: clipIndex >= 0
                                                               ? (isAutomation ? root.purple
                                                                               : root.colorFor(backend.clipColor(clipIndex)))
                                                               : (index % 4 === 0 ? "#303133" : "#292a2c")
                                                        opacity: clipIndex >= 0 && backend.clipMute(clipIndex) ? 0.35 : 1
                                                        Label {
                                                            anchors.centerIn: parent
                                                            visible: startsHere
                                                            text: isAutomation
                                                                  ? root.automationTargetShort(backend.automationType(clipIndex))
                                                                  : backend.patternName(backend.clipPattern(clipIndex))
                                                            font.pixelSize: 8
                                                            font.bold: true
                                                            color: root.ink
                                                            elide: Text.ElideRight
                                                            width: 38
                                                            horizontalAlignment: Text.AlignCenter
                                                        }
                                                    }
                                                    MouseArea {
                                                        anchors.fill: parent
                                                        acceptedButtons: Qt.LeftButton | Qt.RightButton
                                                        onClicked: function(mouse) {
                                                            if (mouse.button === Qt.RightButton) {
                                                                if (clipIndex >= 0) {
                                                                    if (root.selectedAutomationClip === clipIndex)
                                                                        root.selectedAutomationClip = -1
                                                                    backend.removeClip(clipIndex)
                                                                }
                                                            } else if (isAutomation) {
                                                                root.selectAutomationClip(clipIndex)
                                                            } else if (clipIndex >= 0) {
                                                                backend.resizeClip(clipIndex,
                                                                                   backend.clipLengthBars(clipIndex) + 1)
                                                            } else {
                                                                root.selectedAutomationClip = -1
                                                                if (root.playlistTool === 1) {
                                                                    if (backend.addAutomationClip(track, index, 1,
                                                                                                  root.automationTargetType,
                                                                                                  root.automationTargetIndex))
                                                                        root.selectAutomationClip(backend.clipCount() - 1)
                                                                } else {
                                                                    backend.addClip(track, backend.activePattern, index, 1)
                                                                }
                                                            }
                                                        }
                                                        onWheel: function(wheel) {
                                                            if (clipIndex >= 0)
                                                                backend.resizeClip(clipIndex,
                                                                                   backend.clipLengthBars(clipIndex) +
                                                                                   (wheel.angleDelta.y > 0 ? 1 : -1))
                                                        }
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        Rectangle {
                            objectName: "automationEditor"
                            Layout.fillWidth: true
                            Layout.preferredHeight: 190
                            visible: root.selectedAutomationClip >= 0
                            radius: 2
                            border.color: root.lineDark
                            border.width: 1
                            color: "#2b2c2e"
                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 7
                                spacing: 5
                                RowLayout {
                                    Layout.fillWidth: true
                                    Rectangle { width: 4; height: 16; color: root.purple }
                                    Label {
                                        text: "AUTOMATION EDITOR"
                                        color: "#f0f0f0"
                                        font.pixelSize: 11
                                        font.bold: true
                                    }
                                    Label {
                                        text: root.selectedAutomationClip >= 0
                                              ? root.automationTargetLabel(backend.automationType(root.selectedAutomationClip),
                                                                           backend.automationIndex(root.selectedAutomationClip))
                                              : ""
                                        color: "#d2d2d2"
                                        font.pixelSize: 10
                                    }
                                    Label {
                                        text: root.selectedAutomationClip >= 0
                                              ? backend.automationPointCount(root.selectedAutomationClip) + " points"
                                              : ""
                                        color: "#a6a6a6"
                                        font.pixelSize: 9
                                    }
                                    Item { Layout.fillWidth: true }
                                    ChromeButton {
                                        label: "FLAT 50"; buttonWidth: 72
                                        onClicked: root.flattenAutomation()
                                    }
                                    ChromeButton {
                                        label: "DEL CLIP"; buttonWidth: 76; accent: true
                                        onClicked: {
                                            if (root.selectedAutomationClip < 0) return
                                            backend.removeClip(root.selectedAutomationClip)
                                            root.selectedAutomationClip = -1
                                        }
                                    }
                                    ChromeButton {
                                        label: "CLOSE"; buttonWidth: 62
                                        onClicked: root.selectedAutomationClip = -1
                                    }
                                }
                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.fillHeight: true
                                    radius: 2
                                    color: "#151617"
                                    border.width: 1
                                    border.color: root.lineDark
                                    Canvas {
                                        id: automationCanvas
                                        objectName: "automationCanvas"
                                        anchors.fill: parent
                                        onVisibleChanged: if (visible) requestPaint()
                                        onPaint: {
                                            const ctx = getContext("2d")
                                            ctx.clearRect(0, 0, width, height)
                                            const clip = root.selectedAutomationClip
                                            if (clip < 0) return
                                            const bars = backend.clipLengthBars(clip)
                                            const count = backend.automationPointCount(clip)

                                            ctx.lineWidth = 1
                                            ctx.strokeStyle = "#2e3033"
                                            for (var bar = 0; bar <= bars; ++bar) {
                                                const x = bar / bars * width
                                                ctx.beginPath(); ctx.moveTo(x, 0); ctx.lineTo(x, height); ctx.stroke()
                                            }
                                            for (var value = 0; value <= 100; value += 25) {
                                                const y = root.automationY(value, height)
                                                ctx.beginPath(); ctx.moveTo(0, y); ctx.lineTo(width, y); ctx.stroke()
                                            }

                                            ctx.fillStyle = "#8a8a8a"
                                            ctx.font = "9px monospace"
                                            ctx.fillText("100", 4, 11)
                                            ctx.fillText("50", 4, height / 2 + 3)
                                            ctx.fillText("0", 4, height - 4)

                                            ctx.strokeStyle = root.amber
                                            ctx.lineWidth = 2
                                            ctx.beginPath()
                                            for (var point = 0; point < count; ++point) {
                                                const px = root.automationX(backend.automationPointStep(clip, point),
                                                                            width, bars)
                                                const py = root.automationY(backend.automationPointValue(clip, point),
                                                                            height)
                                                if (point === 0) ctx.moveTo(px, py)
                                                else ctx.lineTo(px, py)
                                            }
                                            ctx.stroke()

                                            ctx.fillStyle = "#ffffff"
                                            for (var dot = 0; dot < count; ++dot) {
                                                const dx = root.automationX(backend.automationPointStep(clip, dot),
                                                                            width, bars)
                                                const dy = root.automationY(backend.automationPointValue(clip, dot),
                                                                            height)
                                                ctx.beginPath(); ctx.arc(dx, dy, 4, 0, Math.PI * 2); ctx.fill()
                                            }
                                        }
                                        MouseArea {
                                            id: automationGraphArea
                                            anchors.fill: parent
                                            acceptedButtons: Qt.LeftButton | Qt.RightButton
                                            property int dragPoint: -1
                                            onPressed: function(mouse) {
                                                const clip = root.selectedAutomationClip
                                                if (clip < 0) return
                                                const hit = root.automationPointNear(clip, mouse.x, mouse.y,
                                                                                    width, height)
                                                if (mouse.button === Qt.RightButton) {
                                                    if (hit >= 0)
                                                        backend.removeAutomationPoint(clip,
                                                                                      backend.automationPointStep(clip, hit))
                                                } else if (hit >= 0) {
                                                    dragPoint = hit
                                                } else {
                                                    backend.addAutomationPoint(clip,
                                                                               root.automationStepFromX(mouse.x, width,
                                                                                                        backend.clipLengthBars(clip)),
                                                                               root.automationValueFromY(mouse.y, height))
                                                }
                                                mouse.accepted = true
                                            }
                                            onPositionChanged: function(mouse) {
                                                if (!pressed || dragPoint < 0 || root.selectedAutomationClip < 0) return
                                                const clip = root.selectedAutomationClip
                                                backend.setAutomationPoint(clip, dragPoint,
                                                                           root.automationStepFromX(mouse.x, width,
                                                                                                    backend.clipLengthBars(clip)),
                                                                           root.automationValueFromY(mouse.y, height))
                                            }
                                            onReleased: dragPoint = -1
                                            onWheel: function(wheel) {
                                                const clip = root.selectedAutomationClip
                                                if (clip < 0) return
                                                const hit = root.automationPointNear(clip, mouseX, mouseY,
                                                                                     width, height)
                                                if (hit >= 0)
                                                    backend.setAutomationPointValue(clip,
                                                                                    backend.automationPointStep(clip, hit),
                                                                                    backend.automationPointValue(clip, hit) +
                                                                                    (wheel.angleDelta.y > 0 ? 5 : -5))
                                                wheel.accepted = true
                                            }
                                        }
                                    }
                                }
                                Label {
                                    text: "click empty graph adds a point · drag a point to change time/value · right-click deletes · wheel nudges value"
                                    color: "#9b9c9e"
                                    font.pixelSize: 9
                                    elide: Text.ElideRight
                                }
                            }
                        }
                        Label {
                            text: "PATTERN: click places the active pattern · AUTO: click places an automation clip · click a clip to select/extend · right-click deletes · wheel resizes"
                            color: "#9b9c9e"
                            font.pixelSize: 9
                            elide: Text.ElideRight
                        }
                    }
                }

                Rectangle {
                    color: "#2f3032"
                    border.color: root.lineDark
                    border.width: 1
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 8
                        spacing: 6

                        RowLayout {
                            Layout.fillWidth: true
                            Rectangle { width: 4; height: 18; color: root.green }
                            Label {
                                text: "MIXER"
                                color: "#f0f0f0"
                                font.pixelSize: 12
                                font.bold: true
                            }
                            Label {
                                text: backend.mixerTrackCount + " strips · master at left"
                                color: "#bdbdbd"
                                font.pixelSize: 10
                            }
                            Item { Layout.fillWidth: true }
                            Label {
                                text: "drag faders · wheel knobs · double-click a strip name to rename"
                                color: "#9b9c9e"
                                font.pixelSize: 9
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            radius: 2
                            color: "#262729"
                            border.color: root.lineDark
                            border.width: 1
                            Flickable {
                                anchors.fill: parent
                                anchors.margins: 5
                                contentWidth: backend.mixerTrackCount * 96
                                contentHeight: 400
                                clip: true
                                Row {
                                    spacing: 2
                                    Repeater {
                                        model: backend.mixerTrackCount
                                        delegate: Rectangle {
                                            required property int index
                                            property int track: index
                                            width: 94; height: 390
                                            radius: 2
                                            border.color: root.lineDark
                                            border.width: 1
                                            color: track === 0 ? "#453c28" : "#353638"
                                            ColumnLayout {
                                                anchors.fill: parent
                                                anchors.margins: 5
                                                spacing: 5

                                                Rectangle {
                                                    Layout.fillWidth: true
                                                    height: 24
                                                    radius: 2
                                                    color: "#202124"
                                                    RowLayout {
                                                        anchors.fill: parent
                                                        anchors.leftMargin: 4
                                                        anchors.rightMargin: 4
                                                        spacing: 5
                                                        Rectangle {
                                                            width: 4; height: 16; radius: 1
                                                            color: track === 0 ? root.amber : root.colorFor(track)
                                                        }
                                                        Label {
                                                            text: backend.mixerName(track)
                                                            color: "#f0f0f0"
                                                            font.pixelSize: 9
                                                            font.bold: true
                                                            elide: Text.ElideRight
                                                            Layout.fillWidth: true
                                                        }
                                                    }
                                                    MouseArea {
                                                        anchors.fill: parent
                                                        onDoubleClicked: root.openRename(2, track,
                                                                                          backend.mixerName(track))
                                                    }
                                                }
                                                Knob {
                                                    Layout.alignment: Qt.AlignHCenter
                                                    value: backend.mixerPan(track); minimum: -1; maximum: 1; label: "PAN"
                                                    onChanged: function(v) { backend.setMixerPan(track, v) }
                                                }
                                                RowLayout {
                                                    Layout.fillWidth: true
                                                    spacing: 4
                                                    ChromeButton {
                                                        label: "M"; buttonWidth: 38; active: backend.mixerMute(track)
                                                        onClicked: backend.toggleMixerMute(track)
                                                    }
                                                    ChromeButton {
                                                        label: "S"; buttonWidth: 38; active: backend.mixerSolo(track)
                                                        onClicked: backend.toggleMixerSolo(track)
                                                    }
                                                }
                                                Item {
                                                    Layout.fillWidth: true
                                                    Layout.fillHeight: true
                                                    Row {
                                                        anchors.centerIn: parent
                                                        spacing: 8
                                                        Fader {
                                                            value: backend.mixerVolume(track); minimum: 0; maximum: 1.5
                                                            onChanged: function(v) { backend.setMixerVolume(track, v) }
                                                        }
                                                        Rectangle {
                                                            width: 10; height: 190; radius: 2
                                                            color: "#101113"
                                                            border.color: root.lineDark
                                                            border.width: 1
                                                            Rectangle {
                                                                anchors.bottom: parent.bottom
                                                                anchors.left: parent.left
                                                                anchors.right: parent.right
                                                                anchors.margins: 2
                                                                height: Math.max(2,
                                                                    (parent.height - 4) *
                                                                    root.clamp((function() {
                                                                        root.revision
                                                                        return backend.meter(track)
                                                                    })(), 0, 1))
                                                                color: track === 0 ? root.green : root.amber
                                                            }
                                                        }
                                                    }
                                                }
                                                Label {
                                                    Layout.fillWidth: true
                                                    horizontalAlignment: Text.AlignHCenter
                                                    text: Math.round(backend.mixerVolume(track) * 100) / 100
                                                    color: root.amber
                                                    font.family: "monospace"
                                                    font.pixelSize: 9
                                                    font.bold: true
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                        Label {
                            text: "meter reflects the live 32-bit float render · FX slots are reserved but not yet implemented"
                            color: "#9b9c9e"
                            font.pixelSize: 9
                            elide: Text.ElideRight
                        }
                    }
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            height: 22
            color: "#1d1e20"
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 10
                anchors.rightMargin: 10
                Label {
                    text: "SPACE play/stop · L stop · R restart · Ctrl+S save · wheel edits values · right-click erases"
                    color: "#8c8d8f"
                    font.pixelSize: 9
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
                Label {
                    text: "SL BEAT3000 · v4 · GPL-3.0"
                    color: "#8c8d8f"
                    font.pixelSize: 9
                    font.bold: true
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
        id: renameDialog
        title: root.renameKind === 0 ? qsTr("Rename pattern")
                                    : root.renameKind === 1 ? qsTr("Rename channel")
                                                            : qsTr("Rename mixer track")
        modal: true; anchors.centerIn: parent
        width: 340
        standardButtons: Dialog.Ok | Dialog.Cancel
        ColumnLayout {
            anchors.fill: parent
            spacing: 8
            Label {
                text: root.renameKind === 0 ? qsTr("Pattern name")
                                            : root.renameKind === 1 ? qsTr("Channel name")
                                                                    : qsTr("Track name")
                color: "#d2d3d4"
                font.pixelSize: 10
            }
            Rectangle {
                Layout.fillWidth: true
                height: 28
                radius: 2
                color: "#121315"
                border.color: root.lineDark
                border.width: 1
                TextInput {
                    id: renameField
                    anchors.fill: parent
                    anchors.margins: 5
                    color: root.amber
                    font.pixelSize: 12
                    onAccepted: renameDialog.accept()
                }
            }
        }
        onOpened: {
            renameField.forceActiveFocus()
            renameField.selectAll()
        }
        onAccepted: {
            if (root.renameIndex < 0) return
            if (root.renameKind === 0)
                backend.renamePattern(root.renameIndex, renameField.text)
            else if (root.renameKind === 1)
                backend.renameChannel(root.renameIndex, renameField.text)
            else
                backend.renameMixerTrack(root.renameIndex, renameField.text)
        }
    }

    Dialog {
        id: aboutDialog
        title: qsTr("About SL Beat3000")
        modal: true; anchors.centerIn: parent
        width: 440
        standardButtons: Dialog.Close
        Label {
            text: qsTr("A clean-room, open-source music workstation built from public FL Studio 12.1 workflow descriptions. "
                       + "All interface drawing, audio synthesis, and project code is original. No proprietary branding, "
                       + "artwork, samples, presets, or plugin binaries are included.\n\n"
                       + "Licensed under GPL-3.0-or-later. Audio runs through PipeWire with a 32-bit float render path.")
            wrapMode: Text.Wrap
            font.pixelSize: 11
        }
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
