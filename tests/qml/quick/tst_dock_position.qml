// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DosukaSOL and the PushFPS contributors. Part of PushFPS, a modified version of Veyra.
import QtQuick
import QtTest
import Veyra
import VeyraTest 1.0

Item {
    id: fixture
    width: 1000
    height: 700

    TopDock {
        id: dock
        currentPage: "home"
        pillToggleVisible: true
        visible: false
    }

    Component {
        id: dockFactory
        TopDock {
            currentPage: "home"
            bottomEdge: true
            opened: true
        }
    }

    HomePage {
        id: home
        pageId: "home"
        parent: fixture
        width: fixture.width
        height: fixture.height
        visible: false
        enabled: true
    }

    SettingsPage {
        id: settings
        pageId: "set"
        parent: fixture
        width: fixture.width
        height: fixture.height
        visible: false
        enabled: true
    }

    function findTextItem(parent, label) {
        if (!parent) return null
        if (parent.text === label) return parent
        for (let i = 0; i < parent.children.length; ++i) {
            const hit = findTextItem(parent.children[i], label)
            if (hit) return hit
        }
        return null
    }

    TestCase {
        name: "DockPosition"
        when: windowShown
        property var savedPreferences: ({})
        property bool savedReduced: false
        property string savedDesign: "legacy"

        function init() {
            savedPreferences = veyra.preferences
            savedReduced = Theme.reduced
            savedDesign = Theme.design
            veyra.preferences = ({})
            Theme.reduced = true
            Theme.design = "legacy"
            dock.visible = false
            dock.bottomEdge = false
            dock.opened = false
            dock.pinned = false
            dock.forcedTip = ""
            home.visible = false
            home.topInset = 0
            home.bottomInset = 0
            settings.visible = false
            settings.section = "look"
        }

        function cleanup() {
            dock.visible = false
            dock.forcedTip = ""
            home.visible = false
            settings.visible = false
            Theme.design = savedDesign
            Theme.reduced = savedReduced
            veyra.preferences = savedPreferences
        }

        function test_top_dock_edge_anchors_and_motion() {
            dock.visible = true

            // Top edge: anchored at top, retracts upward (-56) and drops down to +8.
            dock.bottomEdge = false
            dock.opened = false
            tryCompare(dock, "y", 0, 3000)
            compare(dock.height, 78)
            verify(dock.anchors.top === fixture.top && dock.anchors.bottom !== fixture.bottom)
            tryCompare(dock, "barY", -56, 3000)

            dock.opened = true
            tryCompare(dock, "barY", 8, 3000)

            // Bottom edge: anchored at bottom without stretching height, retracts downward (90) and slides up to 26.
            dock.bottomEdge = true
            tryCompare(dock, "y", fixture.height - dock.height, 3000)
            compare(dock.height, 78)
            verify(dock.anchors.top !== fixture.top && dock.anchors.bottom === fixture.bottom)
            tryCompare(dock, "barY", dock.height - 44 - 8, 3000)

            dock.opened = false
            tryCompare(dock, "barY", dock.height - 44 + 56, 3000)

            // Animated open/close motion on the bottom edge with reduced motion off.
            Theme.reduced = false
            dock.opened = true
            tryCompare(dock, "barY", dock.height - 44 - 8, 3000)
            dock.opened = false
            tryCompare(dock, "barY", dock.height - 44 + 56, 3000)

            // Direct creation with bottomEdge: true starts anchored to the bottom edge.
            const created = dockFactory.createObject(fixture)
            verify(created !== null)
            compare(created.height, 78)
            tryCompare(created, "y", fixture.height - 78, 3000)
            tryCompare(created, "barY", 78 - 44 - 8, 3000)
            created.destroy()
        }

        function test_top_dock_tooltips_open_upward_on_bottom_edge() {
            dock.visible = true
            dock.opened = true
            tryCompare(dock, "barY", 8, 3000)

            const navText = fixture.findTextItem(dock, "极简")
            verify(navText !== null)
            const navTip = navText.parent

            const pillToggle = findChild(dock, "dock-pill-toggle")
            verify(pillToggle !== null)
            const pillText = fixture.findTextItem(pillToggle, "隐藏播放条")
            verify(pillText !== null)
            const pillTip = pillText.parent

            const winMin = findChild(dock, "window-min")
            verify(winMin !== null)
            const winText = fixture.findTextItem(winMin, "最小化")
            verify(winText !== null)
            const winTip = winText.parent

            // Top edge: tooltips open downward (y > 0) with top transformOrigin.
            dock.forcedTip = "min"
            tryVerify(function() { return navTip.visible && navTip.opacity === 1 }, 3000)
            verify(navTip.y > 0)
            compare(navTip.transformOrigin, Item.Top)
            verify(pillTip.y > 0)
            compare(pillTip.transformOrigin, Item.Top)
            verify(winTip.y > 0)
            compare(winTip.transformOrigin, Item.Top)

            // Bottom edge: all 3 tooltips open upward above the bar (y < 0).
            dock.bottomEdge = true
            tryCompare(dock, "barY", dock.height - 44 - 8, 3000)
            tryVerify(function() { return navTip.visible && navTip.y < 0 }, 3000)
            compare(navTip.y, -(navTip.height + 8))
            compare(navTip.transformOrigin, Item.Bottom)
            verify(pillTip.y < 0)
            compare(pillTip.y, -(pillTip.height + 8))
            compare(pillTip.transformOrigin, Item.Bottom)
            verify(winTip.y < 0)
            compare(winTip.y, -(winTip.height + 8))
            compare(winTip.transformOrigin, Item.Bottom)
        }

        function test_settings_dock_edge_control() {
            settings.visible = true
            verify(settings.scrollToObject("set-dock-edge-row"))

            const edgeRow = findChild(settings, "set-dock-edge-row")
            const edgeSeg = findChild(settings, "set-dock-edge")
            const dockRow = findChild(settings, "set-dock-row")
            verify(edgeRow !== null)
            verify(edgeSeg !== null)
            verify(dockRow !== null)

            // Default when omitted is "top".
            compare(edgeSeg.current, "top")
            verify(dockRow.hint.indexOf("顶部") >= 0)

            // Picking "bottom" persists dockPosition and updates the dock hint.
            const bottomBtn = fixture.findTextItem(edgeSeg, "底部")
            verify(bottomBtn !== null)
            mouseClick(bottomBtn)
            compare(veyra.preferences.dockPosition, "bottom")
            compare(edgeSeg.current, "bottom")
            verify(dockRow.hint.indexOf("底部") >= 0)

            // Picking "top" switches dockPosition back to "top".
            const topBtn = fixture.findTextItem(edgeSeg, "顶部")
            verify(topBtn !== null)
            mouseClick(topBtn)
            compare(veyra.preferences.dockPosition, "top")
            compare(edgeSeg.current, "top")
            verify(dockRow.hint.indexOf("顶部") >= 0)

            // External preference state is reflected by the segmented control.
            veyra.preferences = ({ dockPosition: "bottom" })
            compare(edgeSeg.current, "bottom")
        }

        function test_home_bottom_inset_lifts_footer() {
            home.visible = true
            const palette = findChild(home, "home-appearance")
            const credit = findChild(home, "home-credit")
            verify(palette !== null && credit !== null)
            tryVerify(function() { return palette.visible && credit.visible }, 3000)

            const basePaletteY = palette.y
            const baseCreditY = credit.y
            home.bottomInset = 54
            tryCompare(palette, "y", basePaletteY - 54, 3000)
            tryCompare(credit, "y", baseCreditY - 54, 3000)
        }
    }
}
