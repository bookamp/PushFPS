// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DosukaSOL and the PushFPS contributors. Part of PushFPS, a modified version of Veyra.
//
// Test only (tests/integration/PushGpuTests.cpp testDeband): runs the present shader's band smoothing
// (PushDeband.hlsli, the same file PresentBlit.hlsl includes) over a test picture, one thread per pixel, sampling
// at the pixel's centre as the present shader does where the picture and the window line up. The program never
// loads it.
#include "PushDeband.hlsli"

Texture2D<float4> picture : register(t0);
RWTexture2D<float4> smoothed : register(u0);
SamplerState pointClamp : register(s0);
SamplerState bilinearClamp : register(s1);

cbuffer Constants : register(b0)
{
    uint width;
    uint height;
    uint flags;
    uint pad0;
};

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= width || id.y >= height) return;
    const float2 size = float2(width, height);
    const float2 uv = (float2(id.xy) + 0.5) / size;
    const float4 c = picture.Load(int3(id.xy, 0));
    smoothed[id.xy] = float4(PushDeband(picture, bilinearClamp, uv, size, c.rgb, flags, float2(id.xy)), c.a);
}
