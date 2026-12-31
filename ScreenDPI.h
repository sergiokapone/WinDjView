//	WinDjView
//	Sizes on displays that are scaled above 100 %.
//
//	This program is free software; you can redistribute it and/or modify
//	it under the terms of the GNU General Public License as published by
//	the Free Software Foundation; either version 2 of the License, or
//	(at your option) any later version.

#pragma once

const int c_nDefaultDPI = 96;

// Scale of the main display. It is 96 without scaling, 144 at 150 %. Windows
// reports the value which was current when the program started.
int GetScreenDPI();

// Converts a size in pixels between two scales. The sign is kept, and a size
// which is not zero never becomes zero.
int ConvertPixels(int nPixels, int nFromDPI, int nToDPI);

// Converts a size, which is given for an unscaled display
int ScalePixels(int nPixels);

// Scales a row of icons, cx by cy pixels each, to cxNew by cyNew. Pixels of the
// color crMask become transparent, unless the bitmap has its own transparency.
// Neighbouring icons do not mix. Returns a new 32-bit bitmap.
HBITMAP ScaleIcons(HBITMAP hBitmap, int cx, int cy, int cxNew, int cyNew, COLORREF crMask);

// Fills the list with icons, cx by cy pixels each, scaled for the display.
// Deletes the bitmap.
bool CreateIconList(CImageList& imageList, HBITMAP hBitmap, int cx, int cy, COLORREF crMask, int nDPI = GetScreenDPI());

// Bitmap from the resources of the program, without changes for dark mode
HBITMAP LoadIconBitmap(UINT nID);
