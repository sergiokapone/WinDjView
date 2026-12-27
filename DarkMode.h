//	WinDjView
//	Dark mode support.
//
//	This program is free software; you can redistribute it and/or modify
//	it under the terms of the GNU General Public License as published by
//	the Free Software Foundation; either version 2 of the License, or
//	(at your option) any later version.

#pragma once

bool IsDarkMode();

// Switches the process-wide state (colors and popup menus). Existing windows
// must be updated with ApplyDarkModeToWindows() afterwards.
void SetDarkMode(bool bDark);

// Loads a bitmap resource with icons; in dark mode their dark gray pixels
// are made light. The caller owns the bitmap.
HBITMAP LoadUiBitmap(UINT nID);

// Same as GetSysColor, but returns the dark palette in dark mode
COLORREF UiColor(int nIndex);

// Dark (or standard) scroll bars, combo boxes and title bar of one window
void ApplyDarkTheme(HWND hWnd);

// Updates and repaints all windows of the current thread
void ApplyDarkModeToWindows();

// Menu bar painting for a top-level window. Returns true if the message
// has been handled and lResult is valid.
bool DarkMenuBarMessage(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& lResult);
