#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 DosukaSOL and the PushFPS contributors. Part of PushFPS, a modified version of Veyra.
#
# The introduction of PushFPS Native (December 2026): the PC-game member of the family on its own, and inside
# PushFPS 4.7 as Native mode. The machinery and the beats of make_release_video.py (124 a minute), so the
# same music fits. Same commands:
#
#   python3 scripts/brand/make_native_video.py --frame 12.5 frame.png
#   python3 scripts/brand/make_native_video.py --parts out/native [n ...]
#   python3 scripts/brand/make_native_video.py --join out/native film.mp4 --audio music.mp3
#
# Pictures (none in the repository), all of the real programs:
#   PUSHFPS_VIDEO_SHOTS   the V-* entries of the screenshots workflow on the scratch branch video/v47 (1600 x 900,
#                         PushFPS 4.7.0's package with PushFPS Native installed beside it, demo games, PushFPS
#                         Native's own pretend Steam library): V-home, V-native, V-native-vac, V-native-online,
#                         V-settings-native, V-native-app (PushFPS Native's own window).
#   NATIVE_MENU_SHOTS     PushFPS Native's CI photographs of its in-game menu (its `screenshots` branch, tab0-2.png
#                         ... tab4-2.png, 1280 x 720 over its test scene).
#   NATIVE_SITE_SHOTS     PushFPS Native's website photographed in a browser: site-hero.png, site-hdr.png.
#   NATIVE_ROOT           a checkout of PushFPS Native (its logos in assets/).
import math, os, sys
from functools import lru_cache
from PIL import Image, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import make_release_video as V
from make_release_video import (FPS, LIME, T1, T2, T3, EDGE, W, H, beat, at, clamp, out_cubic, out_expo, in_out, in_out_cubic,
                                put, window, focus, highlight, caption, scrim, chip, text_sprite, words, font, rim_sprite,
                                cam_base, cam_region, cam_mix, shadow_sprite)
from make_tour_video import panel, heading
from make_v45_video import facts

V.SHOTS = os.environ.get("PUSHFPS_VIDEO_SHOTS") or os.path.join(V.ROOT, "out", "v47-shots")
MENU = os.environ.get("NATIVE_MENU_SHOTS") or os.path.join(V.ROOT, "out", "native-menu")
SITE = os.environ.get("NATIVE_SITE_SHOTS") or os.path.join(V.ROOT, "out", "native-site")
NATIVE = os.environ.get("NATIVE_ROOT") or os.path.join(os.path.dirname(V.ROOT), "pushfps-native")
DURATION = V.DURATION

# Rectangles in the 1600 x 900 PushFPS pictures (x, y, w, h), measured on the V-* shots.
NAV_NATIVE = (12, 102, 186, 40)        # V-home: the Native mode entry in the sidebar
NATIVE_NOTICE = (234, 116, 1332, 101) # V-native: the safety notice
NATIVE_SETTINGS = (234, 495, 1332, 355)
NATIVE_BLOCKED = (234, 440, 1332, 88) # V-native-vac: Steam's record and the blocked row
NATIVE_ONLINE = (234, 440, 1332, 88)  # V-native-online: Steam's record, the online row and its switch
SETTINGS_ROW = (478, 125, 720, 101)   # V-settings-native: PushFPS Native in Components and licences


# The home page's source panel ends with a line of credits; the film is about PushFPS Native (the credit is in the
# release notes), so that line is covered with the panel's own colour, as in the 4.5 and 4.6 films.
CREDIT_BOX = (230, 706, 470, 734)
_plain_shot = V.shot


@lru_cache(maxsize=None)
def shot_without_credit_line(name):
    im = _plain_shot(name)
    if name != "V-home":
        return im
    im = im.copy()
    fill = im.getpixel((CREDIT_BOX[0] + 4, CREDIT_BOX[1] - 6))
    ImageDraw.Draw(im).rectangle(CREDIT_BOX, fill=fill)
    return im


