![CrossBlood — Dead center.](.github/header.svg)

<p align="center">
  <strong>A portable crosshair overlay for Windows x64.</strong><br>
  Pick a crosshair, tune it over your game, then close the editor. Your clicks pass through.
</p>

<h3 align="center"><a href="https://github.com/Fiudeus/CrossBlood/releases/download/v0.1.0-alpha.2/CrossBlood-0.1.0-alpha.2-win64.zip">Download for Windows x64 ↓</a></h3>

<p align="center">
  <a href="https://github.com/Fiudeus/CrossBlood/releases/tag/v0.1.0-alpha.2">v0.1.0-alpha.2 · Pre-release</a> &nbsp;·&nbsp;
  <a href="https://github.com/Fiudeus/CrossBlood/releases/download/v0.1.0-alpha.2/CrossBlood.exe">Standalone EXE · 516 KiB</a> &nbsp;·&nbsp;
  <a href="https://github.com/Fiudeus/CrossBlood/releases/download/v0.1.0-alpha.2/SHA256SUMS.txt">SHA-256</a> &nbsp;·&nbsp;
  <a href="README.ru.md">Русский</a>
</p>

<p align="center">
  <a href=".github/editor.png"><img src=".github/editor.png" width="43%" alt="Gallery with Mint selected and 15 of 224 crosshairs visible"></a>&nbsp;&nbsp;
  <a href=".github/shape.png"><img src=".github/shape.png" width="43%" alt="Polar in the shape editor, with a true-size preview and a magnified view"></a>
</p>

## Your first crosshair

1. **Run** `CrossBlood.exe` from a writable folder. Extract the ZIP first if you downloaded it. A mint dot appears on your primary display. No installer, sign-in or administrator access is required.
2. **Pick a preset.** Open **Gallery** and try **Polar**. In **Shape**, adjust the ring and gap. In **Color**, give the outline a darker shade so the center stays visible against a bright sky.
3. **Place it.** In **Position**, choose a display. Use the arrows to move one physical pixel at a time, or hold <kbd>Shift</kbd> for ten. To drag between displays, choose **Move with mouse**, drag the red frame and press <kbd>Esc</kbd> to lock.
4. **Keep your design.** Choose **Save copy**, enter a name in **Library** and press **Save copy** again. Select **Done** to send the editor to the tray.

> [!TIP]
> Press **Ctrl + Shift + F9** to bring the editor back. You can also use the tray icon or run the same EXE again. To quit, choose **Exit** in the editor or **Exit CrossBlood** in the tray.

## Make it yours

| Feature | What you can do |
| --- | --- |
| **224 presets** | Search by name, filter by shape and star favorites. A preset can combine a dot, arms, a ring and an outline. |
| **Live preview** | Compare actual size with a zoomed view on four backgrounds. Change individual colors, opacity and dimensions while the overlay is visible. |
| **Custom images** | Drop a PNG, animated GIF or simple SVG onto the editor. Adjust size and opacity in **Image**. |
| **Profiles** | Save a display, pixel offsets and a starting preset together. Switching crosshairs keeps your calibration. |
| **Mouse controls** | Follow the cursor, hide the crosshair while holding a mouse button or add up to three copies with separate offsets. |
| **Sharing** | Send a CB1 code from **Color → Copy code**. It contains the design only. Your display and key bindings stay local. |

Choose English or Russian, light or dark mode and one of four accent colors in **Settings**.

## Shortcuts

| Default | Action |
| --- | --- |
| <kbd>Ctrl</kbd> + <kbd>Shift</kbd> + <kbd>F8</kbd> | Show or hide the crosshair |
| <kbd>Ctrl</kbd> + <kbd>Shift</kbd> + <kbd>F9</kbd> | Show or hide the editor |
| <kbd>Ctrl</kbd> + <kbd>Shift</kbd> + <kbd>F10</kbd> | Next preset |
| <kbd>Ctrl</kbd> + <kbd>Shift</kbd> + <kbd>F6</kbd> | Previous preset |
| <kbd>Ctrl</kbd> + <kbd>Shift</kbd> + <kbd>F7</kbd> | Follow the active window or detach from it |

Change or disable shortcuts in **Keys**. To follow a game, focus its window first. Switching to another window hides the crosshair until you return.

## Compatibility

CrossBlood draws a separate transparent window using Win32. It targets **Windows 10 and 11 x64** in **windowed or borderless** mode. Exclusive fullscreen and other topmost windows can hide it. CrossBlood does not read game memory or inject code into games.

This unsigned alpha was tested on Windows 10 x64 build 19045 with two monitors and a desktop test window. Windows 11, physical displays with different scaling, HDR, capture software and in-game performance still need testing. Check the rules of your game, server or tournament before using an overlay.

## Reference

<details>
<summary><strong>Editing, profiles and window tracking</strong></summary>

Use the sliders or numeric fields in **Shape**. Press Enter or leave a field to apply its value. **Color** accepts swatches and six-digit RGB values. **Update** saves over a personal preset. Built-ins keep their original definitions. Each preset can hold a separate draft. **Undo** discards that draft.

