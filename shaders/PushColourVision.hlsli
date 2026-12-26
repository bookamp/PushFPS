// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DosukaSOL and the PushFPS contributors. Part of PushFPS, a modified version of Veyra.
//
// PushFPS 4.9: colour vision assist (include/veyra/engine/PushColourVision.h is the reference and says what
// it is; change both together: tests/integration/PushGpuTests.cpp testColourVision holds this to it through
// PushColourVisionCheck.hlsl). Flags: bits 11-12 the mode (0 off, 1 protan, 2 deutan, 3 tritan), 13-16 the
// strength in sixteenths minus one, 17 the value is sRGB-encoded.
#ifndef PUSHFPS_COLOUR_VISION_HLSLI
#define PUSHFPS_COLOUR_VISION_HLSLI

static const float3x3 kPushSimProtan = float3x3(0.152286, 1.052583, -0.204868, 0.114503, 0.786281, 0.099216, -0.003882, -0.048116, 1.051998);
static const float3x3 kPushSimDeutan = float3x3(0.367322, 0.860646, -0.227968, 0.280085, 0.672501, 0.047413, -0.011820, 0.042940, 0.968881);
static const float3x3 kPushSimTritan = float3x3(1.255528, -0.076749, -0.178779, -0.078411, 0.930809, 0.147602, 0.004733, 0.691367, 0.303900);

float3 PushSrgbToLinear(float3 v)
{
    v = saturate(v);
    return select(v <= 0.04045, v / 12.92, pow((v + 0.055) / 1.055, 2.4));
}

float3 PushLinearToSrgb(float3 v)
{
    v = max(v, 0.0);
    return select(v <= 0.0031308, v * 12.92, 1.055 * pow(v, 1.0 / 2.4) - 0.055);
}

float3 PushColourAssist(float3 rgb, uint flags)
{
    const uint mode = (flags >> 11) & 3u;
    float3 result = rgb;
    if (mode != 0u) {
        const bool encoded = (flags & 131072u) != 0u;
        const float s = float(((flags >> 13) & 15u) + 1u) / 16.0;
        const float3x3 sim = mode == 1u ? kPushSimProtan : (mode == 2u ? kPushSimDeutan : kPushSimTritan);
        const float3 c = encoded ? PushSrgbToLinear(rgb) : max(rgb, 0.0);
        const float3 e = c - mul(sim, c);
        const float3 add = mode == 3u ? float3(e.r + 0.7 * e.b, e.g + 0.7 * e.b, 0.0)
                                      : float3(0.0, 0.7 * e.r + e.g, 0.7 * e.r + e.b);
        const float3 assisted = max(c + s * add, 0.0);
        result = encoded ? saturate(PushLinearToSrgb(assisted)) : assisted;
    }
    return result;
}

#endif