V.shot = shot_without_credit_line


# PushFPS Native's own window was photographed on the build machine's desktop: only the window is shown.
APP_CROP = (8, 0, 1032, 692)


@lru_cache(maxsize=None)
def picture(path):
    im = Image.open(path).convert("RGB")
    return im.crop(APP_CROP) if os.path.basename(path) == "V-native-app.png" else im


@lru_cache(maxsize=None)
def scaled(path, width):
    im = picture(path)
    return im.resize((width, int(round(im.height * width / im.width))), Image.LANCZOS)


def framed(canvas, path, cx, cy, width, alpha, lime=False, dy=0.0):
    """A picture of a real program as a window: rounded, with an edge and a soft shadow."""
    if alpha <= 0.01:
        return
    im = scaled(path, width)
    x, y = cx - im.width / 2, cy - im.height / 2 + dy
    sp, pad = shadow_sprite(im.width, im.height)
    put(canvas, sp, x - pad, y - pad, alpha * 0.9)
    panel(canvas, im, x, y, alpha, lime=lime, radius=14)


@lru_cache(maxsize=None)
def logo(kind, width):
    name = {"native": "pushfps-native-logo.png", "pushfps": None}[kind]
    path = os.path.join(NATIVE, "assets", name) if name else os.path.join(V.ROOT, "assets", "pushfps-logo.png")
    im = Image.open(path).convert("RGBA")
    return im.resize((width, int(round(im.height * width / im.width))), Image.LANCZOS)


def edge_flash(canvas, p, a):
    edge = 0 if p <= 0 or p >= 1 else (out_cubic(p / 0.12) if p < 0.12 else (1 - (p - 0.12) / 0.88) ** 2)
    if edge > 0.01:
        fr = Image.new("RGBA", (W, H), (0, 0, 0, 0))
        ImageDraw.Draw(fr).rounded_rectangle((5, 5, W - 6, H - 6), radius=18, outline=LIME + (int(235 * edge * a),), width=4)
        canvas.alpha_composite(fr)


# ---------------------------------------------------------------- scenes
def scene_intro(canvas, t):
    # PushFPS Native's mark: a lime line opens, the logo rises over it, a bright frame runs along the line.
    away = in_out(at(t, beat(7.2), beat(8)))
    a = 1 - away
    zoom = 1 + 0.06 * away
    line_on = out_expo(at(t, 0.15, 1.05))
    logo_on = out_expo(at(t, 0.6, 1.7))
    sweep = in_out(at(t, beat(4), beat(4) + 0.75))
    cx, cy = 960, 610
    lw = 820 * line_on * zoom
    if lw > 2:
        glow = Image.new("L", (int(lw) + 120, 120), 0)
        ImageDraw.Draw(glow).rounded_rectangle((60, 56, 60 + int(lw), 63), radius=3, fill=255)
        gl = glow.filter(ImageFilter.GaussianBlur(16))
        g = Image.new("RGBA", glow.size, LIME + (0,))
        g.putalpha(Image.eval(gl, lambda v: min(255, int(v * 1.3))))
        ImageDraw.Draw(g).rounded_rectangle((60, 57, 60 + int(lw), 62), radius=3, fill=LIME + (255,))
        put(canvas, g, cx - lw / 2 - 60, cy - 60, a)
        if 0 < sweep < 1:
            rw = 150
            run = Image.new("RGBA", (rw, 12), (255, 255, 255, 0))
            ra = Image.new("L", (rw, 12), 0)
            for i in range(rw):
                ImageDraw.Draw(ra).line([(i, 2), (i, 9)], fill=int(255 * math.sin(math.pi * i / (rw - 1)) ** 2 * math.sin(math.pi * sweep)))
            run.putalpha(ra)
            put(canvas, run, cx - lw / 2 + (lw - rw) * sweep, cy - 6, a)
    if logo_on > 0.01:
        lg = logo("native", int(760 * zoom * (0.9 + 0.1 * logo_on)))
        put(canvas, lg, cx - lg.width / 2, cy - 40 - lg.height + (1 - logo_on) * 40, a * logo_on)
    k = out_cubic(at(t, beat(5), beat(5) + 0.3))
    if k > 0.01:
        sp = text_sprite([("Your ", T1), ("PC games", LIME), (", pushed further", T1)], "title", 64)
        put(canvas, sp, cx - sp.width / 2, cy + 50 + (1 - k) * 22, a * k)
    edge_flash(canvas, (t - beat(4)) / 1.3, a)


