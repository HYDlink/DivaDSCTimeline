# DivaDSCTimeline

English · [简体中文](README.md)

A [DivaModLoader](https://github.com/blueskythlikesclouds/DivaModLoader) plugin for *Hatsune Miku: Project DIVA Mega Mix+* (PC Steam 1.03): displays a real-time multi-track DSC script timeline (stages, camera cuts, character motions, expressions, effects, and more) docked at the top or bottom during PV playback.

![DivaDSCTimeline real-time multi-track timeline and command details screenshot](docs/images/timeline-preview.jpg)

## Installation

1. Install [DivaModLoader](https://github.com/blueskythlikesclouds/DivaModLoader).
2. Download the latest `DivaDSCTimeline-v*.zip` from [Releases](https://github.com/HYDlink/DivaDSCTimeline/releases/latest).
3. Extract the `DivaDSCTimeline` folder into your game's `mods/` directory (confirming `mods/DivaDSCTimeline/DivaDSCTimeline.dll` exists).
4. Enable `DivaDSCTimeline` in your mod manager (or `config.toml`).

## Usage & Controls

When entering any PV, the timeline automatically appears at the bottom synced live to playback. It is strictly read-only and never modifies saves or scores.

| Key (Default) | Action |
| --- | --- |
| `Ctrl + T` | Cycle timeline height: Compact → Expanded → Hidden |
| `Ctrl + PageUp` / `PageDown` | Zoom timeline scale in / out |
| `Ctrl + Shift + T` | Toggle dock position: Bottom / Top |
| `Ctrl + Shift + P` | Toggle playhead mode: Page / Scroll |
| `Ctrl + Shift + G` | Show / hide the gameplay track in Expanded mode |

### Inspecting while paused
- Mouse input is never intercepted during playback. **While paused**, click any event block to inspect opcode details and parameters, scroll the mouse wheel to zoom (`Shift + Wheel` to scroll), or drag to pan.
- When paired with [DivaPVSeek](https://github.com/HYDlink/DivaPVSeek), you can also seek directly from the timeline.

## Configuration (`settings.ini`)

Edit `mods/DivaDSCTimeline/settings.ini` to customize default hotkeys, initial view mode, dock position, language (`auto` follows the game language automatically, or set `en` / `ja` / `zh-CN`), and theme (`pearl` / `classic`). Visibility mode, dock position, zoom level, playhead mode, and gameplay track state persist automatically across restarts.

## Feedback & License

If you encounter issues, please attach `mods/DivaDSCTimeline/DivaDSCTimeline.log`.

Licensed under **GNU AGPL-3.0** (see [LICENSE](LICENSE) and [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)).
