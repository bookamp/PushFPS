// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DosukaSOL and the PushFPS contributors. Part of PushFPS, a modified version of Veyra.
//
// PushFPS 4.9: smoothing the bands of a compressed picture (include/veyra/engine/PushDeband.h says what it is).
// A video coder keeps a slow ramp (a sky, a dark room, fog) as a few flat steps; on a capture card's MJPEG, PS5
// Remote Play or Xbox streaming the steps show as bands. Here a pixel looks at eight places around it, a random
// distance and angle away (fixed per screen pixel, so the pattern never crawls); when every one of them is
// within a step of it, the ramp is flat there and the pixel takes their average, plus a fraction of a step of
// grain so an 8-bit output does not make new bands of its own; anything with more contrast (an edge, a texture,
// text) fails the test and is left exactly as it was.
//
// Flags (PresentBlit's srcDims.z): bit 18 on, bits 19-20 the strength (0 light, 1 medium, 2 strong), bit 21 the
// picture is linear light (an scRGB output): steps are then judged relative to the pixel's brightness and no grain
// is added; bit 22 the output has 10 bits (HDR10), so the grain is a quarter as strong.
// tests/integration/PushGpuTests.cpp testDeband runs this through PushDebandCheck.hlsl.
#ifndef PUSHFPS_DEBAND_HLSLI
#define PUSHFPS_DEBAND_HLSLI

float PushDebandHash(float2 p)
{
    // Integer hash of the pixel position (no sin: the same answer on every graphics card).
    uint2 q = uint2(int2(p));
    uint h = q.x * 0x8da6b343u ^ q.y * 0xd8163841u;
    h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; h ^= h >> 15;
    return float(h & 0xFFFFFFu) / 16777216.0;
}

float3 PushDeband(Texture2D<float4> tex, SamplerState bilinear, float2 uv, float2 size, float3 c, uint flags, float2 pixel)
{
    float3 result = c;
    if ((flags & 262144u) != 0u) {
        const uint strength = (flags >> 19) & 3u;
        const float bandStep = strength == 0u ? 1.5 / 255.0 : (strength == 1u ? 2.5 / 255.0 : 4.0 / 255.0);
        const float radius = strength == 0u ? 8.0 : (strength == 1u ? 12.0 : 16.0);
        const bool linearLight = (flags & 2097152u) != 0u;
        const float3 limit = linearLight ? bandStep * 3.0 * (max(c, 0.0) + 0.02) : float3(bandStep, bandStep, bandStep);
        const float angle = PushDebandHash(pixel) * 6.2831853;
        const float reach = radius * (0.5 + 0.5 * PushDebandHash(pixel + float2(17.0, 29.0)));
        float3 sum = 0.0;
        bool isFlat = true;
        [unroll] for (int i = 0; i < 4; ++i) {
            // Eight directions 45 degrees apart (each offset and its opposite): one of them always crosses an edge
            // closer than about nine tenths of the reach, so a pixel that near an edge is never smoothed.
            const float a = angle + 0.7853982 * float(i);
            const float2 toward = reach * float2(cos(a), sin(a)) / size;
            const float3 s1 = tex.SampleLevel(bilinear, uv + toward, 0).rgb;
            const float3 s2 = tex.SampleLevel(bilinear, uv - toward, 0).rgb;
            isFlat = isFlat && all(abs(s1 - c) <= limit) && all(abs(s2 - c) <= limit);
            sum += s1 + s2;
        }
        if (isFlat) {
            result = sum / 8.0;
            if (!linearLight) result += (PushDebandHash(pixel + float2(41.0, 7.0)) - 0.5) / ((flags & 4194304u) != 0u ? 1020.0 : 255.0);
        }
    }
    return result;
}

#endif
