# LiteSnapRec (轻录屏)

<p align="center">
  <strong>English</strong> &nbsp;|&nbsp; <a href="./README_CN.md">简体中文</a>
</p>

<p align="center">
  <strong>Ultra-Lightweight (~0.68 MB RAM) · Native Win32 + Media Foundation Hardware-Accelerated Region Screen Recorder</strong>
</p>

<p align="center">
  <a href="../../releases/latest"><img src="https://img.shields.io/github/v/release/oopvo/LiteSnapRec?style=flat-square&color=ef4444&label=Download%20Latest" alt="Release"></a>
  <img src="https://img.shields.io/badge/Platform-Windows%2010%20%2F%2011%20(x64)-0ea5e9?style=flat-square" alt="Platform">
  <img src="https://img.shields.io/badge/Memory-~0.68%20MB%20RAM-10b981?style=flat-square" alt="RAM">
  <img src="https://img.shields.io/badge/Binary-~1.05%20MB%20Zero--Dep-38bdf8?style=flat-square" alt="Binary">
  <img src="https://img.shields.io/badge/License-MIT-64748b?style=flat-square" alt="License">
</p>

<p align="center">
  <img src="./docs/promo-preview.gif" width="820" alt="LiteSnapRec Product Demo">
</p>

---

**LiteSnapRec** is an ultra-minimal, near-zero-footprint region screen recorder built natively for **Windows 10 & Windows 11**. Written in pure **C++17** using **Win32 API, GDI+, WASAPI, and Windows Media Foundation (H.264 / AAC)** — **no Electron, no Chromium, no bundled 100 MB FFmpeg, and no background services**. It ships as a single `~1.05 MB` executable and idles at just **`~0.68 MB` working-set RAM**.

> **Global Language Support:** Automatically adapts to your Windows UI language (**English** globally, **简体中文** on Chinese systems), and lets you switch between English & Chinese anytime via right-click menu.

## Key Features

- **Featherlight Native Footprint**: Single `~1 MB` standalone `.exe`, idling at `~0.68 MB – 2 MB` RAM with GPU-accelerated H.264 High Profile MP4 encoding.
- **Smart Region Selection (Window Auto-Snap + 4× Pixel Loupe)**:
  - Hover over any desktop window to highlight and **single-click to lock onto that window** instantly;
  - Drag freely for custom regions with a real-time **4× pixel crosshair magnifier** and `X/Y` + `W×H` readout;
  - Press `Space` or `F` during selection to capture the entire current monitor.
- **Zero-Occlusion Clean Recording**: Click-through outer indicator border + system-level `WDA_EXCLUDEFROMCAPTURE` protection ensures **neither the floating toolbar nor the selection frame ever appears inside your recorded video**, even if dragged directly over the capture area.
- **WASAPI System Loopback & Microphone Audio**: Record crisp internal system audio (`48 kHz` stereo AAC `160 kbps`) or microphone input with 1-click toggle (`Aud:Sys` / `Aud:Mic` / `Aud:Off`), no virtual audio cable required.
- **Instant Clipboard Copy (`Ctrl + V` Anywhere)**: Automatically places the finished `.mp4` file onto your Windows clipboard so you can immediately press **`Ctrl + V`** into Slack, Discord, Teams, Telegram, WeChat, or File Explorer.
- **Smooth Mouse Click Ripples**: Optional cursor capture with anti-aliased expanding click rings (warm gold for left-click, cyan for right-click) — ideal for product demos and tutorials.
- **System Tray Stealth Mode**: Right-click the toolbar or tray icon to enable *"Auto-Hide Toolbar to Tray While Recording"*, high-bitrate crisp text mode, or custom output folders.

## Download & Installation

Grab the latest release from the [**Releases Page**](../../releases/latest):

1. **GUI Installer (`LiteSnapRec-v2.0.0-Setup.exe`)** *(Recommended)*: One-click setup with optional Desktop & Start Menu shortcuts and clean Windows *Installed Apps* uninstallation.
2. **Portable Edition (`LiteSnapRec-v2.0.0-Portable.zip` / `LiteSnapRec.exe`)**: Zero-dependency single binary — unzip and run anywhere, even from a USB drive.

## Keyboard Shortcuts

| Shortcut | Action |
| :--- | :--- |
| **`F8`** | Select / Reselect screen capture region |
| **`F9`** | Start recording / Stop & save `.mp4` |
| **`F10`** | Pause / Resume active recording |
| **`Single-Click` (in selector)** | Snap directly to the highlighted window under cursor |
| **`Space` / `F` (in selector)** | Capture full current monitor |
| **`Right-Click` (on toolbar / tray)** | Context menu (Copy latest MP4, Change folder, High-bitrate mode, Auto-hide, Language switch) |

## Build from Source

Requirements: Windows 10/11 + MinGW-w64 (`g++` with C++17, `windres`).

```bat
:: Build both main executable and GUI Setup installer
build.bat
```

## License

Released under the [MIT License](./LICENSE) (promo video audio credits in [docs/VIDEO-CREDITS.md](./docs/VIDEO-CREDITS.md)).
