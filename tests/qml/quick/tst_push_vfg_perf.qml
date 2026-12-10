// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DosukaSOL and the PushFPS contributors. Part of PushFPS, a modified version of Veyra.
// The VFG performance edition's switch (PushVfgPerfRow, preference pushVfgPerf) and hitch fill's
// (PushHitchFillRow, preference pushHitchFill), against the fixture bridge. The performance edition:
// off unless switched on, never usable where the card or the files do not allow it, and its hint says what the
// engine says: running, on but waiting, only for two of VFG's tiers, or not started on this PC.
import QtQuick
import QtTest
import Veyra
Item {
    id: root
    width: 900; height: 400
    PushVfgPerfRow { id: row; width: 620; y: 20; name: "pushfps-vfg-perf" }
    PushHitchFillRow { id: hitch; width: 620; y: 200; name: "pushfps-hitch-fill" }

    TestCase {
        name: "PushVfgPerf"
        when: windowShown
        property var capsBefore: null
        function init() {
            capsBefore = veyra.effectCapabilities
            veyra.preferences = ({})
            veyra.fgBackendName = "vfg"
            veyra.vfgQuality = 1
            veyra.liveStats = ({ running: false })
            veyra.effectCapabilities = ({ vfg: { available: true, reason: "", perfAvailable: true, perfFiles: true } })
            row.stats = ({})
        }
        function cleanup() { veyra.effectCapabilities = capsBefore; veyra.preferences = ({}); veyra.fgBackendName = "dlss"; veyra.liveStats = ({ running: false }); veyra.fgMultiplier = 1; veyra.contentRate = 0 }
        function control(name) { const c = findChild(row, name); verify(c !== null, name); return c }

        function test_the_performance_edition_is_off_unless_switched_on() {
            const sw = control("pushfps-vfg-perf")
            verify(!row.on && !sw.checked, "nothing saved is off")
            verify(sw.enabled)
            verify(veyra.preferences.pushVfgPerf === undefined, "showing the row writes nothing")
            const offHint = row.hint
            verify(offHint.length > 0)
            sw.toggled(true)
            compare(veyra.preferences.pushVfgPerf, true)
            tryVerify(function() { return row.on && sw.checked }, 3000)
            verify(row.hint !== offHint, "the hint follows the switch")
            sw.toggled(false)
            compare(veyra.preferences.pushVfgPerf, false)
            tryVerify(function() { return !row.on && !sw.checked }, 3000)
            compare(row.hint, offHint)
        }
        function test_it_cannot_be_switched_where_the_card_or_the_files_do_not_allow_it() {
            // Not an NVIDIA card VFG runs on: the capability's own reason is shown.
            veyra.effectCapabilities = ({ vfg: { available: false, reason: "needs an NVIDIA RTX card", perfAvailable: false, perfFiles: true } })
            const sw = control("pushfps-vfg-perf")
            tryVerify(function() { return !sw.enabled }, 3000)
            compare(row.hint, "needs an NVIDIA RTX card")
            // A saved "on" does not show as on there.
            veyra.preferences = ({ pushVfgPerf: true })
            tryVerify(function() { return row.on && !sw.checked }, 3000)
            // VFG runs, the performance edition's files are not there.
            veyra.effectCapabilities = ({ vfg: { available: true, reason: "", perfAvailable: false, perfFiles: false } })
            tryVerify(function() { return !sw.enabled && row.hint.length > 0 && row.hint !== "needs an NVIDIA RTX card" }, 3000)
        }
        // Hitch fill (PushHitchFillRow, preference pushHitchFill): off unless switched on, and its hint says
        // whether the engine acts on it with the settings as they are (VFG at 2X with 60 -> 30).
        function test_hitch_fill_is_off_unless_switched_on_and_says_when_it_acts() {
            const sw = findChild(hitch, "pushfps-hitch-fill")
            verify(sw !== null)
            verify(!hitch.on && !sw.checked, "nothing saved is off")
            verify(veyra.preferences.pushHitchFill === undefined, "showing the row writes nothing")
            const offHint = hitch.hint
            veyra.fgMultiplier = 2
            veyra.contentRate = 5
            sw.toggled(true)
            compare(veyra.preferences.pushHitchFill, true)
            tryVerify(function() { return hitch.on && hitch.acts }, 3000)
            const acting = hitch.hint
            verify(acting !== offHint)
            // 3X, the original 60 -> 30 or automatic removal: on, and it says the engine does not act.
            veyra.fgMultiplier = 3
            tryVerify(function() { return !hitch.acts && hitch.hint !== acting && hitch.hint !== offHint }, 3000)
            veyra.fgMultiplier = 2
            veyra.contentRate = 6
            tryVerify(function() { return !hitch.acts && hitch.hint !== acting }, 3000)
            veyra.contentRate = 5
            tryVerify(function() { return hitch.acts && hitch.hint === acting }, 3000)
            sw.toggled(false)
            compare(veyra.preferences.pushHitchFill, false)
            tryVerify(function() { return !hitch.on && hitch.hint === offHint }, 3000)
        }
        function test_the_hint_says_what_the_engine_says() {
            const sw = control("pushfps-vfg-perf")
            sw.toggled(true)
            tryVerify(function() { return row.on }, 3000)
            const waiting = row.hint
            // Running.
            veyra.liveStats = ({ running: true, vfgPerfActive: true, vfgPerfFailed: false })
            tryVerify(function() { return row.running && row.hint !== waiting }, 4000)
            const running = row.hint
            // The engine took it back in this run.
            veyra.liveStats = ({ running: true, vfgPerfActive: false, vfgPerfFailed: true })
            tryVerify(function() { return row.failed && row.hint !== running && row.hint !== waiting }, 4000)
            // Only Medium and High use it: Low and the mixed tiers say so.
            veyra.liveStats = ({ running: true, vfgPerfActive: false, vfgPerfFailed: false })
            tryVerify(function() { return !row.failed && row.hint === waiting }, 4000)
            veyra.vfgQuality = 0
            tryVerify(function() { return !row.tierOk && row.hint !== waiting }, 3000)
            veyra.vfgQuality = 2
            tryVerify(function() { return row.tierOk && row.hint === waiting }, 3000)
            // Switched off, nothing is read from the engine any more.
            sw.toggled(false)
            tryVerify(function() { return !row.on && !row.running && !row.failed }, 3000)
        }
    }
}
