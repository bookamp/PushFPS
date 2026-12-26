// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DosukaSOL and the PushFPS contributors. Part of PushFPS, a modified version of Veyra.
//
// Test only (tests/integration/PushGpuTests.cpp testColourVision): runs the present shader's colour vision
// assist (PushColourVision.hlsli, the same file PresentBlit.hlsl includes) over a row of colours, so the
// graphics test can hold it to the C++ reference (include/veyra/engine/PushColourVision.h) on the software
// renderer. The program never loads it.
#include "PushColourVision.hlsli"

Texture2D<float4> colours : register(t0);
RWTexture2D<float4> assisted : register(u0);

cbuffer Constants : register(b0)
{
    uint count;
    uint flags;
    uint pad0;
    uint pad1;
};

[numthreads(64, 1, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= count) return;
    const float4 c = colours.Load(int3(id.x, 0, 0));
    assisted[uint2(id.x, 0)] = float4(PushColourAssist(c.rgb, flags), c.a);
}
