# WinDjView Extended

Fast, lightweight, single-executable native Windows (Win32/MFC) viewer and editor for DjVu documents (`x86` and `x64`), built on DjVuLibre (`libdjvu`).

This repository is an actively maintained fork of **WinDjView Extended 4.2.1** focused on reading comfort, x64 reliability, document editing, performance, and single-file portability.

## Key Features

- **Single Self-Contained Executable & Portable Mode**
  - Both **English** and **Russian** interfaces are embedded directly inside `WinDjView.exe` — no companion `WinDjViewRU.dll` required (external `WinDjView*.dll` language packs remain supported for other languages, with dialog/string compatibility validation).
  - Drop an empty `WinDjView.ini` next to `WinDjView.exe` to store all settings portably without touching the Windows Registry.
- **Reading Comfort**
  - **Dark Mode** (`Ctrl+I`) across window chrome, dialogs, menus, trees, and pages.
  - **Warm Paper** (`C`) with an adjustable `0–100%` warmth slider in *Settings → Display* (`0%` pure white to `100%` cream `RGB(255, 241, 214)`), using instant flicker-free palette swapping and untinted page thumbnails.
  - **Soft Selection & Search Highlight** (`#b4cfec` Multiply in light/warm mode, `#2a5686` Screen in dark mode) with seam-free region blending and hyphenated-word selection/sync across line breaks.
- **Document & Text Editing**
  - Edit the document outline/contents (add, rename, reorder, delete, and edit target page numbers) and bookmarks with undo and safe backup-protected saving (`Ctrl+S`).
  - Optional **Text Layer** sidebar tab (*Settings → Advanced → Show Text Layer tab in sidebar*, hidden by default) to inspect, edit, merge, delete, and reposition OCR text zones with live preview.
  - Save selected pages or page ranges to a new DjVu file (preserving text layers, annotations, and shared dictionaries) or export pages to PNG/BMP/GIF/TIFF/JPEG.
- **Navigation & Tools**
  - Configurable **Toolbar Icon Size** (*View → Toolbar Icons*: Small `16×16`, crisp redrawn Medium `24×24`, and Large `32×32`) with instant live switching, Dark Mode support, and automatic alignment of embedded controls.
  - Searchable **Commands and Shortcuts** window (`F1`).
  - Tabbed MDI, single/continuous/facing/fullscreen layouts, customizable zoom levels, red reading line, page cropping, annotations, bookmarks, and dictionary lookup.

## Building

Requires MSVC (`cl`, `link`, `rc`, `nmake`) with MFC and Windows SDK. Build scripts are configured in `build.cmd` and `makefile`:

```bat
:: Build x86 (output: Release\WinDjView.exe)
build.cmd

:: Build x64 (output: Release_x64\WinDjView.exe)
build.cmd x64

:: Clean rebuild
build.cmd x64 rebuild
```

## Testing

The automated test suite covers XML/settings round-trips, session handling, DjVu decoding/repair/fuzzing, page saving, outline and text-layer editing, scaling, rendering tables, resource/dialog integrity (EN & RU), and embedded multi-language verification:

```bat
:: Run x86 test suite
tests\test.cmd

:: Run x64 test suite
tests\test.cmd x64

:: Run with AddressSanitizer
tests\test.cmd asan
```

## Credits

- **Maintainer (this fork):** Sergii Ponomarenko ([sergiokapone](https://github.com/sergiokapone)) — Igor Sikorsky Kyiv Polytechnic Institute, Kyiv, Ukraine (`s.ponomarenko@kpi.ua`)
- **WinDjView Extended:** N.M.E. (2014–2025)
- **Original WinDjView:** Andrew Zhezherun (2004–2012), Leonid Zhezherun (2012)
- **DjVuLibre (`libdjvu`):** Léon Bottou, Yann LeCun, Bill Riemers, and contributors

## License

This program is free software; you can redistribute it and/or modify it under the terms of the **GNU General Public License** as published by the Free Software Foundation; either **version 2** of the License, or (at your option) any later version (**GPL-2.0-or-later**).

See [LICENSE](LICENSE) for the full license text.
