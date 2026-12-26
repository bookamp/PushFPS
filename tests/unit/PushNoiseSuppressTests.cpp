// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DosukaSOL and the PushFPS contributors. Part of PushFPS, a modified version of Veyra.
// The microphone's noise suppression (include/veyra/engine/PushNoiseSuppress.h) around RNNoise.
#include "veyra/engine/PushNoiseSuppress.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

using veyra::engine::PushNoiseSuppressor;

namespace {
int failures = 0;
void check(bool ok, const char* what) {
    std::printf("%s %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++failures;
}
constexpr double kPi = 3.14159265358979323846;
constexpr int kRate = 48000;

// Noise as a microphone picks it up (a fan, a room): white noise through a one-pole low-pass, so its energy
// falls with frequency. (Loud flat white noise sounds like a long "sss" and RNNoise lets much of it through, as
// it should a fricative: measured 2.6 dB at -35 dB, against 40 to 50 dB for this kind.)
struct Noise {
    uint32_t s = 12345;
    float low = 0.0f;
    float next() {
        s = s * 1664525u + 1013904223u;
        const float white = float(int32_t(s) >> 8) / float(1 << 23);
        low = 0.9f * low + 0.1f * white;
        return low * 3.0f;
    }
};

// A voice-like sound: a 140 Hz buzz with falling harmonics (a vowel), opening and closing four times a second.
float voice(int n) {
    const double t = double(n) / kRate;
    double v = 0;
    for (int h = 1; h <= 20; ++h) v += std::sin(2 * kPi * 140.0 * h * t + h * 0.7) / h;
    const double syllable = 0.5 - 0.5 * std::cos(2 * kPi * 4.0 * t);
    return float(0.12 * v * syllable * syllable);
}

std::vector<float> stereo(int frames, float (*left)(int), Noise* noise, float noiseLevel) {
    std::vector<float> s(size_t(frames) * 2);
    for (int i = 0; i < frames; ++i) {
        const float n = noise ? noise->next() * noiseLevel : 0.0f;
        const float v = (left ? left(i) : 0.0f) + n;
        s[size_t(i) * 2] = v;
        s[size_t(i) * 2 + 1] = v;
    }
    return s;
}

double rmsDb(const std::vector<float>& s, int from, int to) {
    double sum = 0;
    for (int i = from; i < to; ++i) sum += double(s[size_t(i) * 2]) * s[size_t(i) * 2];
    return 10.0 * std::log10(std::max(sum / std::max(1, to - from), 1e-20));
}

void run(PushNoiseSuppressor& p, std::vector<float>& s, int packet) {
    const int frames = int(s.size() / 2);
    for (int i = 0; i < frames; i += packet) p.process(s.data() + size_t(i) * 2, size_t(std::min(packet, frames - i)));
}
}  // namespace

int main() {
    {
        PushNoiseSuppressor p;
        Noise n;
        auto s = stereo(4800, voice, &n, 0.05f);
        const auto before = s;
        run(p, s, 480);
        check(s == before, "off: the microphone is untouched");
        p.configure(true);
        p.configure(false);
        run(p, s, 333);
        check(s == before, "switched off again: untouched again");
    }
    {
        // The delay is kLatency: a sweep that starts at sample 9700 lines up with the output 960 samples later, with
        // the original kept under it (mix), and in any packet size.
        // A sweep from 200 Hz to 8 kHz over 0.2 s, so no two lags of it look alike (a steady tone repeats).
        auto tone = [](int n) {
            if (n < 9700 || n >= 9700 + kRate / 5) return 0.0f;
            const double t = double(n - 9700) / kRate;
            return float(0.25 * std::sin(2 * kPi * (200.0 * t + 0.5 * (7800.0 / 0.2) * t * t)));
        };
        std::vector<float> base(size_t(24000) * 2);
        for (int i = 0; i < 24000; ++i) base[size_t(i) * 2] = base[size_t(i) * 2 + 1] = tone(i);
        const int packets[3] = {1, 480, 1777};
        std::vector<float> outs[3];
        for (int k = 0; k < 3; ++k) {
            PushNoiseSuppressor p;
            p.configure(true, 0.5f);
            auto s = base;
            run(p, s, packets[k]);
            outs[k] = s;
        }
        // Where the output lines up best with the input: RNNoise's windows overlap, so a little of a sound shows
        // a few milliseconds early, but the whole of it stands where the original (kept under it) stands.
        int best = -1;
        double bestScore = -1;
        for (int lag = 0; lag <= 2000; ++lag) {
            double score = 0;
            for (int i = 9700; i < 9700 + kRate / 5; ++i) score += double(base[size_t(i) * 2]) * outs[1][size_t(i + lag) * 2];
            if (score > bestScore) { bestScore = score; best = lag; }
        }
        std::printf("    the output lines up with the input %d samples later\n", best);
        check(best == PushNoiseSuppressor::kLatency, "the delay is 20 ms");
        check(outs[0] == outs[1] && outs[1] == outs[2], "the same answer whatever the packets' sizes");
    }
    {
        // Steady noise alone: turned well down once the network has heard it.
        PushNoiseSuppressor p;
        p.configure(true);
        Noise n;
        auto s = stereo(kRate * 4, nullptr, &n, 0.01f);
        const double in = rmsDb(s, kRate * 2, kRate * 4);
        run(p, s, 441);
        const double out = rmsDb(s, kRate * 2 + PushNoiseSuppressor::kLatency, kRate * 4);
        std::printf("    noise alone: %.1f dB in, %.1f dB out\n", in, out);
        check(out < in - 25.0, "steady noise alone is turned down by more than 25 dB");
        check(p.voiceProbability() < 0.5f, "and is not taken for a voice");
    }
    {
        // A voice in the same noise: what comes out holds far more than the noise alone gives, and the voice
        // keeps most of its level.
        PushNoiseSuppressor withVoice, noiseOnly;
        withVoice.configure(true);
        noiseOnly.configure(true);
        Noise a, b;
        auto s = stereo(kRate * 4, voice, &a, 0.01f);
        auto quiet = stereo(kRate * 4, nullptr, &b, 0.01f);
        auto clean = stereo(kRate * 4, voice, nullptr, 0.0f);
        run(withVoice, s, 512);
        run(noiseOnly, quiet, 512);
        const int from = kRate * 2 + PushNoiseSuppressor::kLatency, to = kRate * 4;
        const double voiced = rmsDb(s, from, to), left = rmsDb(quiet, from, to);
        const double voiceIn = rmsDb(clean, kRate * 2, kRate * 4);
        std::printf("    voice in noise: %.1f dB out (voice alone %.1f dB in), noise alone %.1f dB out\n", voiced, voiceIn, left);
        check(voiced > left + 25.0, "a voice comes through far above what is left of the noise");
        check(voiced > voiceIn - 6.0, "and keeps most of its level");
    }
    {
        // A mono microphone stays mono; a stereo one keeps its two channels apart.
        PushNoiseSuppressor p;
        p.configure(true);
        Noise n;
        auto s = stereo(kRate, voice, &n, 0.02f);
        run(p, s, 480);
        bool mono = true;
        for (size_t i = 0; i < s.size(); i += 2) mono = mono && s[i] == s[i + 1];
        check(mono, "a mono microphone stays mono");
        PushNoiseSuppressor q;
        q.configure(true);
        std::vector<float> st(size_t(kRate) * 2);
        for (int i = 0; i < kRate; ++i) { st[size_t(i) * 2] = voice(i); st[size_t(i) * 2 + 1] = 0.0f; }
        run(q, st, 480);
        double right = 0;
        for (int i = 0; i < kRate; ++i) right = std::max(right, double(std::fabs(st[size_t(i) * 2 + 1])));
        check(right < 1e-3, "a silent right channel stays silent beside a voice on the left");
    }
    {
        // What a broken driver might hand over never reaches a recording as anything but a number.
        PushNoiseSuppressor p;
        p.configure(true, 0.3f);
        std::vector<float> s(size_t(4800) * 2, 0.1f);
        s[100] = std::nanf("");
        s[201] = INFINITY;
        s[3000] = 50.0f;
        run(p, s, 480);
        bool finite = true;
        for (float v : s) finite = finite && std::isfinite(v) && std::fabs(v) <= 2.0f;
        check(finite, "a damaged packet comes out as finite samples");
        check(p.available(), "the network was set up");
    }
    std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
