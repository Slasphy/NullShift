# NullShift

A modern, dark-themed Windows desktop utility combining a multi-threaded C++17 memory scanner, dynamic memory watch/editor cards, coordinate teleporter, DirectX/DWM GPU post-processing, process suspension controls, macro engine, Lua 5.5 scripting, and network simulation — packaged into a single standalone executable.

## Features

- **Multi-Threaded Memory Scanner**
  - Parallel region scanning across CPU cores with `VirtualQueryEx` + `ReadProcessMemory`
  - **11 Scan Modes:** `Exact Value`, `Bigger than`, `Smaller than`, `Value between`, `Unknown initial value` (raw region snapshot), `Increased`, `Increased by`, `Decreased`, `Decreased by`, `Changed`, `Unchanged` + `Not` & `Hex`
  - **9 Value Types:** `1 Byte`, `2 Bytes`, `4 Bytes`, `8 Bytes`, `Float`, `Double`, `String` (ASCII/UTF-16, Case-Sensitive), `Array of bytes` (`??` wildcards), `All`
  - 3-state protection filters (`Writable`, `Executable`, `CopyOnWrite`), `MEM_PRIVATE` / `MEM_IMAGE` / `MEM_MAPPED`, `Fast Scan` (`Alignment` & `Last Digits`), `Undo Scan`, `Pause while scanning`, green static `module+offset` resolution, and live `XYZ Peek`
  - Built-in Cheat Engine `.CT` XML table importer
- **Dynamic Memory Cards**
  - Unlimited scrollable watch/editor cards with custom `Name`, `Address` (or pointer chain `0xBase|off1|off2`), `Type` (`Int32`, `Float`, `Double`), live values, single write, and value lock
- **Coordinates & Teleport**
  - Base address + multi-level pointer chain resolver, live X/Y/Z preview, axis nudge controls, and hotkey-bound saved locations
- **Vulkan / DirectX Post-FX (`Visuals FX`)**
  - Native **Vulkan Implicit Layer (`VK_LAYER_NULLSHIFT_override`)** + **Universal DirectX 9 Proxy (`d3d9.dll` x86 & x64)**: force-enables `VkPhysicalDeviceFeatures` (`fillModeNonSolid`, `wideLines`, `depthClamp`, `depthBiasClamp`, `samplerAnisotropy`, `sampleRateShading`, `logicOp`, `alphaToOne`) and overrides Wireframe (`VK_POLYGON_MODE_LINE` / `D3DFILL_WIREFRAME`), Point Mode, Cull Mode, Front Face, Line Width, Depth Test / See-Through (`D3DRS_ZENABLE`), Depth Write, Depth Bias, Rasterizer Discard, Color Write Mask (`R/G/B`), Logic Op, Sample Shading, and Alpha-to-Coverage (live real-time toggling in DirectX 9!)
  - Vulkan HDR Tone Mapping (`ACES Filmic`, `Reinhard`, `Reinhard Extended`, `Uncharted 2`), HDR Exposure, Shadow Lift, Bloom Lift, Chromatic FX, Edge Contrast, Hue/Temperature/Tint, per-channel Color Write Mask (`R/G/B`), Channel Permutation (`RGB/BGR/GRB/...`), Color Vision filters, and 9 quick presets with automatic display restore on exit
- **Macro, Trigger Bot & Key Remapper**
  - Auto-clicker, Left/Right auto-hold, pixel-change trigger bot (center or cursor-follow), and real-time key remapper
- **Lag Switch & Process Freezer**
  - WinDivert-based network latency/jitter/drop simulator with direction toggle, 8 synthesized Time-Stop/Time-Resume SFX packs with live preview, and timer overlay
  - Process Freezer (`NtSuspendProcess` / `NtResumeProcess`) & Time Dilation
- **Lua 5.5 Script Engine**
  - Built-in AvalonEdit code editor with Lua 5.5 runtime and Logitech-compatible macro API
- **Zero-File Embedded Storage & Themes**
  - Stores theme, configs, and per-game profiles cleanly in `HKCU\Software\NullShift` (no extra `.txt`/`.xml`/`.cfg` files created beside the executable)
  - Instant runtime switching between **Pure Dark** and **Midnight Blue** themes

## Download

Download the latest versioned standalone executable from the **[Releases](../../releases)** page (`NullShift-v1.3.0.exe`).

## Building from Source

### Requirements
- Windows 10/11 (x64)
- Visual Studio 2022 with **Desktop development with C++** (v143, C++17) and **.NET desktop development** (.NET Framework 4.8)
- WinDivert 2.2.2 (`windivert.h` in `include/`, `WinDivert.lib` in `libs/x64/`)

### Build Steps
1. Build `NullShift/NullShift.vcxproj` in `Release | x64` and copy `NullShift/x64/Release/NullShift.exe` to `MenuUI/Resources/nullshift_core.exe`.
2. Build `MenuUI/MenuUI.csproj` in `Release | Any CPU`.
3. Output standalone executable is generated at `MenuUI/bin/Release/NullShift.exe`.

## License

MIT License — see [LICENSE](LICENSE).
