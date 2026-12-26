#pragma once
// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DosukaSOL and the PushFPS contributors. Part of PushFPS, a modified version of Veyra.
//
// PushFPS 4.9: colour vision assist. For a player whose eyes do not tell some colours apart (about one man
// in twelve and one woman in two hundred), colours that differ only in what the eye misses are moved to where
// it does see a difference: red against green made lighter or darker and bluer, blue against yellow made
// redder or greener. What is grey stays exactly grey and what everyone sees the same stays the same.
//
// How (daltonization, after Fidaner, Lin and Ozguven 2005): what the eye sees is simulated with Machado,
// Oliveira and Fernandes' matrices (2009, severity 1.0, linear sRGB primaries); the part of the colour that
// simulation loses is the error; the error is added back to the channels that eye still sees:
//   protan and deutan (red / green):   + (0, 0.7 er + eg, 0.7 er + eb)
//   tritan (blue / yellow):            + (er + 0.7 eb, eg + 0.7 eb, 0)
// times the strength. Each simulation's rows add up to 1, so white and every grey have no error.
//
// Where: the present shader (shaders/PushColourVision.hlsli, called by PresentBlit.hlsl), in linear light,
// for what is shown only. Recordings, the instant replay, streams and the virtual camera keep the original
// colours (viewers see the game as it is). Preference pushColourVision (0 off, 1 protan, 2 deutan, 3 tritan)
// and pushColourVisionStrength (percent, 25..100); process wide, read at every presented frame.
//
// The shader gets it in free bits of its flags (PresentBlit's srcDims.z; nothing else moves): bits 11-12 the
// mode, 13-16 the strength in sixteenths minus one, 17 "the picture is sRGB-encoded" (an SDR output, whose
// frames are encoded values: decoded, assisted and encoded again). This header is the reference the graphics
// test holds the shader to (tests/integration/PushGpuTests.cpp testColourVision, through PushColourVisionCheck.hlsl).
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace veyra::engine {

enum class PushColourVisionMode : uint32_t { Off = 0, Protan = 1, Deutan = 2, Tritan = 3 };

inline constexpr uint32_t kPushColourModeShift = 11;
inline constexpr uint32_t kPushColourLevelShift = 13;
inline constexpr uint32_t kPushColourEncodedBit = 1u << 17;
inline constexpr int kPushColourMinPercent = 25;

using PushMat3 = std::array<float, 9>;   // row major

// Machado, Oliveira and Fernandes 2009, severity 1.0, linear RGB.
inline constexpr PushMat3 kPushSimProtan{0.152286f, 1.052583f, -0.204868f, 0.114503f, 0.786281f, 0.099216f, -0.003882f, -0.048116f, 1.051998f};
inline constexpr PushMat3 kPushSimDeutan{0.367322f, 0.860646f, -0.227968f, 0.280085f, 0.672501f, 0.047413f, -0.011820f, 0.042940f, 0.968881f};
inline constexpr PushMat3 kPushSimTritan{1.255528f, -0.076749f, -0.178779f, -0.078411f, 0.930809f, 0.147602f, 0.004733f, 0.691367f, 0.303900f};

// Percent (25..100) to the four bits the shader reads: sixteenths minus one, rounded to the nearest.
constexpr uint32_t pushColourLevel(int percent) {
    const int p = percent < kPushColourMinPercent ? kPushColourMinPercent : percent > 100 ? 100 : percent;
    const int sixteenths = (p * 16 + 50) / 100;   // 4..16
    return uint32_t(sixteenths - 1);
}
constexpr float pushColourStrength(uint32_t level) { return float((level & 15u) + 1u) / 16.0f; }

// The flags the presenter adds to the shader's (0 = off).
constexpr uint32_t pushColourVisionFlags(PushColourVisionMode mode, int percent, bool encoded) {
    if (mode == PushColourVisionMode::Off || uint32_t(mode) > 3u) return 0u;
    return (uint32_t(mode) << kPushColourModeShift) | (pushColourLevel(percent) << kPushColourLevelShift) | (encoded ? kPushColourEncodedBit : 0u);
}

// The reference: one linear colour (any brightness, as in an HDR output) through the assist.
inline std::array<float, 3> pushColourAssistLinear(std::array<float, 3> rgb, uint32_t flags) {
    const uint32_t mode = (flags >> kPushColourModeShift) & 3u;
    if (!mode) return rgb;
    const float s = pushColourStrength(flags >> kPushColourLevelShift);
    const PushMat3& m = mode == 1u ? kPushSimProtan : mode == 2u ? kPushSimDeutan : kPushSimTritan;
    const float c[3] = {std::max(rgb[0], 0.0f), std::max(rgb[1], 0.0f), std::max(rgb[2], 0.0f)};
    float e[3];
    for (int r = 0; r < 3; ++r) e[r] = c[r] - (m[size_t(r * 3)] * c[0] + m[size_t(r * 3 + 1)] * c[1] + m[size_t(r * 3 + 2)] * c[2]);
    const std::array<float, 3> add = mode == 3u ? std::array<float, 3>{e[0] + 0.7f * e[2], e[1] + 0.7f * e[2], 0.0f}
                                          : std::array<float, 3>{0.0f, 0.7f * e[0] + e[1], 0.7f * e[0] + e[2]};
    return {std::max(c[0] + s * add[0], 0.0f), std::max(c[1] + s * add[1], 0.0f), std::max(c[2] + s * add[2], 0.0f)};
}

inline float pushSrgbToLinear(float v) {
    v = std::clamp(v, 0.0f, 1.0f);
    return v <= 0.04045f ? v / 12.92f : std::pow((v + 0.055f) / 1.055f, 2.4f);
}
inline float pushLinearToSrgb(float v) {
    v = std::max(v, 0.0f);
    return v <= 0.0031308f ? v * 12.92f : 1.055f * std::pow(v, 1.0f / 2.4f) - 0.055f;
}

// What the shader does with the value it holds: decoded first when the flags say the picture is encoded.
inline std::array<float, 3> pushColourAssist(std::array<float, 3> rgb, uint32_t flags) {
    if (!((flags >> kPushColourModeShift) & 3u)) return rgb;
    if (!(flags & kPushColourEncodedBit)) return pushColourAssistLinear(rgb, flags);
    auto lin = pushColourAssistLinear({pushSrgbToLinear(rgb[0]), pushSrgbToLinear(rgb[1]), pushSrgbToLinear(rgb[2])}, flags);
    return {std::clamp(pushLinearToSrgb(lin[0]), 0.0f, 1.0f), std::clamp(pushLinearToSrgb(lin[1]), 0.0f, 1.0f), std::clamp(pushLinearToSrgb(lin[2]), 0.0f, 1.0f)};
}

// Process wide, set by the interface (Preferences.cpp), read by the presenter at every frame.
namespace push_colour_detail {
inline std::atomic<uint32_t> mode{0};
inline std::atomic<int> percent{100};
}
inline void setPushColourVision(uint32_t mode, int percent) {
    push_colour_detail::mode.store(mode <= 3u ? mode : 0u, std::memory_order_relaxed);
    push_colour_detail::percent.store(std::clamp(percent, kPushColourMinPercent, 100), std::memory_order_relaxed);
}
inline PushColourVisionMode pushColourVisionMode() { return PushColourVisionMode(push_colour_detail::mode.load(std::memory_order_relaxed)); }
inline int pushColourVisionPercent() { return push_colour_detail::percent.load(std::memory_order_relaxed); }

}  // namespace veyra::engine