def scene_menu(canvas, t):
    # The in-game menu over a game, its tabs one after another (PushFPS Native's own photographs).
    b0, b1 = 8, 20
    enter = out_cubic(at(t, beat(b0), beat(b0) + 0.35))
    a = enter * (1 - at(t, beat(b1) - 0.2, beat(b1)))
    tabs = [("tab0-2.png", beat(b0)), ("tab1-2.png", beat(12)), ("tab2-2.png", beat(15)), ("tab3-2.png", beat(17.5))]
    drift = (t - beat(b0)) * 6
    for i, (name, start) in enumerate(tabs):
        nxt = tabs[i + 1][1] if i + 1 < len(tabs) else 1e9
        k = 1.0 if i == 0 else in_out(at(t, start, start + 0.3))
        if k <= 0.01 or t >= nxt + 0.3:
            continue
        framed(canvas, os.path.join(MENU, name), 960, 470, 1380, a * k, dy=-drift * 0.0)
    caption(canvas, t, beat(b0) + 0.3, beat(12) - 0.05, "Tune it while you play", "Ctrl+Shift+N opens the menu over the game")
    caption(canvas, t, beat(12), beat(15) - 0.05, "Native HDR", "SDR games on an HDR screen: peak, paper white, highlights")
    caption(canvas, t, beat(15), beat(17.5) - 0.05, "Sharpening and colour", "Contrast-adaptive, no halos")
    caption(canvas, t, beat(17.5), beat(b1), "Every change shows at once", "And is kept for that game")


def scene_site(canvas, t, b0, b1, name, title, sub, head):
    enter = out_cubic(at(t, beat(b0), beat(b0) + 0.35))
    a = enter * (1 - at(t, beat(b1) - 0.2, beat(b1)))
    heading(canvas, head, 92, enter, a)
    framed(canvas, os.path.join(SITE, name), 960, 575, 1180, a, dy=(1 - enter) * 30)
    caption(canvas, t, beat(b0) + 0.3, beat(b1), title, sub)


def scene_fg(canvas, t):
    scene_site(canvas, t, 20, 28, "site-hero.png", "2X, 3X or 4X frame generation", "Its own: any graphics card that runs Direct3D 11",
               [("Frame generation ", T1), ("for any card", LIME)])


def scene_safety(canvas, t):
    facts(canvas, t, 28, 36, [("Safe by ", T1), ("design", LIME)],
          [("Single-player games only", "Anti-cheat can't tell a frame rate tool from a cheat"),
           ("Refuses anti-cheat games", "Easy Anti-Cheat, BattlEye, Vanguard and more"),
           ("Reads Steam's own record", "Games with Valve Anti-Cheat are refused"),
           ("Online play? Play offline", "It asks first, and reminds you at every start")],
          ("When a game isn't safe, it stays out", "And tells you why"))


def scene_app(canvas, t):
    b0, b1 = 36, 44
    enter = out_cubic(at(t, beat(b0), beat(b0) + 0.35))
    a = enter * (1 - at(t, beat(b1) - 0.2, beat(b1)))
    heading(canvas, [("The ", T1), ("PushFPS Native", LIME), (" app", T1)], 92, enter, a)
    framed(canvas, os.path.join(V.SHOTS, "V-native-app.png"), 960, 575, 1180, a, dy=(1 - enter) * 30)
    caption(canvas, t, beat(b0) + 0.3, beat(40), "One file beside the game", "Add a game, install, play. Remove it any time")
    caption(canvas, t, beat(40), beat(b1), "Free and open source", "No account, nothing sent anywhere")


