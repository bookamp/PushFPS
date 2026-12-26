#pragma once
// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DosukaSOL and the PushFPS contributors. Part of PushFPS, a modified version of Veyra.
//
// PushFPS 4.9: smoothing the bands of a compressed picture. A video coder keeps a slow ramp (a sky, a dark room,
// fog) as a few flat steps, and a capture card's MJPEG, PS5 Remote Play and Xbox streaming show those steps as
// bands. The present shader (shaders/PushDeband.hlsli, called by PresentBlit.hlsl right after the picture is
// sampled) smooths a pixel only where everything round it is within a step of it, so edges, textures and text are
// left exactly as they were. The idea is the one video players' "deband" filters use (f3kdb, mpv); the code is
// PushFPS's own.
//
// What is shown only: recordings, streams and the comparison's original side are not smoothed. Preference
// pushDeband (0 off, 1 light, 2 medium, 3 strong); process wide, read at every presented frame. It costs eight
// more texture reads a pixel while it is on, and nothing while it is off (no bits, and the exact copy path for
// a picture the size of the window stays as it was).
//
// The shader gets it in free bits of its flags: bit 18 on, bits 19-20 the strength, bit 21 "linear light" (an
// scRGB output, where a step is judged relative to the pixel's brightness), bit 22 a 10-bit output (HDR10: the
// grain is a quarter as strong). All below 2^24, so the float that carries them holds them exactly. Colour vision assist has bits 11-17
// (PushColourVision.h); the shader's own flags end at bit 10.
#include <algorithm>
#include <atomic>
#include <cstdint>

namespace veyra::engine {

inline constexpr uint32_t kPushDebandOnBit = 1u << 18;
inline constexpr uint32_t kPushDebandLevelShift = 19;
inline constexpr uint32_t kPushDebandLinearBit = 1u << 21;
inline constexpr uint32_t kPushDebandTenBitBit = 1u << 22;

// choice 0 off, 1 light, 2 medium, 3 strong.
constexpr uint32_t pushDebandFlags(int choice, bool linear, bool tenBit = false) {
    if (choice <= 0) return 0u;
    const uint32_t level = uint32_t((choice > 3 ? 3 : choice) - 1);
    return kPushDebandOnBit | (level << kPushDebandLevelShift) | (linear ? kPushDebandLinearBit : 0u) |
           (tenBit && !linear ? kPushDebandTenBitBit : 0u);
}

namespace push_deband_detail { inline std::atomic<int> choice{0}; }
inline void setPushDeband(int choice) { push_deband_detail::choice.store(std::clamp(choice, 0, 3), std::memory_order_relaxed); }
inline int pushDeband() { return push_deband_detail::choice.load(std::memory_order_relaxed); }

}  // namespace veyra::engine
