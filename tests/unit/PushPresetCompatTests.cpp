// PushFPS: what a user saved with 4.7.1 is what this version reads.
//
// tests/data/presets-4.7.1 holds a preset library, five chain sessions and an older preset store exactly as
// PushFPS 4.7.1's own code wrote them (PushFlow as the method, PushFPS's NIS as the upscaler, the original
// 60 -> 30 mode, a HUD region, node mode, the automatic multiplier of 4.2 to 4.7), and expected.txt holds what
// 4.7.1 read back from them at its next start. The files are
// copied to a scratch folder, read with this version's code, and every line has to be the same.
//
// Why it exists: the engine release PushFPS 4.8 is built on gave some of these values file versions of their
// own, and its reader refused them in older files. A library with a "60 -> 30 original" preset saved by
// PushFPS 4.5 to 4.7 would not have loaded at all.
#include "veyra/engine/EffectChain.h"
#include "veyra/engine/PresetLibrary.h"
#include "veyra/engine/PresetStore.h"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace veyra::engine;

namespace {
std::vector<std::string> lines;
void add(const char* text) { lines.emplace_back(text); }
std::string narrow(const std::wstring& text) {
    std::string out;
    for (const wchar_t c : text) out += c < 128 ? char(c) : '?';
    return out;
}
void settingsLine(const EnhancementSettings& s) {
    char text[512];
    std::snprintf(text, sizeof text,
        "  as-settings fg=%d mult=%u vfgQ=%u sr=%d srQ=%u srTarget=%d nr=%d layers=%u hudLock=%d adaptive=%d pacing=%d content=%d flow=%d excl=%d r0=%.3f,%.3f,%.3f,%.3f exposure=%.3f",
        int(s.frameGenerationBackend), s.multiplier, s.vfgQuality, int(s.sr), s.videoSrQuality, int(s.srTarget), int(s.nr), s.nrLayerCount,
        int(s.hudLock), int(s.fgAdaptive), int(s.pacingRepair), int(s.content), int(s.flow), int(s.exclusion.enabled),
        s.exclusion.regions[0].left, s.exclusion.regions[0].top, s.exclusion.regions[0].right, s.exclusion.regions[0].bottom, s.color.exposure);
    add(text);
}
// The settings each of the four fixtures was saved from: the same function 4.7.1's writer used.
EnhancementSettings user(int variant) {
    EnhancementSettings s;
    s.multiplier = 3; s.fgAdaptive = true; s.hudLock = true; s.color.exposure = 0.25f;
    if (variant == 0) { s.frameGenerationBackend = FrameGenerationBackend::PushFlow; s.vfgQuality = 2; s.sr = true; s.videoSrQuality = 6; s.content = ContentRate::Capture60To30Original; }
    if (variant == 1) { s.frameGenerationBackend = FrameGenerationBackend::Vfg; s.vfgQuality = 2; s.multiplier = 2; s.content = ContentRate::Capture60To30; s.pacingRepair = true;
        s.exclusion.enabled = true; s.exclusion.regions[0].left = .1f; s.exclusion.regions[0].top = .2f; s.exclusion.regions[0].right = .6f; s.exclusion.regions[0].bottom = .8f; }
    if (variant == 2) { s.frameGenerationBackend = FrameGenerationBackend::Fsr; s.multiplier = 2; s.sr = true; s.videoSrQuality = 5; s.content = ContentRate::Auto; }
    if (variant == 3) { s.frameGenerationBackend = FrameGenerationBackend::AmdFrc; s.multiplier = 2; s.content = ContentRate::Capture60To30Original; }
    // Saved with 4.7.1's automatic multiplier on: a file version of its own (library 22, session 17). The switch is gone.
    if (variant == 4) { s.frameGenerationBackend = FrameGenerationBackend::Dlss; s.multiplier = 2; s.content = ContentRate::Auto; s.sr = true; s.videoSrQuality = 2; }
    return s;
}
bool readAll(const std::filesystem::path& dir) {
    char text[512];
    {
        PresetLibrary library(dir / "presets.v1"); library.setIncludeBuiltins(false);
        if (!library.load()) { std::printf("FAIL the 4.7.1 preset library does not load: %s\n", narrow(library.error()).c_str()); return false; }
        std::snprintf(text, sizeof text, "library entries=%zu", library.entries().size()); add(text);
        for (const auto& e : library.entries()) {
            EnhancementSettings s; fromChain(e.chain, s);
            if (e.globals) e.globals->apply(s);
            if (e.flow) e.flow->apply(s);
            s.color = e.color;
            std::snprintf(text, sizeof text, "entry name=%s kind=%d contents=%u fgBackend=%d fgMult=%u fgQ=%u hasFlow=%d hasGlobals=%d", narrow(e.name).c_str(),
                int(e.kind), e.contents, int(e.fg.backend), e.fg.multiplier, e.fg.vfgQuality, int(e.flow.has_value()), int(e.globals.has_value()));
            add(text); settingsLine(s);
        }
    }
    for (int v = 0; v < 5; ++v) {
        ChainSession restored = ChainSession::initial({});
        ChainSessionStore reader(dir / ("session" + std::to_string(v) + ".v1"));
        if (!reader.load(restored)) { std::printf("FAIL the 4.7.1 session %d does not load: %s\n", v, narrow(reader.error()).c_str()); return false; }
        EnhancementSettings out = user(v);
        out.frameGenerationBackend = FrameGenerationBackend::Dlss; out.multiplier = 1; out.sr = false; out.videoSrQuality = 2; out.hudLock = false; out.fgAdaptive = false;
        restored.configurations[size_t(restored.active)].apply(out);
        std::snprintf(text, sizeof text, "session %d active=%d valid=%d", v, int(restored.active), int(restored.valid())); add(text);
        settingsLine(out);
    }
    {
        PresetStore store(dir / "presets-old.v1");
        if (!store.load()) { std::printf("FAIL the 4.7.1 preset store does not load\n"); return false; }
        std::snprintf(text, sizeof text, "store entries=%zu", store.entries().size()); add(text);
        for (const auto& p : store.entries()) { std::snprintf(text, sizeof text, "old name=%s", narrow(p.name).c_str()); add(text); settingsLine(p.settings); }
    }
    return true;
}
} // namespace