def scene_bridge(canvas, t):
    t0, t1 = beat(44), beat(48)
    enter = out_cubic(at(t, t0, t0 + 0.3))
    a = enter * (1 - at(t, t1 - 0.2, t1))
    sp = text_sprite([("And now", T1)], "title", 92)
    put(canvas, sp, 960 - sp.width / 2, 360 + (1 - enter) * 24, a)
    k = out_cubic(at(t, t0 + 0.45, t0 + 0.8))
    lg = logo("pushfps", 640)
    put(canvas, sp := text_sprite([("inside ", T1)], "title", 92), 960 - (sp.width + lg.width) / 2 - 10, 500 + (1 - k) * 24, a * k)
    put(canvas, lg, 960 - (sp.width + lg.width) / 2 + sp.width + 6, 486 + (1 - k) * 24, a * k)


def scene_home(canvas, t):
    b0, b1 = 48, 54
    cam = cam_mix(cam_base(), cam_region(0, 40, 700, 420, max_s=1.7), in_out_cubic(at(t, beat(49), beat(49) + 0.7)))
    enter = out_cubic(at(t, beat(b0), beat(b0) + 0.3))
    leave = at(t, beat(b1) - 0.18, beat(b1))
    window(canvas, "V-home", cam, alpha=enter * (1 - leave), shadow=clamp(1.7 - cam[0]))
    lit = at(t, beat(50.4), beat(50.4) + 0.3) * (1 - at(t, beat(b1) - 0.2, beat(b1)))
    focus(canvas, cam, NAV_NATIVE, lit, radius=8, grow=6, blur=5.0, dim=0.36)
    highlight(canvas, cam, NAV_NATIVE, lit * 0.9, radius=8, grow=6)
    scrim(canvas, cam, enter * (1 - leave))
    caption(canvas, t, beat(b0) + 0.2, beat(b1), "Native mode in PushFPS 4.7", "Consoles on one side, your PC games on the other")


def scene_native(canvas, t):
    b0, b1 = 54, 62
    enter = out_cubic(at(t, beat(b0), beat(b0) + 0.3))
    leave = at(t, beat(b1) - 0.18, beat(b1))
    zoom = in_out_cubic(at(t, beat(57.5), beat(57.5) + 0.7))
    cam = cam_mix(cam_base(), cam_region(*NATIVE_SETTINGS, max_s=1.5), zoom)
    window(canvas, "V-native", cam, alpha=enter * (1 - leave), shadow=clamp(1.7 - cam[0]))
    lit = at(t, beat(58.4), beat(58.4) + 0.3) * (1 - at(t, beat(b1) - 0.2, beat(b1)))
    focus(canvas, cam, NATIVE_SETTINGS, lit, radius=8, grow=6, blur=5.0, dim=0.36)
    scrim(canvas, cam, enter * (1 - leave))
    caption(canvas, t, beat(b0) + 0.2, beat(57.8), "Your games, one list", "Install or remove PushFPS Native with one click")
    caption(canvas, t, beat(57.8), beat(b1), "Set it up per game", "Frame generation, HDR, sharpening, the frame rate limit")


def scene_guard(canvas, t, b0, b1, name, rect, title, sub):
    enter = out_cubic(at(t, beat(b0), beat(b0) + 0.3))
    leave = at(t, beat(b1) - 0.18, beat(b1))
    cam = cam_mix(cam_base(), cam_region(rect[0], rect[1] - 160, rect[2], rect[3] + 320, max_s=1.6),
                  in_out_cubic(at(t, beat(b0 + 0.6), beat(b0 + 0.6) + 0.7)))
    window(canvas, name, cam, alpha=enter * (1 - leave), shadow=clamp(1.7 - cam[0]))
    lit = at(t, beat(b0 + 1.4), beat(b0 + 1.4) + 0.3) * (1 - at(t, beat(b1) - 0.2, beat(b1)))
    focus(canvas, cam, rect, lit, radius=8, grow=6, blur=5.0, dim=0.36)
    highlight(canvas, cam, rect, lit * 0.9, radius=8, grow=6)
    scrim(canvas, cam, enter * (1 - leave))
    caption(canvas, t, beat(b0) + 0.2, beat(b1), title, sub)


