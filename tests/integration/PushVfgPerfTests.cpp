// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DosukaSOL and the PushFPS contributors. Part of PushFPS, a modified version of Veyra.
//
// The VFG performance edition, run for real before a release (4.8).
//
// The edition is the engine's DirectML path for NVIDIA VFG's model (pipeline/VfgAmdDmlBackend.h, written by
// Veyra). PushFPS runs it on the ONNX Runtime 1.20.1 and DirectML 1.15.4 it already ships for PushFlow, where
// the engine release ships a newer ONNX Runtime of its own for it. Nothing but a run says whether that pair
// carries the model, so this program does the whole thing in an installed PushFPS: it is copied beside
// PushFPS.exe (the build's install test does that), finds the runtime and NVIDIA's own VFG file where the
// program finds them, builds the model, and makes the two in-between frames of a 3X pair, for VFG's High and
// Medium. A build machine has Windows' software renderer only, so the backend is allowed to start on it for
// this test alone (allowSoftwareRendererForTests).
//
// What is checked everywhere: the pair found is PushFlow's own and the only ONNX Runtime in the process; the
// model starts on it and makes the two frames of a 3X pair. On a real NVIDIA card also the pictures: a box that
// moves 36 pixels between two pictures stands a third and two thirds of the way in the two made frames (each
// within 6 pixels), and the made frames are pictures (not black, not a copy of either input).
// On the software renderer the pictures are only printed, never counted: test builds 6 and 7 of 4.8 (7 and 8
// December 2026) ran this with PushFlow's ONNX Runtime 1.20.1 and once more with the ONNX Runtime 1.24.4 and
// DirectML of Veyra 2.2.5's own package (runtime\vfg-dml) in its place, and both gave a black picture at High
// and a black or misplaced one at Medium, differently from run to run: the software renderer does not run this
// model, whichever runtime. So this says nothing about the pictures on a real card, nor about speed.
#include "veyra/pipeline/VfgAmdDmlBackend.h"
#include "veyra/pipeline/GpuPassUtils.h"
#include "veyra/gfx/CommandSlotRing.h"
#include "veyra/gfx/D3D12DeviceContext.h"
#include "veyra/Log.h"
#include "veyra/RuntimePaths.h"

#include <windows.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwctype>
#include <filesystem>
#include <vector>

using namespace veyra;

namespace {
unsigned checks = 0, failures = 0;
void check(bool ok, const char* what) {
    ++checks;
    if (!ok) ++failures;
    std::printf("%s %s\n", ok ? "PASS" : "FAIL", what);
    std::fflush(stdout);
}
// A check of the picture itself: counted on a real card, only printed on the software renderer (see above).
bool countPictures = true;
void checkPicture(bool ok, const char* what) {
    if (countPictures) { check(ok, what); return; }
    std::printf("%s %s (software renderer: printed, not counted)\n", ok ? "SEEN" : "NOT SEEN", what);
    std::fflush(stdout);
}
void transition(ID3D12GraphicsCommandList* l, ID3D12Resource* r, D3D12_RESOURCE_STATES a, D3D12_RESOURCE_STATES b) {
    D3D12_RESOURCE_BARRIER x{};
    x.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    x.Transition = {r, D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES, a, b};
    l->ResourceBarrier(1, &x);
}
Microsoft::WRL::ComPtr<ID3D12Resource> makeReadback(ID3D12Device* device, uint64_t bytes) {
    D3D12_HEAP_PROPERTIES heap{D3D12_HEAP_TYPE_READBACK};
    D3D12_RESOURCE_DESC desc{};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    desc.Width = bytes; desc.Height = 1; desc.DepthOrArraySize = 1; desc.MipLevels = 1;
    desc.SampleDesc.Count = 1; desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    Microsoft::WRL::ComPtr<ID3D12Resource> buffer;
    if (FAILED(device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&buffer)))) return {};
    return buffer;
}
// Where the red box stands: the mean x of the pixels much redder than the background, weighted by how red.
double boxCentre(const uint8_t* data, unsigned w, unsigned h, UINT pitch) {
    double sum = 0, weighted = 0;
    for (unsigned y = 0; y < h; ++y)
        for (unsigned x = 0; x < w; ++x) {
            const double r = double(data[size_t(y) * pitch + size_t(x) * 4u]);
            if (r > 80.0) { sum += r - 16.0; weighted += (r - 16.0) * double(x); }
        }
    return sum > 0 ? weighted / sum : -1.0;
}
double meanDifference(const uint8_t* a, const uint8_t* b, unsigned w, unsigned h, UINT pitch) {
    double sum = 0;
    for (unsigned y = 0; y < h; ++y)
        for (unsigned x = 0; x < w; ++x)
            for (unsigned c = 0; c < 3; ++c)
                sum += std::abs(double(a[size_t(y) * pitch + size_t(x) * 4u + c]) - double(b[size_t(y) * pitch + size_t(x) * 4u + c]));
    return sum / double(size_t(w) * h * 3u);
}
double meanLevel(const uint8_t* a, unsigned w, unsigned h, UINT pitch) {
    double sum = 0;
    for (unsigned y = 0; y < h; ++y)
        for (unsigned x = 0; x < w; ++x)
            for (unsigned c = 0; c < 3; ++c) sum += double(a[size_t(y) * pitch + size_t(x) * 4u + c]);
    return sum / double(size_t(w) * h * 3u);
}
std::wstring lower(std::wstring text) { for (auto& c : text) c = wchar_t(towlower(c)); return text; }
} // namespace

