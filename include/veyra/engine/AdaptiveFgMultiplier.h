// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DosukaSOL and the PushFPS contributors. Part of PushFPS, a modified version of Veyra.
#pragma once
// The engine's names for PushFPS's adaptive multiplier. Veyra took engine/PushAdaptiveFg.h over under these
// names (19 November 2026) and its engine code uses them; in PushFPS both names are the one implementation,
// so nothing exists twice and the tests of the original cover what the engine runs.
#include "veyra/engine/PushAdaptiveFg.h"

namespace veyra::engine {
inline unsigned adaptiveFgMultiplier(FrameGenerationBackend backend,unsigned ceiling,double contentFps,double targetFps){
    return pushAdaptiveFgMultiplier(backend,ceiling,contentFps,targetFps);
}
using AdaptiveFgGate=PushAdaptiveFgGate;
}