def scene_vac(canvas, t):
    scene_guard(canvas, t, 62, 67, "V-native-vac", NATIVE_BLOCKED, "Valve Anti-Cheat? Refused", "The same safety rules as the app itself")


def scene_online(canvas, t):
    scene_guard(canvas, t, 67, 72, "V-native-online", NATIVE_ONLINE, "Online play? Your word first", "Install only to play offline")


def scene_get(canvas, t):
    scene_guard(canvas, t, 72, 80, "V-settings-native", SETTINGS_ROW, "One click to get it", "When you install PushFPS, or later in Settings")


def scene_outro(canvas, t):
    t0 = beat(80)
    k = out_expo(at(t, t0, t0 + 0.7))
    fade = 1 - at(t, DURATION - 0.9, DURATION - 0.15)
    lg = logo("native", int(820 * (1.1 - 0.1 * k)))
    put(canvas, lg, 960 - lg.width / 2, 420 - lg.height / 2 - 40, k * fade)
    line_on = out_expo(at(t, t0 + 0.25, t0 + 1.1))
    lwid = int(760 * line_on)
    if lwid > 4:
        put(canvas, Image.new("RGBA", (lwid, 5), LIME + (255,)), 960 - lwid / 2, 600, fade)
    k2 = out_cubic(at(t, beat(84), beat(84) + 0.35))
    if k2 > 0.01:
        sp = text_sprite([("Out now", LIME), ("   and in PushFPS 4.7", T1)], "title", 80)
        put(canvas, sp, 960 - sp.width / 2, 640 + (1 - k2) * 24, k2 * fade)
        k3 = out_cubic(at(t, beat(85.5), beat(85.5) + 0.35))
        sp2 = words("Free and open source   github.com/DosukaSOL/PushFPS-Native", "body", 36, T2)
        put(canvas, sp2, 960 - sp2.width / 2, 770 + (1 - k3) * 18, k3 * fade)
        sp3 = words("Single-player games without anti-cheat only", "body", 30, T3)
        put(canvas, sp3, 960 - sp3.width / 2, 826 + (1 - k3) * 18, k3 * fade)
    edge_flash(canvas, (t - beat(84)) / 1.2, fade)


def frame(t):
    canvas = V.background().copy()
    if t < beat(8):
        scene_intro(canvas, t)
    if beat(8) - 0.05 <= t < beat(20):
        scene_menu(canvas, t)
    if beat(20) <= t < beat(28):
        scene_fg(canvas, t)
    if beat(28) <= t < beat(36):
        scene_safety(canvas, t)
    if beat(36) <= t < beat(44):
        scene_app(canvas, t)
    if beat(44) <= t < beat(48):
        scene_bridge(canvas, t)
    if beat(48) <= t < beat(54):
        scene_home(canvas, t)
    if beat(54) <= t < beat(62):
        scene_native(canvas, t)
    if beat(62) <= t < beat(67):
        scene_vac(canvas, t)
    if beat(67) <= t < beat(72):
        scene_online(canvas, t)
    if beat(72) <= t < beat(80):
        scene_get(canvas, t)
    if t >= beat(80):
        scene_outro(canvas, t)
    return canvas.convert("RGB")


V.frame = frame
V.PARTS = [("intro", 0, 8), ("menu", 8, 20), ("fg", 20, 28), ("safety", 28, 36), ("app", 36, 44), ("bridge", 44, 48),
           ("pushfps", 48, 62), ("guards", 62, 72), ("get", 72, 80), ("outro", 80, None)]

if __name__ == "__main__":
    V.main()
