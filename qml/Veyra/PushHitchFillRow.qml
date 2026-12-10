// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DosukaSOL and the PushFPS contributors. Part of PushFPS, a modified version of Veyra.
// Hitch fill (4.8; the engine's fgSmooth, written by Veyra): preference pushHitchFill, off unless switched on.
// A console game that holds a picture one refresh longer gives one pair of real frames 50 ms apart; with one
// generated frame that pair is a visible hitch. With this on the engine makes two frames for such a pair.
// The engine only does it for NVIDIA VFG at 2X on a capture card with duplicate removal at 60 -> 30 (not the
// "original" one); the row says when those hold. It adds a little delay, which is why it is a choice.
// One component for quick setup, Professional mode's list and the node page (`name` gives the object names).
import QtQuick
VRow {
    id: row
    property string name: "pushfps-hitch-fill"
    objectName: name + "-row"
    readonly property bool on: veyra.preferences.pushHitchFill === true
    readonly property bool acts: veyra.fgBackendName === "vfg" && Number(veyra.fgMultiplier) === 2 && Number(veyra.contentRate) === 5
    label: qsTr("卡顿补位")
    help: qsTr("很多 30 FPS 的主机游戏偶尔会让一幅画面多停一拍（约 50 毫秒）。只补一帧时，这一下就是一次顿挫。开启后，遇到这样的一对画面会多补一帧把空档填上。只在 VFG 2 倍、采集卡画面并且去重设为「60→30」时起作用，会多一点点延迟。")
    hint: on && acts ? qsTr("已开启：游戏多停一拍时多补一帧")
        : on ? qsTr("已开启：只在 VFG 2 倍并且去重设为「60→30」时生效")
        : qsTr("已关闭：游戏多停一拍时会顿一下")
    hintBelow: true
    VSwitch {
        objectName: row.name
        checked: row.on
        onToggled: checked => veyra.setPreference("pushHitchFill", checked)
    }
}
