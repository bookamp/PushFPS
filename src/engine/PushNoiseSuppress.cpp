// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DosukaSOL and the PushFPS contributors. Part of PushFPS, a modified version of Veyra.
#include "veyra/engine/PushNoiseSuppress.h"

#include <rnnoise.h>

#include <algorithm>
#include <cmath>

namespace veyra::engine {

struct PushNoiseSuppressor::State {
    DenoiseState* channel[2] = {nullptr, nullptr};
    ~State() {
        for (auto*& s : channel)
            if (s) { rnnoise_destroy(s); s = nullptr; }
    }
};

PushNoiseSuppressor::PushNoiseSuppressor() = default;
PushNoiseSuppressor::~PushNoiseSuppressor() = default;

void PushNoiseSuppressor::configure(bool on, float mix) {
    mix_ = std::isfinite(mix) ? std::clamp(mix, 0.0f, 0.5f) : 0.0f;
    if (on == on_) return;
    on_ = on;
    fill_ = 0;
    voice_ = 0.0f;
    for (auto& c : in_) c.fill(0.0f);
    for (auto& c : out_) c.fill(0.0f);
    for (auto& c : before_) c.fill(0.0f);
    state_.reset();
    if (!on) return;
    // Two fresh states: a network that heard something else before would answer for that for a moment.
    auto fresh = std::make_unique<State>();
    fresh->channel[0] = rnnoise_create(nullptr);
    fresh->channel[1] = rnnoise_create(nullptr);
    available_ = fresh->channel[0] && fresh->channel[1];
    if (available_) state_ = std::move(fresh);
    else on_ = false;
}

void PushNoiseSuppressor::runFrame() {
    // RNNoise reads and writes 16-bit scale and answers for the frame before (its own frame of delay), so the
    // original kept under the cleaned voice is the frame before too. The higher voice probability is kept.
    std::array<float, kFrame> scaled{}, cleaned{};
    const bool same = in_[0] == in_[1] && before_[0] == before_[1];
    float voice = 0.0f;
    for (int c = 0; c < (same ? 1 : 2); ++c) {
        for (int i = 0; i < kFrame; ++i) scaled[size_t(i)] = in_[size_t(c)][size_t(i)] * kScale;
        const float v = rnnoise_process_frame(state_->channel[c], cleaned.data(), scaled.data());
        voice = std::max(voice, std::isfinite(v) ? v : 0.0f);
        for (int i = 0; i < kFrame; ++i) {
            const float wet = std::isfinite(cleaned[size_t(i)]) ? cleaned[size_t(i)] / kScale : 0.0f;
            out_[size_t(c)][size_t(i)] = wet + mix_ * (before_[size_t(c)][size_t(i)] - wet);
        }
    }
    if (same) out_[1] = out_[0];
    before_ = in_;
    voice_ = std::clamp(voice, 0.0f, 1.0f);
}

void PushNoiseSuppressor::process(float* stereo, size_t frames) {
    if (!on_ || !state_ || !stereo) return;
    for (size_t i = 0; i < frames; ++i) {
        // The sample that went in kFrame samples ago comes out now, cleaned.
        // A sample that is not a number, or far past full scale, is no voice: it goes in as silence or full scale.
        const float l = std::isfinite(stereo[i * 2]) ? std::clamp(stereo[i * 2], -1.0f, 1.0f) : 0.0f;
        const float r = std::isfinite(stereo[i * 2 + 1]) ? std::clamp(stereo[i * 2 + 1], -1.0f, 1.0f) : 0.0f;
        stereo[i * 2] = out_[0][size_t(fill_)];
        stereo[i * 2 + 1] = out_[1][size_t(fill_)];
        in_[0][size_t(fill_)] = l;
        in_[1][size_t(fill_)] = r;
        if (++fill_ == kFrame) {
            runFrame();
            fill_ = 0;
        }
    }
}

}  // namespace veyra::engine