int wmain(int argc, wchar_t** argv) {
    namespace fs = std::filesystem;
    using Backend = pipeline::VfgAmdDmlBackend;
    const std::wstring runtimeRoot = runtime::localRuntimeDirectory().wstring();
    std::printf("INFO runtime folder: %s\n", runtime::pathUtf8(runtime::localRuntimeDirectory()).c_str());

    // 1. What the edition needs is where an installed PushFPS has it.
    check(Backend::compiledIn(), "the performance edition is built into this program");
    const auto ort = Backend::findOrtDll(), dml = Backend::findDirectMlDll(), model = Backend::findModelDll(runtimeRoot);
    const auto pushflow = (runtime::localRuntimeDirectory() / L"pushflow").lexically_normal();
    check(!ort.empty() && !dml.empty(), "ONNX Runtime and DirectML are found");
    check(!ort.empty() && lower(ort.parent_path().wstring()) == lower(pushflow.wstring()) && lower(dml.parent_path().wstring()) == lower(pushflow.wstring()),
          "both are the files PushFPS ships for PushFlow, from the one folder");
    check(!model.empty(), "NVIDIA's VFG file is found where the original VFG path loads it");
    check(Backend::shadersAvailable() && Backend::mediumShadersAvailable(), "the edition's shaders are installed");
    check(Backend::runtimeAvailable(runtimeRoot) && Backend::mediumRuntimeAvailable(runtimeRoot), "High and Medium both report as available");
    if (failures) { std::printf("VFG performance edition: %u FAILURES (nothing was run)\n", failures); return 1; }

    // 2. A device. A build machine has the software renderer; the backend takes it for this test alone.
    gfx::D3D12DeviceContext context;
    Status status = Status::Ok;
    gfx::DeviceContextDesc deviceDesc{};
    deviceDesc.commandSlotCount = 6;
    if (!context.initialize(deviceDesc, status)) { std::printf("FAIL no Direct3D 12 device\n"); return 1; }
    std::printf("INFO adapter vendor=%s\n", context.adapter().vendorIdHex.c_str());
    const bool software = context.adapter().vendorId == 0x1414u;
    if (software) { Backend::allowSoftwareRendererForTests(true); countPictures = false; }
    else if (context.adapter().vendorId != 0x10DEu) { std::printf("SKIP this card is neither NVIDIA's nor the software renderer: the edition is not offered here\n"); return 0; }
    gfx::CommandSlotRing ring;
    if (!ring.initialize(context.device(), context.directQueue(), context.fence(), context.fenceEvent(), 6, status)) { std::printf("FAIL command ring\n"); return 1; }

    // 3. Two pictures: a textured red box over a textured background, 36 pixels further right in the
    // second. Size and flow size can be given (w h flow); 384 x 216 at 540 unless given.
    const unsigned w = argc > 2 ? unsigned(_wtoi(argv[1])) : 384u, h = argc > 2 ? unsigned(_wtoi(argv[2])) : 216u;
    const unsigned flowRes = argc > 3 ? unsigned(_wtoi(argv[3])) : 540u, multiplier = 3, made = multiplier - 1;
    std::printf("INFO pictures %ux%u, flow %up\n", w, h, flowRes);
    const DXGI_FORMAT format = DXGI_FORMAT_R8G8B8A8_UNORM;
    std::array<Microsoft::WRL::ComPtr<ID3D12Resource>, 2> inputs;
    for (auto& texture : inputs) texture = pipeline::makeTexture(context.device(), w, h, format, false);
    std::vector<Microsoft::WRL::ComPtr<ID3D12Resource>> outputs(made);
    for (auto& texture : outputs) texture = pipeline::makeTexture(context.device(), w, h, format, true);
    if (!inputs[0] || !inputs[1] || !outputs[0] || !outputs[1]) { std::printf("FAIL textures\n"); return 1; }
    const auto textureDesc = inputs[0]->GetDesc();
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint{};
    UINT rows = 0; uint64_t rowBytes = 0, total = 0;
    context.device()->GetCopyableFootprints(&textureDesc, 0, 1, 0, &footprint, &rows, &rowBytes, &total);
    const UINT pitch = footprint.Footprint.RowPitch;
    const uint64_t bytes = uint64_t(pitch) * h;
    auto upload = pipeline::makeUploadBuffer(context.device(), bytes * 2u);
    auto readback = makeReadback(context.device(), bytes * made);
    if (!upload || !readback) { std::printf("FAIL buffers\n"); return 1; }
    uint8_t* source = nullptr;
    if (FAILED(upload->Map(0, nullptr, reinterpret_cast<void**>(&source))) || !source) { std::printf("FAIL upload map\n"); return 1; }
    std::array<double, 2> centre{};
    for (unsigned p = 0; p < 2; ++p) {
        const unsigned left = w / 3 + p * 36u;
        for (unsigned y = 0; y < h; ++y)
            for (unsigned x = 0; x < w; ++x) {
                const bool box = x >= left && x < left + w / 8 && y >= h / 3 && y < 2 * h / 3;
                // Texture that moves with what it belongs to: the box's own, the background's own.
                const unsigned tx = box ? x - left : x;
                const unsigned grain = ((tx * 73856093u) ^ (y * 19349663u) ^ (box ? 0x5bd1e995u : 0u)) % 24u;
                uint8_t* px = source + p * bytes + size_t(y) * pitch + size_t(x) * 4u;
                px[0] = uint8_t(box ? 220u + grain / 2u : 16u + grain / 3u);
                px[1] = uint8_t(16u + x * 40u / w + grain);
                px[2] = uint8_t(24u + y * 40u / h + grain);
                px[3] = 255;
            }
        centre[p] = boxCentre(source + p * bytes, w, h, pitch);
    }
    {
        uint32_t slot = 0; auto* list = ring.acquireNext(slot, status);
        if (!list) { std::printf("FAIL command list\n"); return 1; }
        for (unsigned p = 0; p < 2; ++p) {
            transition(list, inputs[p].Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_COPY_DEST);
            D3D12_TEXTURE_COPY_LOCATION from{}; from.pResource = upload.Get(); from.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT; from.PlacedFootprint = footprint; from.PlacedFootprint.Offset = p * bytes;
            D3D12_TEXTURE_COPY_LOCATION to{}; to.pResource = inputs[p].Get(); to.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
            list->CopyTextureRegion(&to, 0, 0, 0, &from, nullptr);
            transition(list, inputs[p].Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_COMMON);
        }
        if (!ring.submitAndSignal(slot) || !ring.drainQueue()) { std::printf("FAIL upload\n"); return 1; }
    }
    std::printf("INFO the box stands at x=%.1f and x=%.1f in the two pictures\n", centre[0], centre[1]);

    // 4. VFG High (2) and Medium (1): start, one 3X pair, read the two made frames back.
    for (const unsigned quality : {2u, 1u}) {
        const char* tier = quality == 2u ? "High" : "Medium";
        char label[160];
        Backend backend;
        const auto started = std::chrono::steady_clock::now();
        const bool ok = backend.initialize(context, ring.queue(), runtimeRoot, w, h, format, multiplier, flowRes, quality);
        const double startMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
        std::snprintf(label, sizeof label, "%s: the model starts on ONNX Runtime 1.20 with DirectML", tier);
        check(ok && backend.created() && !backend.failed(), label);
        if (!ok) continue;
        std::printf("INFO %s started in %.0f ms\n", tier, startMs);
        using Mode = Backend::CaptureMode;
        bool ran = true;
        for (unsigned p = 0; p < 2 && ran; ++p) {
            uint32_t slot = 0; auto* list = ring.acquireNext(slot, status);
            if (!list) { ran = false; break; }
            transition(list, inputs[p].Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_COPY_SOURCE);
            ran = backend.capture(list, inputs[p].Get(), p, p == 0 ? Mode::ResetPair : Mode::ComparePair);
            transition(list, inputs[p].Get(), D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_COMMON);
            ran = ring.submitAndSignal(slot) && ran;
        }
        ran = ran && ring.drainQueue();
        const auto pairStarted = std::chrono::steady_clock::now();
        for (unsigned sub = 1; sub <= made && ran; ++sub) {
            ran = backend.generate(1u, sub, multiplier, false);
            if (!ran) break;
            uint32_t slot = 0; auto* list = ring.acquireNext(slot, status);
            if (!list) { ran = false; break; }
            transition(list, outputs[sub - 1].Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            ran = backend.copyOutput(list, outputs[sub - 1].Get(), 1u, false);
            transition(list, outputs[sub - 1].Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COPY_SOURCE);
            D3D12_TEXTURE_COPY_LOCATION from{}; from.pResource = outputs[sub - 1].Get(); from.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
            D3D12_TEXTURE_COPY_LOCATION to{}; to.pResource = readback.Get(); to.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT; to.PlacedFootprint = footprint; to.PlacedFootprint.Offset = uint64_t(sub - 1) * bytes;
            list->CopyTextureRegion(&to, 0, 0, 0, &from, nullptr);
            transition(list, outputs[sub - 1].Get(), D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_COMMON);
            ran = ring.submitAndSignal(slot) && ran;
        }
        ran = ran && ring.drainQueue();
        const double pairMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - pairStarted).count();
        std::snprintf(label, sizeof label, "%s: a 3X pair is made (two frames, the second from what the first worked out)", tier);
        check(ran && !backend.failed(), label);
        if (ran) {
            std::printf("INFO %s made the two frames in %.0f ms on this adapter\n", tier, pairMs);
            uint8_t* out = nullptr;
            D3D12_RANGE range{0, size_t(bytes * made)};
            if (SUCCEEDED(readback->Map(0, &range, reinterpret_cast<void**>(&out))) && out) {
                const double step = (centre[1] - centre[0]) / double(multiplier);
                for (unsigned sub = 1; sub <= made; ++sub) {
                    const uint8_t* frame = out + uint64_t(sub - 1) * bytes;
                    const double at = boxCentre(frame, w, h, pitch), wanted = centre[0] + step * sub;
                    const double level = meanLevel(frame, w, h, pitch), levelIn = meanLevel(source, w, h, pitch);
                    const double fromA = meanDifference(frame, source, w, h, pitch), fromB = meanDifference(frame, source + bytes, w, h, pitch);
                    std::printf("INFO %s frame %u of %u: box at x=%.1f (a straight path gives %.1f), mean level %.1f (inputs %.1f), differs from the pictures by %.2f and %.2f\n",
                                tier, sub, made, at, wanted, level, levelIn, fromA, fromB);
                    std::snprintf(label, sizeof label, "%s frame %u: the box stands where it should (within 6 pixels)", tier, sub);
                    checkPicture(at > 0 && std::abs(at - wanted) <= 6.0, label);
                    std::snprintf(label, sizeof label, "%s frame %u: a picture as bright as its inputs", tier, sub);
                    checkPicture(std::abs(level - levelIn) <= 6.0, label);
                    std::snprintf(label, sizeof label, "%s frame %u: neither of the two pictures copied", tier, sub);
                    checkPicture(fromA > 0.2 && fromB > 0.2, label);
                }
                D3D12_RANGE none{0, 0};
                readback->Unmap(0, &none);
            } else check(false, "read the made frames back");
        }
        backend.shutdown();
    }

    // 5. One ONNX Runtime and one DirectML in the process, and they are PushFlow's files.
    {
        wchar_t path[1024]{};
        const HMODULE loadedOrt = GetModuleHandleW(L"onnxruntime.dll"), loadedDml = GetModuleHandleW(L"DirectML.dll");
        const bool ortOk = loadedOrt && GetModuleFileNameW(loadedOrt, path, 1024) && lower(fs::path(path).lexically_normal().wstring()) == lower(ort.wstring());
        const bool dmlOk = loadedDml && GetModuleFileNameW(loadedDml, path, 1024) && lower(fs::path(path).lexically_normal().wstring()) == lower(dml.wstring());
        check(ortOk && dmlOk, "the ONNX Runtime and DirectML in the process are the files PushFlow uses");
    }
    if (failures) std::printf("VFG performance edition: %u FAILURES of %u checks\n", failures, checks);
    else std::printf("VFG performance edition: all %u checks passed\n", checks);
    return failures ? 1 : 0;
}