- **Position → Move with mouse** puts a red frame around the marker. Drag the frame between displays. Double-click to center, then right-click, press Escape or choose **Lock position**. Closing the panel or leaving the page also locks it. Only the temporary frame accepts input.
- **Position → Mouse & copies** controls cursor tracking, hiding while a selected mouse button is held (ADS), and up to three copies. Copies use independent offsets relative to the main marker. The app samples only the selected mouse button or cursor position when the corresponding mode is enabled. A focus change clears an active hold. Manual Hide takes precedence. Cursor tracking ends at exit and leaves the display calibration intact.
- To follow an application, focus it and press Ctrl+Shift+F7. The marker tracks the center of the client area while the target is active. Switching to another app, including the editor, hides the marker. Closing the target leaves the marker hidden until you select a new target or use **Position → Use display**. Live window bindings end at exit.
- Switching presets preserves the current offset. A profile holds a display, offsets and a starting preset. In **Library**, enter a profile name and choose **Save new**. Position changes apply to the selected profile automatically. Choose **Update** in the profile section to change its starting preset.
- On even-sized displays, a single pixel goes to the upper or left pixel of a tie. Use a two-pixel dot for symmetry. Offsets are limited to ±32,768 and the entire tile stays inside the target. An unavailable display temporarily falls back to primary. Device identities can change when reconnected.
- **Color → Copy code** copies only the appearance. Paste a CB1 string in the code field, click **Preview code**, then save a copy or undo. CrossBlood reads no clipboard content in the background.

In **Keys**, assign F1 through F11 with Ctrl+Shift, Ctrl+Alt, Alt+Shift or Ctrl+Alt+Shift. You can turn off an action or disable all shortcuts. A failed reassignment leaves the old shortcut intact. The tray and a second launch remain available.

</details>

<details>
<summary><strong>Image formats and limits</strong></summary>

Choose **Gallery → Import** or drop a single PNG, GIF or simple SVG onto the editor. The **Image** tab changes size and opacity in the selected personal preset. Use **Save copy** before editing to keep the current version. Image presets keep their own colors and cannot be sent as CB1 codes.

- PNG and GIF files may be up to 4 MiB and 2048 × 2048 pixels. GIFs support up to 120 frames with at most 32 million source pixels across the animation. Frame delays are limited to 20 ms through 10 s. Playback pauses when the marker is hidden.
- Self-contained SVG graphics up to 512 KiB use the shapes supported by Windows Direct2D. Include a viewBox. External references, scripts and embedded images are unsupported. SVG import requires Direct2D's SVG interface on Windows 10 version 1703 or later.
- Images are converted to transparent tiles of up to 128 × 128 pixels. The app keeps the decoded frames in `data\image-*.cbi`. The source file can move. Copies may share a tile, so removing a preset leaves its file available to other presets and backups.

</details>

<details>
<summary><strong>Settings, backups and upgrading from alpha 1</strong></summary>

Version 2 of the settings file reads version 1 presets, profiles and key assignments. Back up your data directory before switching builds. Alpha 1 cannot read version 2 settings.

Settings are stored in `data\settings.cb` beside the executable, independent of the working directory. This is versioned UTF-8. Copy the data directory with the EXE to take your library along. The current limit is 128 personal presets and 128 profiles. Names may contain up to 64 characters, excluding control characters and the vertical bar.

Changes are saved after 350 ms of inactivity, on Done and on exit. Writes use a temporary file and a previous copy in `settings.bak`. When recovery succeeds, a damaged original is retained as `invalid-*.cb`. With a newer file version or an unwritable directory, changes can be session-only. Check the message in the panel. Move the EXE and data together to a writable folder if needed.

</details>

## Build and test

Built with [Blood](https://github.com/anomalyco/blood) and Win32. On Windows x64, open PowerShell in the source directory with `curl.exe` and `tar.exe` available.

```powershell
.\build.ps1 -Setup -Test
.\out\CrossBlood.exe
```

The first command downloads and verifies the pinned tools in `out\tools`, runs the tests and builds the EXE. It leaves the system PATH unchanged. For later builds, use `.\build.ps1 -Test`.

<details>
<summary><strong>Toolchain, source layout and manual checks</strong></summary>

To supply tools yourself, place [Blood 0.0.26 for Windows x64](https://github.com/anomalyco/blood/releases/tag/v0.0.26) and [LLVM-MinGW 20261215 UCRT x64](https://github.com/mstorsjo/llvm-mingw/releases/tag/20261215) on PATH and omit `-Setup`. Keep the Blood cache outside the checkout. The build emits Windows x64 LLVM IR, compiles it with Clang for baseline x86-64, and links a Windows GUI executable with the icon, PerMonitorV2 manifest and [third-party notices](desktop/THIRD-PARTY-NOTICES.txt). Only the resulting EXE is needed to run it.

`-Test` runs the Blood VM suite and a native verifier for all eight templates, premultiplied alpha, symmetry, tile edges, style codes and the maximum raster size. For an interactive check, select **Polar**, set X to −7, switch presets and return. X stays −7. Focus a test window, bind with Ctrl+Shift+F7, move it and switch away. The marker follows the client center and disappears while another window is active.

The `core` package contains geometry, rasterization, presets, validation and settings with no host capabilities. `desktop` contains the Blood coordinator, editor and Win32 bindings. The C adapter owns Win32 callbacks, control drawing and window resources. A separate C++ translation unit wraps Windows GDI+ and Direct2D image interfaces behind a C ABI. `verify` provides the native numeric checks.

</details>

## Feedback

[Report an issue](https://github.com/Fiudeus/CrossBlood/issues/new) with your Windows build, display scaling, window mode and steps to reproduce it. Reports from Windows 11 and mixed-DPI setups are especially useful. You can also [suggest a preset](https://github.com/Fiudeus/CrossBlood/issues/new?title=Preset%20idea%20%E2%80%94%20).

---

**[FullBleed](https://github.com/Fiudeus/FullBleed)** · The companion project for running windowed games in borderless fullscreen.
