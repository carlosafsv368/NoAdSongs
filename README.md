# NoAdSongs

A lightweight C++20 desktop music player built with **Qt6** and **FFmpeg**, designed for fast local library indexing, low memory overhead, and an ad-free listening experience with a true shuffle system and future mobile plans.

## Motivation

Built out of frustration with ads and a desire for full control over local music playback—including a shuffle system that actually feels random rather than repeating or skewing tracks—with plans to expand to mobile in the future.

## Quick Start (Windows)

1. Download or clone the repository and open the `NoAdSongs_dist` folder.
2. Run `NoAdSongs.exe` directly—no compiler or build setup required.

## Features

- **Ad-Free Local Playback:** Plays your own local audio files with zero ads or interruptions.
- **True Shuffle System:** Built to provide a proper shuffle experience across your library.
- **Fast Local Library Indexing:** Scans and caches metadata from local audio collections with low RAM usage.
- **Media Decoding & Playback:** Uses **FFmpeg** (`libavformat`, `libavcodec`, `libavutil`, `libswscale`) and **Qt6 Multimedia** for audio playback and embedded cover art extraction.
- **Playlists & Library State:** Manages playlists and persists library and playback state locally.
- **Listening Stats:** Tracks listening activity in a dedicated stats view.
- **Custom Windows Build Script:** Includes `build.ps1` to run Qt `moc`, compile Windows resources (`windres`), build `NoAdSongs.exe`, and package `NoAdSongs_dist`.

## Tech Stack

- **Language:** C++20
- **UI & Multimedia:** Qt6 (`Qt6Widgets`, `Qt6Gui`, `Qt6Core`, `Qt6Multimedia`)
- **Audio / Media Processing:** FFmpeg (`libavformat`, `libavcodec`, `libavutil`, `libswscale`)
- **Toolchain (Windows):** MSYS2 (`UCRT64`), `g++`, `windres`, `pkg-config`, PowerShell

## Project Structure

- `view/` — Main UI, delegates, stats tab, and application entry point (`main.cpp`)
- `controller/` — Playback control, library loading, and application coordination
- `model/` — Song representation, metadata caching/extraction, cover extraction, playlists, state persistence, and listening stats
- `icon/` — Application icons (`icon.ico`, `icon.png`)
- `NoAdSongs_dist/` — Ready-to-run Windows distribution folder with `NoAdSongs.exe` and required runtime files
- `build.ps1` — Automated build and packaging script for Windows

## Building from Source on Windows (MSYS2 UCRT64)

1. Ensure MSYS2 `UCRT64` is installed at `C:\msys64\ucrt64` with Qt6 and FFmpeg packages installed.
2. Open PowerShell in the project root and run:

.\build.ps1

The script generates MOC files, compiles `app.rc`, builds `NoAdSongs.exe`, copies release assets into `NoAdSongs_dist/`, and launches the application.

## Roadmap

- Refine desktop playback, shuffle behavior, and library management
- Plan and build a mobile version in a future stage
