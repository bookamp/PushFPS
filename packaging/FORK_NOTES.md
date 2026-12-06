### Fork additions (`bookamp/PushFPS`, tested on Elgato 4K Pro + RTX 4090)

- **Elgato `P010` SDR color and live HDR/SDR auto-switching (`#1`):**
  - Accepts 30-byte zero CTA-861 SDR InfoFrames with trailing driver bytes (`06 00` in `[30..31]`) on `Elgato 4K Pro` as valid `eotf=0`.
  - Keeps `fullRangeChroma=false` for non-MK.2 Elgato `P010` during SDR signals (`eotf=0`), applying `fullRangeChroma=true` only when HDR is active.
  - Polls Elgato HDR InfoFrames (`720/721` and `4K X` XU) on `P010` + **Auto** (`CaptureCardSource` + `ElgatoHdrControl`), updating `hardwareTonemap` (`722`) and rebuilding `EnhanceGraph` and `PresentSink` across `SDR <-> HDR10 / HLG` transitions (`EngineController` + `sameColor`).
  - Updates the **Input color (SDR / HDR)** hint in `CaptureSourceDialog.qml` (with all 14 `i18n/catalog.json` translations) to recommend **Auto** with `P010`.
- **WASAPI sentinel QPC guard and local MSVC build support (`15fcb528`):**
  - Rejects sentinel (`0`, `>= 0x8000000000000000`) and stale (>60s) QPC timestamps in `WasapiAudioInput` and `MicrophoneCapture` alongside upstream's capture jitter clock.
  - Adds `VEYRA_DXC_EXE` / SDK `dxc.exe` lookup (`cmake/VeyraShaders.cmake`), `/wd4706` on `hde64.c` (`CMakeLists.txt`), and array initialization replacing `std::initializer_list<Entry>` (`src/ui/bridge/Hardware.cpp`) for Visual Studio Build Tools builds.
