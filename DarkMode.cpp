//	WinDjView
//	Dark mode support.
//
//	This program is free software; you can redistribute it and/or modify
//	it under the terms of the GNU General Public License as published by
//	the Free Software Foundation; either version 2 of the License, or
//	(at your option) any later version.

#include "stdafx.h"
#include "MyTheme.h"

// Windows has no public API for dark menus and menu bars. The uxtheme ordinals
// and the WM_UAH* messages below exist since Windows 10 1809; on older systems
// they are simply not used.

namespace
{

bool s_bDarkMode = false;

const UINT c_WM_UAHDRAWMENU = 0x0091;
const UINT c_WM_UAHDRAWMENUITEM = 0x0092;

struct UAHMENU
{
	HMENU hmenu;
	HDC hdc;
	DWORD dwFlags;
};

struct UAHMENUITEM
{
	int iPosition;
	DWORD metrics[8];
	DWORD popupMetrics[5];
};

struct UAHDRAWMENUITEM
{
	DRAWITEMSTRUCT dis;
	UAHMENU um;
	UAHMENUITEM umi;
};

DWORD GetWindowsBuild()
{
	typedef void (WINAPI *pfRtlGetNtVersionNumbers)(DWORD*, DWORD*, DWORD*);
	pfRtlGetNtVersionNumbers pGetVersion = (pfRtlGetNtVersionNumbers)::GetProcAddress(
			::GetModuleHandle(_T("ntdll.dll")), "RtlGetNtVersionNumbers");
	if (pGetVersion == NULL)
		return 0;

	DWORD nMajor = 0, nMinor = 0, nBuild = 0;
	pGetVersion(&nMajor, &nMinor, &nBuild);
	return nMajor >= 10 ? (nBuild & 0xFFFF) : 0;
}

bool HasDarkModeSupport()
{
	static bool bSupported = GetWindowsBuild() >= 17763;
	return bSupported;
}

FARPROC GetUxThemeOrdinal(int nOrdinal)
{
	static HMODULE hUxTheme = ::LoadLibrary(_T("uxtheme.dll"));
	if (hUxTheme == NULL || !HasDarkModeSupport())
		return NULL;

	return ::GetProcAddress(hUxTheme, MAKEINTRESOURCEA(nOrdinal));
}

void SetDarkTitleBar(HWND hWnd)
{
	typedef HRESULT (WINAPI *pfDwmSetWindowAttribute)(HWND, DWORD, LPCVOID, DWORD);
	static HMODULE hDwm = ::LoadLibrary(_T("dwmapi.dll"));
	if (hDwm == NULL || !HasDarkModeSupport())
		return;

	pfDwmSetWindowAttribute pSetAttribute =
			(pfDwmSetWindowAttribute)::GetProcAddress(hDwm, "DwmSetWindowAttribute");
	if (pSetAttribute == NULL)
		return;

	BOOL bDark = s_bDarkMode;
	// DWMWA_USE_IMMERSIVE_DARK_MODE is 20, but was 19 before Windows 10 20H1
	if (FAILED(pSetAttribute(hWnd, 20, &bDark, sizeof(bDark))))
		pSetAttribute(hWnd, 19, &bDark, sizeof(bDark));
}

void FillRectColor(HDC hDC, const RECT& rect, COLORREF color)
{
	HBRUSH hBrush = ::CreateSolidBrush(color);
	::FillRect(hDC, &rect, hBrush);
	::DeleteObject(hBrush);
}

BOOL CALLBACK ApplyToChild(HWND hWnd, LPARAM lParam)
{
	ApplyDarkTheme(hWnd);
	return true;
}

BOOL CALLBACK ApplyToTopWindow(HWND hWnd, LPARAM lParam)
{
	TCHAR szClass[64] = { 0 };
	::GetClassName(hWnd, szClass, 63);

	ApplyDarkTheme(hWnd);
	if (_tcscmp(szClass, _T("#32770")) == 0)
		ApplyDarkDialog(hWnd);
	else
		::EnumChildWindows(hWnd, ApplyToChild, 0);

	// Make Windows repaint the title bar immediately
	if (::IsWindowVisible(hWnd))
	{
		BOOL bActive = (::GetActiveWindow() == hWnd);
		::SendMessage(hWnd, WM_NCACTIVATE, !bActive, 0);
		::SendMessage(hWnd, WM_NCACTIVATE, bActive, 0);
	}

	::RedrawWindow(hWnd, NULL, NULL,
			RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN);
	return true;
}

} // namespace

bool IsDarkMode()
{
	return s_bDarkMode;
}

