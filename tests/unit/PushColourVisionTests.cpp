// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DosukaSOL and the PushFPS contributors. Part of PushFPS, a modified version of Veyra.
// Colour vision assist (include/veyra/engine/PushColourVision.h): the reference the present shader is held to.
#include "veyra/engine/PushColourVision.h"

#include <cmath>
#include <cstdio>

using namespace veyra::engine;

namespace {
int failures = 0;
void check(bool ok, const char* what) {
    std::printf("%s %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++failures;
}
using V3 = std::array<float, 3>;
V3 sim(const PushMat3& m, V3 c) {
    return {m[0] * c[0] + m[1] * c[1] + m[2] * c[2], m[3] * c[0] + m[4] * c[1] + m[5] * c[2], m[6] * c[0] + m[7] * c[1] + m[8] * c[2]};
}
float dist(V3 a, V3 b) { return std::sqrt((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2])); }
const PushMat3& simOf(int mode) { return mode == 1 ? kPushSimProtan : mode == 2 ? kPushSimDeutan : kPushSimTritan; }
}  // namespace

int main() {
    // The simulations keep white: every row adds up to 1.
    bool rows = true;
    for (int mode = 1; mode <= 3; ++mode)
        for (int r = 0; r < 3; ++r) rows = rows && std::fabs(simOf(mode)[size_t(r * 3)] + simOf(mode)[size_t(r * 3 + 1)] + simOf(mode)[size_t(r * 3 + 2)] - 1.0f) < 1e-5f;
    check(rows, "each simulation's rows add up to 1");

    // Flags: off is nothing; the strength is sixteenths minus one; the encoded bit.
    check(pushColourVisionFlags(PushColourVisionMode::Off, 100, true) == 0u, "off adds no flags");
    check(pushColourLevel(100) == 15u && pushColourLevel(25) == 3u && pushColourLevel(0) == 3u && pushColourLevel(500) == 15u, "strength: 25..100 percent");
    check(pushColourLevel(50) == 7u && std::fabs(pushColourStrength(pushColourLevel(50)) - 0.5f) < 1e-6f, "half strength is eight sixteenths");
    const uint32_t f = pushColourVisionFlags(PushColourVisionMode::Tritan, 100, true);
    check(((f >> kPushColourModeShift) & 3u) == 3u && ((f >> kPushColourLevelShift) & 15u) == 15u && (f & kPushColourEncodedBit) != 0u,
          "mode, strength and the encoded bit stand where the shader reads them");
    check(f < (1u << 24) && (f & 0x7FFu) == 0u, "the bits stay clear of the shader's own flags and exact in a float");

    // Grey stays grey, in every mode, strength and encoding, also brighter than SDR white (an HDR output).
    bool grey = true;
    for (int mode = 1; mode <= 3; ++mode)
        for (int pct : {25, 60, 100})
            for (bool enc : {false, true})
                for (float g : {0.0f, 0.04f, 0.2f, 0.5f, 1.0f, enc ? 1.0f : 6.0f}) {
                    const auto out = pushColourAssist({g, g, g}, pushColourVisionFlags(PushColourVisionMode(mode), pct, enc));
                    grey = grey && std::fabs(out[0] - g) < 2e-4f * (1 + g) && std::fabs(out[1] - g) < 2e-4f * (1 + g) && std::fabs(out[2] - g) < 2e-4f * (1 + g);
                }
    check(grey, "greys are untouched");

    // What matters: two colours that eye cannot tell apart (they differ only along what it misses) are told
    // apart after the assist. For each mode the direction its simulation loses most is searched for.
    for (int mode = 1; mode <= 3; ++mode) {
        V3 worst{};
        float least = 1e9f;
        for (int a = 0; a < 180; ++a)
            for (int b = 0; b < 360; b += 2) {
                const float th = float(a) * 3.14159265f / 180.0f, ph = float(b) * 3.14159265f / 180.0f;
                const V3 v{std::sin(th) * std::cos(ph), std::sin(th) * std::sin(ph), std::cos(th)};
                const float lost = dist(sim(simOf(mode), v), {0, 0, 0});
                if (lost < least) { least = lost; worst = v; }
            }
        const V3 c1{0.35f, 0.35f, 0.35f};
        const V3 c2{c1[0] + 0.12f * worst[0], c1[1] + 0.12f * worst[1], c1[2] + 0.12f * worst[2]};
        const uint32_t flags = pushColourVisionFlags(PushColourVisionMode(mode), 100, false);
        const float before = dist(sim(simOf(mode), c1), sim(simOf(mode), c2));
        const float after = dist(sim(simOf(mode), pushColourAssist(c1, flags)), sim(simOf(mode), pushColourAssist(c2, flags)));
        std::printf("    mode %d: the eye sees %.4f apart before, %.4f after\n", mode, before, after);
        check(after > 4.0f * before + 0.01f, mode == 1 ? "protan: colours it confuses are told apart"
                                       : mode == 2 ? "deutan: colours it confuses are told apart"
                                                   : "tritan: colours it confuses are told apart");
    }

    // Strength: half strength moves a colour half as far.
    const V3 red{0.8f, 0.2f, 0.1f};
    const auto full = pushColourAssist(red, pushColourVisionFlags(PushColourVisionMode::Deutan, 100, false));
    const auto half = pushColourAssist(red, pushColourVisionFlags(PushColourVisionMode::Deutan, 50, false));
    bool halfway = true;
    for (int c = 0; c < 3; ++c) halfway = halfway && std::fabs((half[size_t(c)] - red[size_t(c)]) * 2.0f - (full[size_t(c)] - red[size_t(c)])) < 1e-5f;
    check(halfway, "half strength moves a colour half as far");
    check(dist(full, red) > 0.05f, "a red is moved for a deutan eye");

    // Encoded input comes back encoded and within range; linear HDR values are kept; nothing negative comes out.
    const auto enc = pushColourAssist({1.0f, 0.0f, 0.0f}, pushColourVisionFlags(PushColourVisionMode::Protan, 100, true));
    check(enc[0] >= 0 && enc[0] <= 1 && enc[1] >= 0 && enc[1] <= 1 && enc[2] >= 0 && enc[2] <= 1, "an encoded colour stays within 0..1");
    const auto hdr = pushColourAssist({8.0f, 1.0f, 0.5f}, pushColourVisionFlags(PushColourVisionMode::Protan, 100, false));
    check(hdr[0] > 1.0f && hdr[1] >= 0 && hdr[2] >= 0, "a highlight brighter than white keeps its brightness");
    const auto neg = pushColourAssist({-0.5f, 0.2f, 0.9f}, pushColourVisionFlags(PushColourVisionMode::Tritan, 100, false));
    check(neg[0] >= 0 && neg[1] >= 0 && neg[2] >= 0, "nothing negative comes out");
    check(pushColourAssist(red, 0u) == red, "flags without a mode leave the colour alone");

    // The process-wide choice.
    check(pushColourVisionMode() == PushColourVisionMode::Off, "off unless chosen");
    setPushColourVision(2, 10);
    check(pushColourVisionMode() == PushColourVisionMode::Deutan && pushColourVisionPercent() == kPushColourMinPercent, "a choice is kept, its strength within range");
    setPushColourVision(9, 100);
    check(pushColourVisionMode() == PushColourVisionMode::Off, "an unknown mode is off");

    std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
