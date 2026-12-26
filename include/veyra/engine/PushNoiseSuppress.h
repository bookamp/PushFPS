// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DosukaSOL and the PushFPS contributors. Part of PushFPS, a modified version of Veyra.
#pragma once
// PushFPS 4.9: noise suppression for the microphone (Streaming mode's microphone filters, preference
// micNoise; off unless switched on). It runs RNNoise (third_party/rnnoise, BSD-3-Clause), a small recurrent
// network that tells speech from steady and moving noise (fans, keyboards, traffic) and turns each band of
// the noise down, first in the microphone chain (PushAudioMix.cpp), before the rumble filter, EQ, gate and
// compressor, so every recording, stream and PS5 voice chat gets the cleaned voice.
//
// RNNoise works on 10 ms frames of 480 samples at 48 kHz (the microphone capture's own rate), one state per
// channel, with samples in 16-bit scale, and answers one frame later than it was given (its windows overlap:
// measured, a tone that starts at sample 9700 comes out at 10180). Packets of any length are cut into those
// frames through a FIFO, so what comes out is exactly kLatency samples (20 ms) later than what went in, always:
// the same 20 ms whether a packet holds 1 sample or 5000. When both channels of a frame are the same (a mono
// microphone, which the capture doubles), one state does the work and its answer goes to both.
//
// `mix` keeps that share of the original voice under the cleaned one (0 = only the cleaned voice), which
// softens what the network sometimes takes away from a voice; the original is taken from the frame before,
// where RNNoise's answer stands, so the two never comb. Switching on or off starts the FIFO again
// (silence for 10 ms when switched on): a choice made in a menu, not something that changes while talking.
//
// No platform headers. tests/unit/PushNoiseSuppressTests.cpp feeds it speech-like and noise signals.
#include <array>
#include <cstddef>
#include <memory>

namespace veyra::engine {

class PushNoiseSuppressor {
public:
    static constexpr int kFrame = 480;          // RNNoise's frame: 10 ms at 48 kHz
    static constexpr int kLatency = 2 * kFrame; // what comes out is this many samples later: the FIFO and RNNoise's own frame
    static constexpr float kScale = 32768.0f;   // RNNoise takes and gives 16-bit scale

    PushNoiseSuppressor();
    ~PushNoiseSuppressor();
    PushNoiseSuppressor(const PushNoiseSuppressor&) = delete;
    PushNoiseSuppressor& operator=(const PushNoiseSuppressor&) = delete;

    // On or off, and the share of the original kept (0..0.5). Changing `on` starts the FIFO again.
    void configure(bool on, float mix = 0.0f);
    bool on() const { return on_; }
    // 48 kHz interleaved stereo, in place. Off: untouched.
    void process(float* stereo, size_t frames);
    // How sure RNNoise was that the last frame held speech (0..1; 0 while off): the interface, tests.
    float voiceProbability() const { return voice_; }
    // Whether the network could be set up (false only if memory ran out): the interface says so.
    bool available() const { return available_; }

private:
    struct State;
    void runFrame();
    std::unique_ptr<State> state_;
    std::array<std::array<float, kFrame>, 2> in_{}, out_{}, before_{};
    int fill_ = 0;
    bool on_ = false, available_ = true;
    float mix_ = 0.0f, voice_ = 0.0f;
};

}  // namespace veyra::engine