void SetDarkMode(bool bDark)
{
	s_bDarkMode = bDark;
	if (bDark && HasDarkModeSupport())
		InstallDarkDialogHook();

	// SetPreferredAppMode: 0 = default, 2 = force dark
	typedef int (WINAPI *pfSetPreferredAppMode)(int);
	pfSetPreferredAppMode pSetAppMode = (pfSetPreferredAppMode)GetUxThemeOrdinal(135);
	if (pSetAppMode != NULL)
		pSetAppMode(bDark ? 2 : 0);

	typedef void (WINAPI *pfFlushMenuThemes)();
	pfFlushMenuThemes pFlush = (pfFlushMenuThemes)GetUxThemeOrdinal(136);
	if (pFlush != NULL)
		pFlush();
}

HBITMAP LoadUiBitmap(UINT nID)
{
	HBITMAP hBitmap = (HBITMAP)::LoadImage(AfxGetResourceHandle(),
			MAKEINTRESOURCE(nID), IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION);
	if (hBitmap == NULL && AfxGetResourceHandle() != AfxGetInstanceHandle())
		hBitmap = (HBITMAP)::LoadImage(AfxGetInstanceHandle(),
				MAKEINTRESOURCE(nID), IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION);
	if (hBitmap == NULL || !s_bDarkMode)
		return hBitmap;

	BITMAP bm;
	::GetObject(hBitmap, sizeof(bm), &bm);

	BITMAPINFO bmi = { { sizeof(BITMAPINFOHEADER) } };
	bmi.bmiHeader.biWidth = bm.bmWidth;
	bmi.bmiHeader.biHeight = abs(bm.bmHeight);
	bmi.bmiHeader.biPlanes = 1;
	bmi.bmiHeader.biBitCount = 32;
	bmi.bmiHeader.biCompression = BI_RGB;

	BYTE* pBits = NULL;
	HDC hDC = ::GetDC(NULL);
	HBITMAP hResult = ::CreateDIBSection(hDC, &bmi, DIB_RGB_COLORS, (void**)&pBits, NULL, 0);
	if (hResult != NULL && ::GetDIBits(hDC, hBitmap, 0, bmi.bmiHeader.biHeight,
			pBits, &bmi, DIB_RGB_COLORS))
	{
		BYTE* p = pBits;
		for (int i = bm.bmWidth * bmi.bmiHeader.biHeight; i > 0; --i, p += 4)
		{
			int nMax = max(p[0], max(p[1], p[2]));
			int nMin = min(p[0], min(p[1], p[2]));
			int nLuma = (p[0] + p[1] + p[2]) / 3;
			// 32-bit icons mark transparent pixels with zero alpha
			bool bTransparent = (bm.bmBitsPixel == 32 && p[3] == 0);
			if (!bTransparent && nMax - nMin < 48 && nLuma < 128)
				p[0] = p[1] = p[2] = (BYTE)(235 - nLuma / 2);
		}
	}
	::ReleaseDC(NULL, hDC);

	if (hResult == NULL)
		return hBitmap;

	::DeleteObject(hBitmap);
	return hResult;
}

COLORREF UiColor(int nIndex)
{
	if (!s_bDarkMode)
		return ::GetSysColor(nIndex);

	switch (nIndex)
	{
	case COLOR_WINDOW:        return RGB(32, 32, 32);
	case COLOR_WINDOWTEXT:    return RGB(222, 222, 222);
	case COLOR_BTNFACE:       return RGB(45, 45, 45);
	case COLOR_BTNSHADOW:     return RGB(84, 84, 84);
	case COLOR_BTNHIGHLIGHT:  return RGB(105, 105, 105);
	case COLOR_WINDOWFRAME:   return RGB(100, 100, 100);
	case COLOR_APPWORKSPACE:  return RGB(28, 28, 28);
	case COLOR_GRAYTEXT:      return RGB(140, 140, 140);
	case COLOR_HIGHLIGHT:     return RGB(38, 90, 140);
	case COLOR_HIGHLIGHTTEXT: return RGB(255, 255, 255);
	case COLOR_HOTLIGHT:      return RGB(110, 180, 255);
	case COLOR_MENU:          return RGB(45, 45, 45);
	case COLOR_MENUTEXT:      return RGB(222, 222, 222);
	case COLOR_MENUHILIGHT:   return RGB(38, 90, 140);
	case COLOR_INFOBK:        return RGB(50, 50, 50);
	case COLOR_INFOTEXT:      return RGB(222, 222, 222);
	}

	return ::GetSysColor(nIndex);
}

