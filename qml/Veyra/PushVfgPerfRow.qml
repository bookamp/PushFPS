// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DosukaSOL and the PushFPS contributors. Part of PushFPS, a modified version of Veyra.
// The VFG performance edition (4.8; the engine's DirectML path for NVIDIA VFG's model, written by Veyra):
// preference pushVfgPerf, off unless switched on, NVIDIA cards only. The same model run through DirectML
// on the ONNX Runtime PushFPS ships for PushFlow; from 3X up it reuses features it has already worked out.
// Only VFG's Medium and High use it. The row says what the engine says: running, or not started on this PC.
// One component for quick setup, Professional mode's list and the node page (`name` gives the object names).
import QtQuick
VRow {
    id: row
    property string name: "pushfps-vfg-perf"
    objectName: name + "-row"
    readonly property var cap: (veyra.effectCapabilities || ({})).vfg || ({})
    readonly property bool possible: cap.perfAvailable === true
    readonly property bool on: veyra.preferences.pushVfgPerf === true
    readonly property int tier: Number(veyra.vfgQuality || 0)
    readonly property bool tierOk: tier === 1 || tier === 2
    // What the engine says, read once a second while the switch is on and the row is shown.
    property var stats: ({})
    readonly property bool running: stats.vfgPerfActive === true
    readonly property bool failed: stats.vfgPerfFailed === true
    label: qsTr("VFG 性能优化版")
    help: qsTr("同一个 NVIDIA 帧生成模型的另一种运行方式：改用 DirectML 运行，3 倍及以上时复用已经算好的画面特征，所以高倍率更省显卡。只用于「中」和「高」两档；随时可以关掉，回到原来的运行方式。")
    hint: !possible ? (cap.available === false && cap.reason ? cap.reason : qsTr("这台电脑上缺少它需要的运行组件"))
        : on && failed ? qsTr("没能在这台电脑上启动，VFG 已照原来的方式运行（原因见日志）；重新打开开关可以再试一次")
        : on && running ? qsTr("正在运行")
        : on && !tierOk ? qsTr("已开启：只在「中」和「高」两档生效，其他档位照原来的方式运行")
        : on ? qsTr("已开启：VFG 补帧运行时生效")
        : qsTr("已关闭：VFG 照原来的方式运行")
    hintBelow: true
    Timer {
        objectName: row.name + "-timer"
        interval: 1000; repeat: true; triggeredOnStart: true
        running: row.visible && row.on
        onTriggered: row.stats = veyra.pushLiveStats() || ({})
        onRunningChanged: if (!running) row.stats = ({})
    }
    VSwitch {
        objectName: row.name
        enabled: row.possible
        opacity: enabled ? 1 : 0.4
        checked: row.on && row.possible
        onToggled: checked => veyra.setPreference("pushVfgPerf", checked)
    }
}