int main() {
    const std::filesystem::path data = PUSHFPS_PRESET_FIXTURE;
    std::error_code ec;
    const auto scratch = std::filesystem::temp_directory_path() /
        ("pushfps-preset-compat-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(scratch, ec);
    int copied = 0;
    for (const auto& entry : std::filesystem::directory_iterator(data, ec)) {
        if (entry.path().filename() == "expected.txt") continue;
        std::filesystem::copy_file(entry.path(), scratch / entry.path().filename(), std::filesystem::copy_options::overwrite_existing, ec);
        if (!ec) ++copied;
    }
    int failures = 0;
    const auto check = [&](bool ok, const char* what) { std::printf("%s %s\n", ok ? "PASS" : "FAIL", what); if (!ok) ++failures; };
    check(copied == 9, "the nine files 4.7.1 wrote are there");
    // 4.7.1 saved a library with the automatic multiplier into "...output-controls.auto-fg" and read
    // "...output-controls" at its next start. The file written last is the one the user saw last.
    const auto controls = scratch / "presets.v1.flow.output-controls", sidecar = scratch / "presets.v1.flow.output-controls.auto-fg";
    const auto now = std::filesystem::file_time_type::clock::now();
    std::filesystem::last_write_time(sidecar, now - std::chrono::hours(2), ec);
    std::filesystem::last_write_time(controls, now - std::chrono::hours(1), ec);
    const bool read = readAll(scratch);
    check(read, "library, sessions and the older store load");
    std::vector<std::string> expected;
    { std::ifstream file(data / "expected.txt", std::ios::binary); std::string line;
      while (std::getline(file, line)) { if (!line.empty() && line.back() == '\r') line.pop_back(); expected.push_back(line); } }
    check(expected.size() == 30, "what 4.7.1 read back is on record");
    check(lines.size() == expected.size(), "as many presets and sessions as 4.7.1 saved");
    for (size_t i = 0; i < expected.size() && i < lines.size(); ++i)
        if (lines[i] != expected[i]) {
            ++failures;
            std::printf("FAIL line %zu differs\n  4.7.1: %s\n  now:   %s\n", i + 1, expected[i].c_str(), lines[i].c_str());
        }
    // The method ids PushFPS's files carry keep their meaning, whatever the engine release numbers its own.
    check(int(FrameGenerationBackend::PushFlow) == 7 && int(FrameGenerationBackend::AmdFrc) == 6 && kVideoSrPushNis == 6 &&
          int(ContentRate::Capture60To30Original) == 6, "PushFlow is 7, PushFPS's NIS is 6, 60 -> 30 original is 6");
    // The other way round (the sidecar written last) the library with the fifth preset is the newer one.
    {
        std::filesystem::last_write_time(sidecar, now, ec);
        PresetLibrary library(scratch / "presets.v1"); library.setIncludeBuiltins(false);
        check(library.load() && library.entries().size() == 5 && library.entries().back().name == L"preset 4" &&
              library.entries().back().fg.multiplier == 2, "the library file written last is the one read");
        std::filesystem::last_write_time(sidecar, now - std::chrono::hours(2), ec);
    }
    // And a second start reads what this version saved from them.
    {
        ChainSession session = ChainSession::initial(user(0));
        ChainSessionStore writer(scratch / "session0.v1");
        ChainSession loaded = ChainSession::initial({});
        check(writer.load(loaded) && writer.save(session), "a session read from a 4.7.1 file is saved again");
        ChainSessionStore reader(scratch / "session0.v1");
        ChainSession again = ChainSession::initial({});
        check(reader.load(again) && again == session, "and read back the same");
        PresetLibrary library(scratch / "presets.v1"); library.setIncludeBuiltins(false);
        PresetEntry entry; entry.name = L"saved by this version"; const auto s = user(3); entry.chain = toChain(s);
        entry.fg.backend = s.frameGenerationBackend; entry.fg.multiplier = s.multiplier; entry.fg.vfgQuality = s.vfgQuality;
        entry.globals = ChainGlobalSettings::capture(s); entry.flow = PresetFlowSettings::capture(s); entry.contents = kPresetAllContent;
        check(library.load() && library.put(entry), "a preset is added to the 4.7.1 library");
        PresetLibrary reopened(scratch / "presets.v1"); reopened.setIncludeBuiltins(false);
        check(reopened.load() && reopened.entries().size() == 5, "and the library holds the four old presets and the new one");
    }
    std::filesystem::remove_all(scratch, ec);
    std::printf(failures ? "preset compatibility: %d FAILURES\n" : "preset compatibility: all checks passed\n", failures);
    return failures ? 1 : 0;
}