void ApplyDarkTheme(HWND hWnd)
{
	if (!HasDarkModeSupport())
		return;

	if ((::GetWindowLong(hWnd, GWL_STYLE) & WS_CHILD) == 0)
	{
		SetDarkTitleBar(hWnd);
		return;
	}

	TCHAR szClass[64] = { 0 };
	::GetClassName(hWnd, szClass, 63);

	// Only windows with system scroll bars or combo boxes need a dark theme.
	// Toolbars, status bar etc. are painted by the program itself.
	LPCWSTR pszTheme = NULL;
	if (_tcsicmp(szClass, _T("ComboBox")) == 0)
		pszTheme = L"DarkMode_CFD";
	else if (_tcsicmp(szClass, _T("ScrollBar")) == 0 || _tcsicmp(szClass, _T("SysTreeView32")) == 0
			|| (::GetWindowLong(hWnd, GWL_STYLE) & (WS_VSCROLL | WS_HSCROLL)) != 0
			|| CWnd::FromHandlePermanent(hWnd) != NULL
				&& CWnd::FromHandlePermanent(hWnd)->IsKindOf(RUNTIME_CLASS(CView)))
		pszTheme = L"DarkMode_Explorer";
	else
		return;

	SetWindowDarkTheme(hWnd, pszTheme);
}

void SetWindowDarkTheme(HWND hWnd, LPCWSTR pszTheme)
{
	if (!HasDarkModeSupport())
		return;

	typedef BOOL (WINAPI *pfAllowDarkModeForWindow)(HWND, BOOL);
	pfAllowDarkModeForWindow pAllow = (pfAllowDarkModeForWindow)GetUxThemeOrdinal(133);
	if (pAllow != NULL)
		pAllow(hWnd, s_bDarkMode);

	XPSetWindowTheme(hWnd, s_bDarkMode ? pszTheme : NULL, NULL);
}

void ApplyDarkModeToWindows()
{
	::EnumThreadWindows(::GetCurrentThreadId(), ApplyToTopWindow, 0);
}

bool DarkMenuBarMessage(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& lResult)
{
	if (!s_bDarkMode || !HasDarkModeSupport())
		return false;

	if (message == c_WM_UAHDRAWMENU)
	{
		UAHMENU* pMenu = (UAHMENU*)lParam;

		MENUBARINFO mbi = { sizeof(mbi) };
		if (!::GetMenuBarInfo(hWnd, OBJID_MENU, 0, &mbi))
			return false;

		CRect rcWindow;
		::GetWindowRect(hWnd, rcWindow);
		CRect rcBar(mbi.rcBar);
		rcBar.OffsetRect(-rcWindow.left, -rcWindow.top);
		FillRectColor(pMenu->hdc, rcBar, UiColor(COLOR_BTNFACE));

		lResult = TRUE;
		return true;
	}

	if (message == c_WM_UAHDRAWMENUITEM)
	{
		UAHDRAWMENUITEM* pItem = (UAHDRAWMENUITEM*)lParam;

		WCHAR szText[256] = { 0 };
		::GetMenuStringW(pItem->um.hmenu, pItem->umi.iPosition, szText, 255, MF_BYPOSITION);

		UINT nState = pItem->dis.itemState;
		bool bHot = (nState & (ODS_HOTLIGHT | ODS_SELECTED)) != 0;
		bool bGrayed = (nState & (ODS_GRAYED | ODS_DISABLED | ODS_INACTIVE)) != 0;

		HDC hDC = pItem->um.hdc;
		FillRectColor(hDC, pItem->dis.rcItem, bHot ? RGB(80, 80, 80) : UiColor(COLOR_BTNFACE));

		COLORREF crOld = ::SetTextColor(hDC, UiColor(bGrayed ? COLOR_GRAYTEXT : COLOR_WINDOWTEXT));
		int nOldMode = ::SetBkMode(hDC, TRANSPARENT);

		UINT nFormat = DT_CENTER | DT_SINGLELINE | DT_VCENTER;
		if (nState & ODS_NOACCEL)
			nFormat |= DT_HIDEPREFIX;
		::DrawTextW(hDC, szText, -1, &pItem->dis.rcItem, nFormat);

		::SetBkMode(hDC, nOldMode);
		::SetTextColor(hDC, crOld);

		lResult = TRUE;
		return true;
	}

	if (message == WM_NCPAINT || message == WM_NCACTIVATE)
	{
		lResult = ::DefWindowProc(hWnd, message, wParam, lParam);

		// Paint over the light line between the menu bar and the client area
		if (::GetMenu(hWnd) != NULL && !::IsIconic(hWnd))
		{
			CRect rcClient, rcWindow;
			::GetClientRect(hWnd, rcClient);
			::MapWindowPoints(hWnd, NULL, (LPPOINT)(LPRECT)rcClient, 2);
			::GetWindowRect(hWnd, rcWindow);
			rcClient.OffsetRect(-rcWindow.left, -rcWindow.top);

			CRect rcLine(rcClient.left, rcClient.top - 1, rcClient.right, rcClient.top);
			HDC hDC = ::GetWindowDC(hWnd);
			FillRectColor(hDC, rcLine, UiColor(COLOR_BTNFACE));
			::ReleaseDC(hWnd, hDC);
		}

		return true;
	}

	return false;
}
