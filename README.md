# 轻录屏 LiteSnapRec

<p align="center">
  <strong>极简 · 超低内存 (~0.68 MB) · 原生 Win32 + Media Foundation 硬件加速区域录屏工具</strong>
</p>

<p align="center">
  <a href="../../releases/latest"><img src="https://img.shields.io/github/v/release/oopvo/LiteSnapRec?style=flat-square&color=ef4444&label=下载最新版" alt="Release"></a>
  <a href="./docs/LiteSnapRec-Promo.mp4"><img src="https://img.shields.io/badge/宣传视频-1080p%20有声完整版-38bdf8?style=flat-square" alt="Promo Video"></a>
  <img src="https://img.shields.io/badge/Platform-Windows%2010%20%2F%2011%20(x64)-0ea5e9?style=flat-square" alt="Platform">
  <img src="https://img.shields.io/badge/Memory-~0.68%20MB%20RAM-10b981?style=flat-square" alt="RAM">
  <img src="https://img.shields.io/badge/License-MIT-64748b?style=flat-square" alt="License">
</p>

<p align="center">
  <a href="./docs/LiteSnapRec-Promo.mp4">
    <img src="./docs/promo-preview.gif" width="820" alt="轻录屏 LiteSnapRec 宣传片预览（点击观看 1080p 有声完整版）">
  </a>
  <br>
  <sub>🎬 <strong><a href="./docs/LiteSnapRec-Promo.mp4">点击在线播放 1080p 有声宣传片</a></strong> &nbsp;|&nbsp; <a href="../../releases/download/v2.0.0/LiteSnapRec-Promo.mp4">直接下载 MP4 原片</a></sub>
</p>

---

**轻录屏 (LiteSnapRec)** 是一款专为 Windows 10 / 11 打造的超轻量级桌面区域录屏软件。完全基于原生 C++17、Win32 API、GDI+、WASAPI 与 Windows Media Foundation H.264/AAC 硬件编码构建——**不依赖 Electron、不捆绑数十 MB 的 FFmpeg、零后台常驻服务**，单文件仅约 `1 MB`，待机物理内存占用低至 **`0.68 MB ~ 2 MB`**。

## 核心亮点

- **极低系统占用**：纯 C++ 原生编译，待机工作集内存仅约 `0.68 MB`，录制时直接调用显卡硬件 H.264 编码器，老旧轻薄本也毫无卡顿。
- **智能选区（窗口吸附 + 4x 像素放大镜）**：
  - 鼠标悬停自动识别桌面窗口并高亮吸附，**单击即可精准锁定单个窗口**；
  - 按住左键拖动即可自由框选任意区域，自带 **4 倍像素级放大镜与实时坐标尺寸提示**；
  - 按 `空格键` 或 `F` 一键切换当前显示器全屏录制。
- **纯净防遮挡录制**：选定区域外围显示点击穿透的状态边框，且悬浮控制条与边框均启用系统级 `WDA_EXCLUDEFROMCAPTURE` 防捕获隔离，**即使悬浮条移入录制区内也绝不会被录进视频**。
- **系统内录 & 麦克风支持**：原生 WASAPI Loopback 音频采集 + AAC 160kbps 编码，一键切换 `音:系统` / `音:麦克` / `音:静音`。
- **微信 / QQ 一键粘贴发送**：录制结束自动将生成的标准 `.mp4` 视频写入系统剪贴板，切到微信、QQ、飞书或文件夹直接按 **`Ctrl + V`** 即可发送。
- **动态鼠标点击波纹**：支持开关鼠标光标录制，左键（暖金）与右键（青蓝）点击自带柔和抗锯齿扩散波纹，非常适合制作演示教程。
- **托盘隐藏模式**：支持右键开启「录制时自动隐藏悬浮条到托盘」，按 `F9` 或单击托盘图标即可结束保存。

## 下载与安装

前往 [**Releases 页面**](../../releases/latest) 下载：

1. **图形化安装包 (`LiteSnapRec-v2.0.0-Setup.exe`)**：一键安装并自动创建桌面与开始菜单快捷方式，支持在 Windows「已安装的应用」中随时干净卸载。
2. **绿色免安装单文件版 (`LiteSnapRec-v2.0.0-Portable.zip` / `轻录屏.exe`)**：解压即用，单文件零依赖，适合放在桌面或 U 盘随身携带。

## 快捷键一览

| 快捷键 | 功能 |
| :--- | :--- |
| **`F8`** | 框选 / 重新选择录屏区域 |
| **`F9`** | 开始录制 / 结束并保存 `.mp4` |
| **`F10`** | 暂停 / 继续当前录制 |
| **选区中 `单击`** | 直接选中鼠标指向的高亮窗口 |
| **选区中 `空格` / `F`** | 快速选中当前整个屏幕 |
| **悬浮条 `右键`** | 打开高级菜单（复制视频、更改目录、超清码率、自动隐藏悬浮条等） |

## 从源码编译

环境要求：Windows 10/11 + MinGW-w64 (`g++` C++17, `windres`)。

```bat
:: 编译主程序与安装包
build.bat
```

## 开源协议

本项目基于 [MIT License](./LICENSE) 开源（宣传视频音频授权说明见 [docs/VIDEO-CREDITS.md](./docs/VIDEO-CREDITS.md)）。
