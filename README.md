# WinDjView Extended

[![Build](https://github.com/sergiokapone/WinDjView/actions/workflows/build.yml/badge.svg)](https://github.com/sergiokapone/WinDjView/actions/workflows/build.yml)
[![Release](https://img.shields.io/github/v/release/sergiokapone/WinDjView)](https://github.com/sergiokapone/WinDjView/releases/latest)
[![License: GPL-2.0-or-later](https://img.shields.io/badge/license-GPL--2.0--or--later-blue)](LICENSE)
[![Support the author](https://img.shields.io/badge/Support-monobank%20jar-ffcc00?logo=buymeacoffee&logoColor=black)](https://send.monobank.ua/jar/7EiyaxfeWZ)

Fast, lightweight, single-executable native Windows (Win32/MFC) viewer and editor for DjVu documents (`x86` and `x64`), built on DjVuLibre (`libdjvu`).

This repository is an actively maintained fork of WinDjView Extended (current version: **WinDjView Extended 4.2.2**) focused on reading comfort, x64 reliability, document editing, performance, and single-file portability.

**[Download](https://github.com/sergiokapone/WinDjView/releases/latest)** the zip for `x64` (or `x86` for 32-bit Windows), unpack it anywhere and run `WinDjView.exe`. There is no installer. More pictures are on [the site](https://sergiokapone.github.io/WinDjView/) ([українською](https://sergiokapone.github.io/WinDjView/uk/)).

![WinDjView Extended in light and dark mode](docs/img/social.png)

## Key Features

- **Single Self-Contained Executable & Portable Mode**
  - Both **English** and **Russian** interfaces are embedded directly inside `WinDjView.exe` — no companion `WinDjViewRU.dll` required (external `WinDjView*.dll` language packs remain supported for other languages, with dialog/string compatibility validation).
  - Drop an empty `WinDjView.ini` next to `WinDjView.exe` to store all settings portably without touching the Windows Registry.
- **Reading Comfort**
  - **Dark Mode** (`Ctrl+I`) across window chrome, dialogs, menus, trees, and pages. **Dark Pages** (`D`) chooses between dark and white pages, and the choice for dark mode is remembered.
  - **Sharp on Scaled Displays**: windows, panes, icons, and pages follow the scale of the display instead of being stretched by Windows.
  - **Warm Paper** (`C`) with an adjustable `0–100%` warmth slider in *Settings → Display* (`0%` pure white to `100%` cream `RGB(255, 241, 214)`), using instant flicker-free palette swapping and untinted page thumbnails.
  - **Soft Selection & Search Highlight** (`#b4cfec` Multiply in light/warm mode, `#2a5686` Screen in dark mode) with seam-free region blending and hyphenated-word selection/sync across line breaks.
- **Document & Text Editing**
  - Edit the document outline/contents (add, rename, reorder, delete, and edit target page numbers) and bookmarks with undo and safe backup-protected saving (`Ctrl+S`).
  - **Links and notes stored in the document**: select text or a rectangle and choose *Create Link in Document* in the context menu; change the address, page, comment, border, and fill of existing ones, or give the same look to all links of the page or the whole document.
  - Optional **Text Layer** sidebar tab (*Settings → Advanced → Show Text Layer tab in sidebar*, hidden by default) to inspect, edit, merge, delete, and reposition OCR text zones with live preview.
  - Save selected pages or page ranges to a new DjVu file (preserving text layers, annotations, and shared dictionaries) or export pages to PNG/BMP/GIF/TIFF/JPEG.
- **Navigation & Tools**
  - Configurable **Toolbar Icon Size** (*View → Toolbar Icons*: Small `16×16`, crisp redrawn Medium `24×24`, and Large `32×32`) with instant live switching, Dark Mode support, and automatic alignment of embedded controls.
  - Searchable **Commands and Shortcuts** window (`F1`).
  - Reopen the document which was closed last (`Ctrl+Shift+T`).
  - Tabbed MDI, single/continuous/facing/fullscreen layouts, customizable zoom levels, red reading line, page cropping, annotations, bookmarks, and dictionary lookup.

## Updates

The program looks for a new version once a day and shows it in the status bar; a click installs it and opens the same documents again. *Help → Updates* turns this off or, on the contrary, installs new versions automatically when the program is closed. The archive is downloaded from the [releases](https://github.com/sergiokapone/WinDjView/releases) of this repository and is used only if its SHA-256 matches `SHA256SUMS.txt`. Settings are not touched. Version 4.2.1 and older ones have no updater, so replace `WinDjView.exe` by hand once.

## Building

Requires Visual C++ 2022 or later with **MFC** and the Windows SDK: Visual Studio or Build Tools with the component *C++ MFC for latest build tools (x86 & x64)*. `msvc.cmd` finds the compiler: an open *Native Tools* prompt, a portable MSVC in the folder `MSVC_DIR`, or an installed Visual Studio.

```bat
:: Build x86 (output: Release\WinDjView.exe)
build.cmd

:: Build x64 (output: Release_x64\WinDjView.exe)
build.cmd x64

:: Clean rebuild
build.cmd x64 rebuild
```

## Testing

The automated test suite covers XML/settings round-trips, session handling, DjVu decoding/repair/fuzzing, page saving, outline and text-layer editing, scaling, rendering tables, links and annotations, the updater, resource/dialog integrity (EN & RU), and embedded multi-language verification:

```bat
:: Run x86 test suite
tests\test.cmd

:: Run x64 test suite
tests\test.cmd x64

:: Run with AddressSanitizer
tests\test.cmd asan
```

GitHub runs the same build and tests for every push. How to make a release, whose file names the updater depends on, is described in [packaging/README.md](packaging/README.md).

## Bugs and Ideas

Please write to [Issues](https://github.com/sergiokapone/WinDjView/issues) in English, Ukrainian, or Russian. For security problems see [SECURITY.md](SECURITY.md).

## Credits

- **Maintainer (this fork):** Sergii Ponomarenko ([sergiokapone](https://github.com/sergiokapone)) — Igor Sikorsky Kyiv Polytechnic Institute, Kyiv, Ukraine (`s.ponomarenko@kpi.ua`)
- **WinDjView Extended:** N.M.E. (2014–2025)
- **Original WinDjView:** Andrew Zhezherun (2004–2012), Leonid Zhezherun (2012)
- **DjVuLibre (`libdjvu`):** Léon Bottou, Yann LeCun, Bill Riemers, and contributors

## License

This program is free software; you can redistribute it and/or modify it under the terms of the **GNU General Public License** as published by the Free Software Foundation; either **version 2** of the License, or (at your option) any later version (**GPL-2.0-or-later**).

See [LICENSE](LICENSE) for the full license text.
