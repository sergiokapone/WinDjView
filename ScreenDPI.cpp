//	WinDjView
//	Sizes on displays that are scaled above 100 %.
//
//	This program is free software; you can redistribute it and/or modify
//	it under the terms of the GNU General Public License as published by
//	the Free Software Foundation; either version 2 of the License, or
//	(at your option) any later version.

#include "stdafx.h"
#include "ScreenDPI.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif


int GetScreenDPI()
{
	static int nDPI = 0;
	if (nDPI == 0)
	{
		HDC hDC = ::GetDC(NULL);
		int nValue = (hDC != NULL ? ::GetDeviceCaps(hDC, LOGPIXELSY) : 0);
		if (hDC != NULL)
			::ReleaseDC(NULL, hDC);
		nDPI = (nValue >= c_nDefaultDPI ? nValue : c_nDefaultDPI);
	}
	return nDPI;
}

int ConvertPixels(int nPixels, int nFromDPI, int nToDPI)
{
	if (nFromDPI <= 0 || nToDPI <= 0 || nFromDPI == nToDPI || nPixels == 0)
		return nPixels;

	int nResult = ::MulDiv(nPixels, nToDPI, nFromDPI);
	if (nResult == 0)
		nResult = (nPixels > 0 ? 1 : -1);
	return nResult;
}

int ScalePixels(int nPixels)
{
	return ConvertPixels(nPixels, c_nDefaultDPI, GetScreenDPI());
}

static HBITMAP CreateIconBitmap(int nWidth, int nHeight, BYTE** ppBits)
{
	BITMAPINFO bmi = { { sizeof(BITMAPINFOHEADER) } };
	bmi.bmiHeader.biWidth = nWidth;
	bmi.bmiHeader.biHeight = -nHeight;
	bmi.bmiHeader.biPlanes = 1;
	bmi.bmiHeader.biBitCount = 32;
	bmi.bmiHeader.biCompression = BI_RGB;
	return ::CreateDIBSection(NULL, &bmi, DIB_RGB_COLORS, (void**) ppBits, NULL, 0);
}

HBITMAP ScaleIcons(HBITMAP hBitmap, int cx, int cy, int cxNew, int cyNew, COLORREF crMask)
{
	BITMAP bm;
	if (hBitmap == NULL || ::GetObject(hBitmap, sizeof(bm), &bm) == 0
			|| cx <= 0 || cy <= 0 || cxNew <= 0 || cyNew <= 0
			|| bm.bmWidth < cx || abs(bm.bmHeight) < cy)
		return NULL;

	int nWidth = bm.bmWidth, nHeight = abs(bm.bmHeight);
	int nIcons = nWidth / cx;

	BITMAPINFO bmi = { { sizeof(BITMAPINFOHEADER) } };
	bmi.bmiHeader.biWidth = nWidth;
	bmi.bmiHeader.biHeight = -nHeight;
	bmi.bmiHeader.biPlanes = 1;
	bmi.bmiHeader.biBitCount = 32;
	bmi.bmiHeader.biCompression = BI_RGB;

	vector<BYTE> source(4 * nWidth * nHeight);
	HDC hDC = ::GetDC(NULL);
	int nLines = ::GetDIBits(hDC, hBitmap, 0, nHeight, &source[0], &bmi, DIB_RGB_COLORS);
	::ReleaseDC(NULL, hDC);
	if (nLines != nHeight)
		return NULL;

	bool bHasAlpha = false;
	if (bm.bmBitsPixel == 32)
	{
		for (size_t i = 3; i < source.size() && !bHasAlpha; i += 4)
			bHasAlpha = (source[i] != 0);
	}
	if (!bHasAlpha)
	{
		for (size_t i = 0; i < source.size(); i += 4)
		{
			BYTE* p = &source[i];
			p[3] = (RGB(p[2], p[1], p[0]) == crMask ? 0 : 255);
		}
	}

	BYTE* pBits = NULL;
	HBITMAP hResult = CreateIconBitmap(nIcons * cxNew, cyNew, &pBits);
	if (hResult == NULL)
		return NULL;

	// Every new pixel is the average of the area which it covers in the old icon.
	// This keeps edges sharp, only pixels at the border of two old ones are mixed.
	// Areas are counted in units, where an old pixel is cxNew by cyNew.
	for (int nIcon = 0; nIcon < nIcons; ++nIcon)
	{
		for (int y = 0; y < cyNew; ++y)
		{
			int nTop = y * cy, nBottom = nTop + cy;
			for (int x = 0; x < cxNew; ++x)
			{
				int nLeft = x * cx, nRight = nLeft + cx;

				double fColor[3] = { 0.0, 0.0, 0.0 };
				double fAlpha = 0.0;
				for (int j = nTop / cyNew; j * cyNew < nBottom; ++j)
				{
					int nPartY = min(nBottom, (j + 1) * cyNew) - max(nTop, j * cyNew);
					for (int i = nLeft / cxNew; i * cxNew < nRight; ++i)
					{
						int nPartX = min(nRight, (i + 1) * cxNew) - max(nLeft, i * cxNew);
						const BYTE* p = &source[4 * (j * nWidth + nIcon * cx + i)];
						double fWeight = 1.0 * nPartX * nPartY * p[3];
						fAlpha += fWeight;
						for (int k = 0; k < 3; ++k)
							fColor[k] += fWeight * p[k];
					}
				}

				BYTE* pResult = pBits + 4 * (y * nIcons * cxNew + nIcon * cxNew + x);
				for (int k = 0; k < 3; ++k)
					pResult[k] = (BYTE) (fAlpha > 0.0 ? fColor[k] / fAlpha + 0.5 : 0);
				pResult[3] = (BYTE) (fAlpha / (1.0 * cx * cy) + 0.5);
			}
		}
	}

	return hResult;
}

bool CreateIconList(CImageList& imageList, HBITMAP hBitmap, int cx, int cy, COLORREF crMask)
{
	if (hBitmap == NULL)
		return false;

	if (imageList.m_hImageList != NULL)
		imageList.DeleteImageList();

	CBitmap bitmap;
	bitmap.Attach(hBitmap);

	int cxNew = ScalePixels(cx), cyNew = ScalePixels(cy);
	if (cxNew != cx || cyNew != cy)
	{
		HBITMAP hScaled = ScaleIcons(hBitmap, cx, cy, cxNew, cyNew, crMask);
		if (hScaled != NULL)
		{
			CBitmap scaled;
			scaled.Attach(hScaled);
			return imageList.Create(cxNew, cyNew, ILC_COLOR32, 0, 1)
					&& imageList.Add(&scaled, crMask) != -1;
		}
	}

	return imageList.Create(cx, cy, ILC_COLOR24 | ILC_MASK, 0, 1)
			&& imageList.Add(&bitmap, crMask) != -1;
}

HBITMAP LoadIconBitmap(UINT nID)
{
	return (HBITMAP) ::LoadImage(AfxFindResourceHandle(MAKEINTRESOURCE(nID), RT_BITMAP),
			MAKEINTRESOURCE(nID), IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION);
}
