//	WinDjView
//	Dark mode support for dialogs, property sheets and message boxes.
//
//	This program is free software; you can redistribute it and/or modify
//	it under the terms of the GNU General Public License as published by
//	the Free Software Foundation; either version 2 of the License, or
//	(at your option) any later version.

#include "stdafx.h"
#include "MyTheme.h"

#undef DWORD_PTR  // stdafx.h replaces it, but the callbacks below need the real type

#include <commctrl.h>
#pragma comment(lib, "comctl32.lib")

// Windows themes only a part of the common controls dark. A hook notices every
// dialog created by this thread (own dialogs, message boxes, color and folder
// selection) and subclasses it and its controls. The rest is painted here.
// Nothing is touched while the light mode is on.

namespace
{

const UINT_PTR c_nDialogSubclass = 0xDA01;
const UINT_PTR c_nControlSubclass = 0xDA02;

const COLORREF c_crField = RGB(56, 56, 56);  // Same as in CMyComboBox
const COLORREF c_crFieldBorder = RGB(110, 110, 110);
const COLORREF c_crFieldFocus = RGB(90, 150, 210);
const COLORREF c_crLine = RGB(84, 84, 84);

enum ControlKind
{
	KindNone,
	KindCheck,
	KindGroup,
	KindStatic,
	KindLine,
	KindField,
	KindUpDown,
	KindTab,
	KindCombo,
	KindComboEx,
	KindList
};

HHOOK s_hHook = NULL;
int s_nSuspended = 0;

HBRUSH GetBrush(COLORREF color)
{
	static map<COLORREF, HBRUSH> brushes;
	HBRUSH& hBrush = brushes[color];
	if (hBrush == NULL)
		hBrush = ::CreateSolidBrush(color);
	return hBrush;
}

bool IsClass(HWND hWnd, LPCTSTR pszName)
{
	TCHAR szClass[64] = { 0 };
	::GetClassName(hWnd, szClass, 63);
	return _tcsicmp(szClass, pszName) == 0;
}

CString GetText(HWND hWnd)
{
	CString strText;
	int nLength = ::GetWindowTextLength(hWnd);
	::GetWindowText(hWnd, strText.GetBuffer(nLength + 1), nLength + 1);
	strText.ReleaseBuffer();
	return strText;
}

// Selects the font of a control and its text color
struct TextDC
{
	TextDC(HWND hWnd, HDC hDC_) : hDC(hDC_)
	{
		HFONT hFont = (HFONT) ::SendMessage(hWnd, WM_GETFONT, 0, 0);
		hOldFont = ::SelectObject(hDC, hFont != NULL ? hFont : ::GetStockObject(DEFAULT_GUI_FONT));
		nOldMode = ::SetBkMode(hDC, TRANSPARENT);
		crOld = ::SetTextColor(hDC, UiColor(::IsWindowEnabled(hWnd) ? COLOR_WINDOWTEXT : COLOR_GRAYTEXT));
	}
	~TextDC()
	{
		::SetTextColor(hDC, crOld);
		::SetBkMode(hDC, nOldMode);
		::SelectObject(hDC, hOldFont);
	}
	HDC hDC;
	HGDIOBJ hOldFont;
	int nOldMode;
	COLORREF crOld;
};

UINT GetPrefixFormat(HWND hWnd)
{
	return (::SendMessage(hWnd, WM_QUERYUISTATE, 0, 0) & UISF_HIDEACCEL) != 0 ? DT_HIDEPREFIX : 0;
}

// The dark theme of Windows 10 fills empty boxes with white, so that they look
// like checked ones. Drawn four times larger and scaled down for smooth edges.
void PaintGlyph(HDC hDC, const CRect& rect, bool bRadio, int nCheck, int nLook)
{
	const int c_nScale = 4;
	int nSize = min(rect.Width(), rect.Height()) * c_nScale;

	bool bDisabled = (nLook == 4);
	COLORREF crFill = nLook == 3 ? RGB(90, 90, 90) : nLook == 2 ? RGB(72, 72, 72) : c_crField;
	COLORREF crBorder = bDisabled ? RGB(90, 90, 90) : nLook == 1 ? RGB(150, 150, 150) : RGB(200, 200, 200);
	COLORREF crMark = bDisabled ? RGB(130, 130, 130) : RGB(255, 255, 255);
	if (nCheck != 0 && !bDisabled)
		crFill = crBorder = (nLook == 3 ? RGB(30, 90, 150) : nLook == 2 ? RGB(70, 145, 215) : RGB(50, 120, 190));

	HDC hMemDC = ::CreateCompatibleDC(hDC);
	HBITMAP hBitmap = ::CreateCompatibleBitmap(hDC, nSize, nSize);
	HGDIOBJ hOldBitmap = ::SelectObject(hMemDC, hBitmap);
	CRect rcAll(0, 0, nSize, nSize);
	::FillRect(hMemDC, rcAll, GetBrush(UiColor(COLOR_BTNFACE)));

	HGDIOBJ hOldPen = ::SelectObject(hMemDC, ::GetStockObject(NULL_PEN));
	HGDIOBJ hOldBrush = ::SelectObject(hMemDC, GetBrush(crBorder));
	if (bRadio)
	{
		::Ellipse(hMemDC, 0, 0, nSize + 1, nSize + 1);
		::SelectObject(hMemDC, GetBrush(crFill));
		::Ellipse(hMemDC, c_nScale, c_nScale, nSize - c_nScale + 1, nSize - c_nScale + 1);
		if (nCheck != 0)
		{
			int nInset = nSize * 5 / 16;
			::SelectObject(hMemDC, GetBrush(crMark));
			::Ellipse(hMemDC, nInset, nInset, nSize - nInset + 1, nSize - nInset + 1);
		}
	}
	else
	{
		::FillRect(hMemDC, rcAll, GetBrush(crBorder));
		CRect rcInner = rcAll;
		rcInner.DeflateRect(c_nScale, c_nScale);
		::FillRect(hMemDC, rcInner, GetBrush(crFill));
		if (nCheck == 2)
		{
			rcInner.DeflateRect(nSize / 5, nSize / 5);
			::FillRect(hMemDC, rcInner, GetBrush(crMark));
		}
		else if (nCheck == 1)
		{
			HPEN hPen = ::CreatePen(PS_SOLID, nSize / 8, crMark);
			::SelectObject(hMemDC, hPen);
			POINT points[] = { { nSize * 22 / 100, nSize * 52 / 100 },
				{ nSize * 42 / 100, nSize * 71 / 100 }, { nSize * 79 / 100, nSize * 29 / 100 } };
			::Polyline(hMemDC, points, 3);
			::SelectObject(hMemDC, ::GetStockObject(NULL_PEN));
			::DeleteObject(hPen);
		}
	}
	::SelectObject(hMemDC, hOldBrush);
	::SelectObject(hMemDC, hOldPen);

	int nOldMode = ::SetStretchBltMode(hDC, HALFTONE);
	::SetBrushOrgEx(hDC, 0, 0, NULL);
	::StretchBlt(hDC, rect.left, rect.top, nSize / c_nScale, nSize / c_nScale,
			hMemDC, 0, 0, nSize, nSize, SRCCOPY);
	::SetStretchBltMode(hDC, nOldMode);

	::SelectObject(hMemDC, hOldBitmap);
	::DeleteObject(hBitmap);
	::DeleteDC(hMemDC);
}

// The combo box inside of ComboBoxEx leaves white lines around its edit control
void PaintComboExFrame(HWND hWnd)
{
	COMBOBOXINFO cbi = { sizeof(cbi) };
	HWND hWndEdit = (HWND) ::SendMessage(::GetParent(hWnd), CBEM_GETEDITCONTROL, 0, 0);
	if (hWndEdit == NULL || !::GetComboBoxInfo(hWnd, &cbi))
		return;

	CRect rcClient, rcEdit;
	::GetClientRect(hWnd, rcClient);
	::GetWindowRect(hWndEdit, rcEdit);
	::MapWindowPoints(NULL, hWnd, (LPPOINT)(LPRECT) rcEdit, 2);

	HDC hDC = ::GetDC(hWnd);
	bool bFocus = (::GetFocus() == hWndEdit || ::GetFocus() == hWnd);
	::FrameRect(hDC, rcClient, GetBrush(bFocus ? c_crFieldFocus : c_crFieldBorder));
	::ExcludeClipRect(hDC, rcEdit.left, rcEdit.top, rcEdit.right, rcEdit.bottom);
	CRect rcInner = rcClient;
	rcInner.DeflateRect(1, 1);
	rcInner.right = cbi.rcButton.left;
	::FillRect(hDC, rcInner, GetBrush(c_crField));
	::ReleaseDC(hWnd, hDC);
}

void PaintCheck(HWND hWnd, HDC hDC)
{
	CRect rcClient;
	::GetClientRect(hWnd, rcClient);
	::FillRect(hDC, rcClient, GetBrush(UiColor(COLOR_BTNFACE)));

	DWORD dwStyle = ::GetWindowLong(hWnd, GWL_STYLE);
	UINT nType = dwStyle & BS_TYPEMASK;
	bool bRadio = (nType == BS_RADIOBUTTON || nType == BS_AUTORADIOBUTTON);
	LRESULT nState = ::SendMessage(hWnd, BM_GETSTATE, 0, 0);

	int nLook = !::IsWindowEnabled(hWnd) ? 4 : (nState & BST_PUSHED) != 0 ? 3 : (nState & BST_HOT) != 0 ? 2 : 1;
	int nCheck = (nState & 3);  // unchecked, checked, indeterminate
	int nPart = bRadio ? BP_RADIOBUTTON : BP_CHECKBOX;

	TextDC text(hWnd, hDC);
	TEXTMETRIC tm;
	::GetTextMetrics(hDC, &tm);

	HTHEME hTheme = XPOpenThemeData(hWnd, L"Button");
	SIZE szGlyph = { 13, 13 };
	if (hTheme != NULL)
		XPGetThemePartSize(hTheme, hDC, nPart, nCheck*4 + nLook, NULL, TS_DRAW, &szGlyph);

	CString strText = GetText(hWnd);
	UINT nFormat = DT_LEFT | GetPrefixFormat(hWnd)
			| ((dwStyle & BS_MULTILINE) != 0 ? DT_WORDBREAK : DT_SINGLELINE);
	CRect rcText = rcClient;
	rcText.left += szGlyph.cx + 4;
	CRect rcCalc = rcText;
	::DrawText(hDC, strText, -1, rcCalc, nFormat | DT_CALCRECT);

	int nOffset = (rcClient.Height() - rcCalc.Height()) / 2;
	if ((dwStyle & BS_VCENTER) == BS_TOP)
		nOffset = 0;
	else if ((dwStyle & BS_VCENTER) == BS_BOTTOM)
		nOffset = rcClient.Height() - rcCalc.Height();
	rcCalc.OffsetRect(0, nOffset);

	int nGlyphTop = (dwStyle & BS_VCENTER) == BS_TOP
			? rcCalc.top + (tm.tmHeight - szGlyph.cy) / 2
			: rcClient.top + (rcClient.Height() - szGlyph.cy) / 2;
	CRect rcGlyph(CPoint(0, max(0, nGlyphTop)), szGlyph);
	if (hTheme != NULL)
		XPCloseThemeData(hTheme);
	PaintGlyph(hDC, rcGlyph, bRadio, nCheck, nLook);

	::DrawText(hDC, strText, -1, rcCalc, nFormat);

	if (::GetFocus() == hWnd && !strText.IsEmpty()
			&& (::SendMessage(hWnd, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS) == 0)
	{
		rcCalc.InflateRect(1, 0);
		::SetBkColor(hDC, UiColor(COLOR_BTNFACE));
		::DrawFocusRect(hDC, rcCalc);
	}
}

void PaintGroup(HWND hWnd, HDC hDC)
{
	CRect rcFrame;
	::GetClientRect(hWnd, rcFrame);

	TextDC text(hWnd, hDC);
	TEXTMETRIC tm;
	::GetTextMetrics(hDC, &tm);

	CString strText = GetText(hWnd);
	CRect rcText(rcFrame.left + 9, rcFrame.top, rcFrame.right - 9, rcFrame.top + tm.tmHeight);
	UINT nFormat = DT_LEFT | DT_SINGLELINE | GetPrefixFormat(hWnd);
	::DrawText(hDC, strText, -1, rcText, nFormat | DT_CALCRECT);

	rcFrame.top += tm.tmHeight / 2;
	::FrameRect(hDC, rcFrame, GetBrush(c_crLine));

	if (!strText.IsEmpty())
	{
		CRect rcBack = rcText;
		rcBack.InflateRect(2, 0);
		::FillRect(hDC, rcBack, GetBrush(UiColor(COLOR_BTNFACE)));
		::DrawText(hDC, strText, -1, rcText, nFormat);
	}
}

bool IsTextStatic(HWND hWnd)
{
	UINT nType = ::GetWindowLong(hWnd, GWL_STYLE) & SS_TYPEMASK;
	return nType == SS_LEFT || nType == SS_CENTER || nType == SS_RIGHT;
}

// The system draws disabled text in a gray which is too dark here
void PaintDisabledStatic(HWND hWnd, HDC hDC)
{
	CRect rcClient;
	::GetClientRect(hWnd, rcClient);
	::FillRect(hDC, rcClient, GetBrush(UiColor(COLOR_BTNFACE)));

	DWORD dwStyle = ::GetWindowLong(hWnd, GWL_STYLE);
	UINT nType = dwStyle & SS_TYPEMASK;
	UINT nFormat = (nType == SS_CENTER ? DT_CENTER : nType == SS_RIGHT ? DT_RIGHT : DT_LEFT)
			| ((dwStyle & SS_CENTERIMAGE) != 0 ? DT_SINGLELINE | DT_VCENTER : DT_WORDBREAK | DT_EXPANDTABS)
			| ((dwStyle & SS_NOPREFIX) != 0 ? DT_NOPREFIX : GetPrefixFormat(hWnd));

	TextDC text(hWnd, hDC);
	::DrawText(hDC, GetText(hWnd), -1, rcClient, nFormat);
}

// Separators consist of the non-client edge, the client area or both
void PaintLine(HWND hWnd)
{
	CRect rcWindow;
	::GetWindowRect(hWnd, rcWindow);
	rcWindow.OffsetRect(-rcWindow.left, -rcWindow.top);

	HDC hDC = ::GetWindowDC(hWnd);
	::FillRect(hDC, rcWindow, GetBrush(UiColor(COLOR_BTNFACE)));
	if (rcWindow.Width() >= rcWindow.Height())
		rcWindow.bottom = rcWindow.top + 1;
	else
		rcWindow.right = rcWindow.left + 1;
	::FillRect(hDC, rcWindow, GetBrush(c_crLine));
	::ReleaseDC(hWnd, hDC);
}

void PaintFieldBorder(HWND hWnd, COLORREF crBack)
{
	bool bEdge = (::GetWindowLong(hWnd, GWL_EXSTYLE) & WS_EX_CLIENTEDGE) != 0;
	if (!bEdge && (::GetWindowLong(hWnd, GWL_STYLE) & WS_BORDER) == 0)
		return;

	CRect rcWindow;
	::GetWindowRect(hWnd, rcWindow);
	rcWindow.OffsetRect(-rcWindow.left, -rcWindow.top);

	HDC hDC = ::GetWindowDC(hWnd);
	::FrameRect(hDC, rcWindow, GetBrush(!::IsWindowEnabled(hWnd) ? c_crLine
			: ::GetFocus() == hWnd ? c_crFieldFocus : c_crFieldBorder));
	if (bEdge)
	{
		rcWindow.DeflateRect(1, 1);
		::FrameRect(hDC, rcWindow, GetBrush(crBack));
	}
	::ReleaseDC(hWnd, hDC);
}

void PaintArrow(HDC hDC, const CRect& rect, int dx, int dy, COLORREF color)
{
	int nSize = max(2, min(rect.Width(), rect.Height()) / 4);
	CPoint pt = rect.CenterPoint();
	for (int i = 0; i < nSize; ++i)
	{
		// The tip of the arrow is the shortest line
		int nPos = nSize / 2 - i;
		CRect rcLine = dy != 0
			? CRect(pt.x - i, pt.y + dy*nPos, pt.x + i + 1, pt.y + dy*nPos + 1)
			: CRect(pt.x + dx*nPos, pt.y - i, pt.x + dx*nPos + 1, pt.y + i + 1);
		::FillRect(hDC, rcLine, GetBrush(color));
	}
}

void PaintUpDown(HWND hWnd, HDC hDC)
{
	CRect rcClient;
	::GetClientRect(hWnd, rcClient);

	CPoint ptCursor;
	::GetCursorPos(&ptCursor);
	bool bOver = (::WindowFromPoint(ptCursor) == hWnd);
	::ScreenToClient(hWnd, &ptCursor);

	bool bHorz = (::GetWindowLong(hWnd, GWL_STYLE) & UDS_HORZ) != 0;
	bool bEnabled = !!::IsWindowEnabled(hWnd);
	bool bPressed = (::GetCapture() == hWnd);

	for (int i = 0; i < 2; ++i)
	{
		CRect rcButton = rcClient;
		if (bHorz)
			(i == 0 ? rcButton.right : rcButton.left) = rcClient.CenterPoint().x;
		else
			(i == 0 ? rcButton.bottom : rcButton.top) = rcClient.CenterPoint().y;

		COLORREF crBack = c_crField;
		if (bEnabled && bOver && rcButton.PtInRect(ptCursor))
			crBack = bPressed ? RGB(100, 100, 100) : RGB(80, 80, 80);
		::FillRect(hDC, rcButton, GetBrush(crBack));
		::FrameRect(hDC, rcButton, GetBrush(bEnabled ? c_crFieldBorder : c_crLine));

		int nDir = (i == 0 ? -1 : 1);
		PaintArrow(hDC, rcButton, bHorz ? nDir : 0, bHorz ? 0 : nDir,
				UiColor(bEnabled ? COLOR_WINDOWTEXT : COLOR_GRAYTEXT));
	}
}

void PaintTab(HWND hWnd, HDC hDC)
{
	CRect rcClient;
	::GetClientRect(hWnd, rcClient);
	::FillRect(hDC, rcClient, GetBrush(UiColor(COLOR_BTNFACE)));

	int nCount = TabCtrl_GetItemCount(hWnd);
	int nSel = TabCtrl_GetCurSel(hWnd);

	CRect rcItem;
	if (nCount == 0 || !TabCtrl_GetItemRect(hWnd, 0, rcItem))
		return;

	CRect rcPage = rcClient;
	TabCtrl_AdjustRect(hWnd, FALSE, rcPage);
	CRect rcFrame(rcClient.left, max(rcClient.top, rcPage.top - 3), rcClient.right, rcClient.bottom);
	::FrameRect(hDC, rcFrame, GetBrush(c_crLine));

	CPoint ptCursor;
	::GetCursorPos(&ptCursor);
	bool bOver = (::WindowFromPoint(ptCursor) == hWnd);
	::ScreenToClient(hWnd, &ptCursor);

	TextDC text(hWnd, hDC);
	for (int nPass = 0; nPass < 2; ++nPass)
	{
		// The selected tab overlaps its neighbors
		for (int i = 0; i < nCount; ++i)
		{
			bool bSelected = (i == nSel);
			if (bSelected != (nPass == 1) || !TabCtrl_GetItemRect(hWnd, i, rcItem))
				continue;

			TCHAR szText[256] = { 0 };
			TCITEM item = { 0 };
			item.mask = TCIF_TEXT;
			item.pszText = szText;
			item.cchTextMax = 255;
			TabCtrl_GetItem(hWnd, i, &item);

			bool bHot = bOver && rcItem.PtInRect(ptCursor);
			CRect rcTab = rcItem;
			if (bSelected)
				rcTab.InflateRect(rcItem.left > 2 ? 2 : 0, min(2, rcItem.top), 2, 0);
			rcTab.bottom = rcFrame.top + 1;

			::FillRect(hDC, rcTab, GetBrush(bSelected ? UiColor(COLOR_BTNFACE)
					: bHot ? RGB(62, 62, 62) : UiColor(COLOR_WINDOW)));
			::FrameRect(hDC, rcTab, GetBrush(c_crLine));
			if (bSelected)
			{
				// Open the frame towards the page
				CRect rcOpen(rcTab.left + 1, rcTab.bottom - 1, rcTab.right - 1, rcTab.bottom);
				::FillRect(hDC, rcOpen, GetBrush(UiColor(COLOR_BTNFACE)));
			}

			::DrawText(hDC, szText, -1, rcItem, DT_CENTER | DT_VCENTER | DT_SINGLELINE | GetPrefixFormat(hWnd));

			if (bSelected && ::GetFocus() == hWnd
					&& (::SendMessage(hWnd, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS) == 0)
			{
				CRect rcFocus = rcItem;
				rcFocus.DeflateRect(2, 2);
				::SetBkColor(hDC, UiColor(COLOR_BTNFACE));
				::DrawFocusRect(hDC, rcFocus);
			}
		}
	}
}

// ComboBoxEx draws its items with system colors
void DrawComboExItem(HWND hWnd, const DRAWITEMSTRUCT* pItem)
{
	bool bSelected = (pItem->itemState & ODS_SELECTED) != 0 && (pItem->itemState & ODS_COMBOBOXEDIT) == 0;
	::FillRect(pItem->hDC, &pItem->rcItem, GetBrush(bSelected ? UiColor(COLOR_HIGHLIGHT) : c_crField));
	if (pItem->itemID == (UINT) -1)
		return;

	TCHAR szText[1024] = { 0 };
	COMBOBOXEXITEM item = { 0 };
	item.mask = CBEIF_TEXT;
	item.iItem = pItem->itemID;
	item.pszText = szText;
	item.cchTextMax = 1023;
	::SendMessage(hWnd, CBEM_GETITEM, 0, (LPARAM) &item);

	TextDC text(hWnd, pItem->hDC);
	CRect rcText(pItem->rcItem);
	rcText.left += 3;
	::DrawText(pItem->hDC, szText, -1, rcText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
}

LRESULT OnCtlColor(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
	// Let the dialog choose its special text colors (links, grayed text)
	::DefSubclassProc(hWnd, message, wParam, lParam);

	HDC hDC = (HDC) wParam;
	COLORREF crText = ::GetTextColor(hDC);
	if (crText == ::GetSysColor(COLOR_WINDOWTEXT) || crText == ::GetSysColor(COLOR_BTNTEXT))
		::SetTextColor(hDC, UiColor(COLOR_WINDOWTEXT));

	bool bField = (message == WM_CTLCOLOREDIT || message == WM_CTLCOLORLISTBOX);
	COLORREF crBack = bField ? c_crField : UiColor(COLOR_BTNFACE);
	::SetBkColor(hDC, crBack);
	return (LRESULT) GetBrush(crBack);
}

bool IsCtlColor(UINT message)
{
	return message == WM_CTLCOLORDLG || message == WM_CTLCOLORSTATIC || message == WM_CTLCOLORBTN
			|| message == WM_CTLCOLOREDIT || message == WM_CTLCOLORLISTBOX;
}

typedef void (*PaintProc)(HWND, HDC);

LRESULT PaintBuffered(HWND hWnd, UINT message, WPARAM wParam, PaintProc pPaint)
{
	if (message == WM_PRINTCLIENT)
	{
		pPaint(hWnd, (HDC) wParam);
		return 0;
	}

	PAINTSTRUCT ps;
	HDC hDC = ::BeginPaint(hWnd, &ps);
	CRect rcClient;
	::GetClientRect(hWnd, rcClient);

	HDC hMemDC = ::CreateCompatibleDC(hDC);
	HBITMAP hBitmap = ::CreateCompatibleBitmap(hDC, max(1, rcClient.Width()), max(1, rcClient.Height()));
	HGDIOBJ hOldBitmap = ::SelectObject(hMemDC, hBitmap);
	pPaint(hWnd, hMemDC);
	::BitBlt(hDC, 0, 0, rcClient.Width(), rcClient.Height(), hMemDC, 0, 0, SRCCOPY);
	::SelectObject(hMemDC, hOldBitmap);
	::DeleteObject(hBitmap);
	::DeleteDC(hMemDC);

	::EndPaint(hWnd, &ps);
	return 0;
}

LRESULT CALLBACK ControlProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam,
		UINT_PTR nSubclass, DWORD_PTR nKind)
{
	if (message == WM_NCDESTROY)
	{
		::RemoveWindowSubclass(hWnd, ControlProc, nSubclass);
		return ::DefSubclassProc(hWnd, message, wParam, lParam);
	}
	if (!IsDarkMode())
		return ::DefSubclassProc(hWnd, message, wParam, lParam);

	bool bPaint = (message == WM_PAINT || message == WM_PRINTCLIENT);

	switch (nKind)
	{
	case KindCheck:
	case KindUpDown:
	case KindTab:
		if (bPaint)
			return PaintBuffered(hWnd, message, wParam,
					nKind == KindCheck ? PaintCheck : nKind == KindUpDown ? PaintUpDown : PaintTab);
		if (message == WM_ERASEBKGND)
			return 1;
		if (message == WM_ENABLE || message == WM_SETTEXT || message == WM_UPDATEUISTATE
				|| message == WM_SETFOCUS || message == WM_KILLFOCUS || message == WM_MOUSELEAVE
				|| message == BM_SETCHECK || message == BM_SETSTATE
				|| nKind != KindCheck && (message == WM_LBUTTONDOWN || message == WM_LBUTTONUP))
		{
			LRESULT lResult = ::DefSubclassProc(hWnd, message, wParam, lParam);
			::InvalidateRect(hWnd, NULL, FALSE);
			return lResult;
		}
		break;

	case KindGroup:
		if (message == WM_PRINTCLIENT)
		{
			PaintGroup(hWnd, (HDC) wParam);
			return 0;
		}
		if (message == WM_PAINT)
		{
			// Not buffered: the controls inside must not be painted over
			PAINTSTRUCT ps;
			PaintGroup(hWnd, ::BeginPaint(hWnd, &ps));
			::EndPaint(hWnd, &ps);
			return 0;
		}
		break;

	case KindStatic:
		if (bPaint && !::IsWindowEnabled(hWnd))
			return PaintBuffered(hWnd, message, wParam, PaintDisabledStatic);
		break;

	case KindLine:
		if (message == WM_NCPAINT || message == WM_PAINT)
		{
			if (message == WM_PAINT)
				::ValidateRect(hWnd, NULL);
			PaintLine(hWnd);
			return 0;
		}
		break;

	case KindField:
	case KindList:
		if (message == WM_NCPAINT)
		{
			LRESULT lResult = ::DefSubclassProc(hWnd, message, wParam, lParam);
			bool bGray = !::IsWindowEnabled(hWnd) || nKind == KindField && IsClass(hWnd, _T("Edit"))
					&& (::GetWindowLong(hWnd, GWL_STYLE) & ES_READONLY) != 0;
			PaintFieldBorder(hWnd, nKind == KindList ? UiColor(COLOR_WINDOW)
					: bGray ? UiColor(COLOR_BTNFACE) : c_crField);
			return lResult;
		}
		if (message == WM_SETFOCUS || message == WM_KILLFOCUS || message == WM_ENABLE)
		{
			LRESULT lResult = ::DefSubclassProc(hWnd, message, wParam, lParam);
			::RedrawWindow(hWnd, NULL, NULL, RDW_INVALIDATE | RDW_FRAME);
			return lResult;
		}
		if (nKind == KindList && message == WM_NOTIFY)
		{
			// The dark theme of the column headers has black text
			NMCUSTOMDRAW* pDraw = (NMCUSTOMDRAW*) lParam;
			if (pDraw->hdr.code == NM_CUSTOMDRAW && pDraw->hdr.hwndFrom == ListView_GetHeader(hWnd))
			{
				if (pDraw->dwDrawStage == CDDS_PREPAINT)
					return CDRF_NOTIFYITEMDRAW;
				if (pDraw->dwDrawStage == CDDS_ITEMPREPAINT)
					::SetTextColor(pDraw->hdc, UiColor(COLOR_WINDOWTEXT));
				return CDRF_DODEFAULT;
			}
		}
		break;

	case KindCombo:
		if ((message == WM_PAINT || message == WM_SETFOCUS || message == WM_KILLFOCUS
				|| message == WM_MOUSELEAVE) && IsClass(::GetParent(hWnd), _T("ComboBoxEx32")))
		{
			LRESULT lResult = ::DefSubclassProc(hWnd, message, wParam, lParam);
			PaintComboExFrame(hWnd);
			return lResult;
		}
		if (IsCtlColor(message))
			return OnCtlColor(hWnd, message, wParam, lParam);
		break;

	case KindComboEx:
		if (message == WM_DRAWITEM)
		{
			DrawComboExItem(hWnd, (DRAWITEMSTRUCT*) lParam);
			return TRUE;
		}
		if (IsCtlColor(message))
			return OnCtlColor(hWnd, message, wParam, lParam);
		break;
	}

	return ::DefSubclassProc(hWnd, message, wParam, lParam);
}

void ApplyToControl(HWND hWnd)
{
	bool bDark = IsDarkMode();
	DWORD_PTR nOldKind = 0;
	bool bWasDark = !!::GetWindowSubclass(hWnd, ControlProc, c_nControlSubclass, &nOldKind);
	if (!bDark && !bWasDark)
		return;

	DWORD dwStyle = ::GetWindowLong(hWnd, GWL_STYLE);
	ControlKind nKind = KindNone;
	LPCWSTR pszTheme = (dwStyle & (WS_VSCROLL | WS_HSCROLL)) != 0 ? L"DarkMode_Explorer" : NULL;

	if (IsClass(hWnd, _T("Button")))
	{
		pszTheme = L"DarkMode_Explorer";
		UINT nType = dwStyle & BS_TYPEMASK;
		if (nType == BS_GROUPBOX)
			nKind = KindGroup;
		else if ((dwStyle & BS_PUSHLIKE) == 0 && (nType == BS_CHECKBOX || nType == BS_AUTOCHECKBOX
				|| nType == BS_3STATE || nType == BS_AUTO3STATE
				|| nType == BS_RADIOBUTTON || nType == BS_AUTORADIOBUTTON))
			nKind = KindCheck;
	}
	else if (IsClass(hWnd, _T("Static")))
	{
		CRect rcWindow;
		::GetWindowRect(hWnd, rcWindow);
		UINT nType = dwStyle & SS_TYPEMASK;
		if ((nType == SS_ETCHEDHORZ || nType == SS_ETCHEDVERT || nType == SS_GRAYFRAME)
				&& min(rcWindow.Width(), rcWindow.Height()) <= 5)
			nKind = KindLine;
		else if (IsTextStatic(hWnd))
			nKind = KindStatic;
	}
	else if (IsClass(hWnd, _T("Edit")) || IsClass(hWnd, _T("ListBox")))
	{
		pszTheme = L"DarkMode_Explorer";
		nKind = KindField;
	}
	else if (IsClass(hWnd, _T("ComboBox")))
	{
		pszTheme = L"DarkMode_CFD";
		nKind = KindCombo;

		COMBOBOXINFO cbi = { sizeof(cbi) };
		if (::GetComboBoxInfo(hWnd, &cbi) && cbi.hwndList != NULL)
			SetWindowDarkTheme(cbi.hwndList, L"DarkMode_Explorer");
	}
	else if (IsClass(hWnd, _T("ComboBoxEx32")))
		nKind = KindComboEx;
	else if (IsClass(hWnd, _T("msctls_updown32")))
		nKind = KindUpDown;
	else if (IsClass(hWnd, _T("SysTabControl32")))
		nKind = KindTab;
	else if (IsClass(hWnd, _T("SysHeader32")))
		pszTheme = L"DarkMode_ItemsView";
	else if (IsClass(hWnd, _T("SysListView32")))
	{
		pszTheme = L"DarkMode_Explorer";
		nKind = KindList;
	}
	else if (IsClass(hWnd, _T("SysTreeView32")))
	{
		pszTheme = L"DarkMode_Explorer";
		nKind = KindField;
	}
	else if (IsClass(hWnd, _T("msctls_progress32")))
		pszTheme = L"";

	if (bDark)
		::SetWindowSubclass(hWnd, ControlProc, c_nControlSubclass, nKind);
	else
		::RemoveWindowSubclass(hWnd, ControlProc, c_nControlSubclass);

	if (pszTheme != NULL)
		SetWindowDarkTheme(hWnd, pszTheme);

	if (nKind == KindList)
	{
		ListView_SetBkColor(hWnd, UiColor(COLOR_WINDOW));
		ListView_SetTextBkColor(hWnd, UiColor(COLOR_WINDOW));
		ListView_SetTextColor(hWnd, UiColor(COLOR_WINDOWTEXT));
	}
	else if (IsClass(hWnd, _T("SysTreeView32")))
	{
		TreeView_SetBkColor(hWnd, bDark ? c_crField : (COLORREF) -1);
		TreeView_SetTextColor(hWnd, bDark ? UiColor(COLOR_WINDOWTEXT) : (COLORREF) -1);
	}
	else if (IsClass(hWnd, _T("msctls_progress32")))
	{
		::SendMessage(hWnd, PBM_SETBKCOLOR, 0, bDark ? c_crField : CLR_DEFAULT);
		::SendMessage(hWnd, PBM_SETBARCOLOR, 0, bDark ? RGB(60, 140, 210) : CLR_DEFAULT);
	}
}

BOOL CALLBACK ApplyToDialogChild(HWND hWnd, LPARAM lParam)
{
	if (IsClass(hWnd, _T("#32770")))
		ApplyDarkDialog(hWnd);
	else
		ApplyToControl(hWnd);
	return true;
}

// The file dialogs of Windows follow the dark mode of the process
BOOL CALLBACK FindShellView(HWND hWnd, LPARAM lParam)
{
	if (!IsClass(hWnd, _T("DUIViewWndClassName")) && !IsClass(hWnd, _T("DirectUIHWND")))
		return true;

	*(bool*) lParam = true;
	return false;
}

BOOL CALLBACK FindOtherControl(HWND hWnd, LPARAM lParam)
{
	if (IsClass(hWnd, _T("Static")) || IsClass(hWnd, _T("Button")) || IsClass(hWnd, _T("Edit")))
		return true;

	*(bool*) lParam = true;
	return false;
}

bool IsMessageBox(HWND hWnd)
{
	// CDjViewApp::MBHookProc may have already attached its window object
	CWnd* pWnd = CWnd::FromHandlePermanent(hWnd);
	if (pWnd != NULL && (pWnd->IsKindOf(RUNTIME_CLASS(CDialog)) || pWnd->IsKindOf(RUNTIME_CLASS(CPropertySheet)))
			|| ::GetDlgItem(hWnd, 0xFFFF) == NULL)
		return false;

	bool bOther = false;
	::EnumChildWindows(hWnd, FindOtherControl, (LPARAM) &bOther);
	return !bOther;
}

LRESULT CALLBACK DialogProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam,
		UINT_PTR nSubclass, DWORD_PTR bMessageBox)
{
	if (message == WM_NCDESTROY)
	{
		::RemoveWindowSubclass(hWnd, DialogProc, nSubclass);
		return ::DefSubclassProc(hWnd, message, wParam, lParam);
	}
	if (!IsDarkMode())
		return ::DefSubclassProc(hWnd, message, wParam, lParam);

	if (IsCtlColor(message))
		return OnCtlColor(hWnd, message, wParam, lParam);

	if (message == WM_ERASEBKGND)
	{
		CRect rcClient;
		::GetClientRect(hWnd, rcClient);
		::FillRect((HDC) wParam, rcClient, GetBrush(UiColor(COLOR_BTNFACE)));
		return 1;
	}

	if (message == WM_PAINT && bMessageBox)
	{
		// The message box would paint its own white and gray areas
		PAINTSTRUCT ps;
		::BeginPaint(hWnd, &ps);
		::EndPaint(hWnd, &ps);
		return 0;
	}

	if (message == WM_PARENTNOTIFY && LOWORD(wParam) == WM_CREATE)
	{
		LRESULT lResult = ::DefSubclassProc(hWnd, message, wParam, lParam);
		ApplyToDialogChild((HWND) lParam, 0);
		return lResult;
	}

	if (message == WM_NOTIFY)
	{
		NMCUSTOMDRAW* pDraw = (NMCUSTOMDRAW*) lParam;
		if (pDraw->hdr.code == NM_CUSTOMDRAW && IsClass(pDraw->hdr.hwndFrom, _T("msctls_trackbar32")))
		{
			if (pDraw->dwDrawStage == CDDS_PREPAINT)
				return CDRF_NOTIFYITEMDRAW;
			if (pDraw->dwDrawStage == CDDS_ITEMPREPAINT && pDraw->dwItemSpec == TBCD_CHANNEL)
			{
				::FillRect(pDraw->hdc, &pDraw->rc, GetBrush(RGB(100, 100, 100)));
				return CDRF_SKIPDEFAULT;
			}
			return CDRF_DODEFAULT;
		}
	}

	return ::DefSubclassProc(hWnd, message, wParam, lParam);
}

LRESULT CALLBACK InitDialogHook(int nCode, WPARAM wParam, LPARAM lParam)
{
	if (nCode == HC_ACTION && IsDarkMode() && s_nSuspended == 0)
	{
		// This hook is called after the message has been processed
		CWPRETSTRUCT* pMessage = (CWPRETSTRUCT*) lParam;
		if (pMessage->message == WM_INITDIALOG && IsClass(pMessage->hwnd, _T("#32770")))
			ApplyDarkDialog(pMessage->hwnd);
	}

	return ::CallNextHookEx(s_hHook, nCode, wParam, lParam);
}

} // namespace

void InstallDarkDialogHook()
{
	if (s_hHook == NULL)
		s_hHook = ::SetWindowsHookEx(WH_CALLWNDPROCRET, InitDialogHook, NULL, ::GetCurrentThreadId());
}

void ApplyDarkDialog(HWND hWnd)
{
	DWORD_PTR nData = 0;
	bool bWasDark = !!::GetWindowSubclass(hWnd, DialogProc, c_nDialogSubclass, &nData);
	if (!IsDarkMode() && !bWasDark)
		return;

	bool bShellView = false;
	::EnumChildWindows(hWnd, FindShellView, (LPARAM) &bShellView);
	if (bShellView)
		return;

	if ((::GetWindowLong(hWnd, GWL_STYLE) & WS_CHILD) == 0)
		ApplyDarkTheme(hWnd);  // Title bar

	if (IsDarkMode() && !bWasDark)
		::SetWindowSubclass(hWnd, DialogProc, c_nDialogSubclass, IsMessageBox(hWnd));

	::EnumChildWindows(hWnd, ApplyToDialogChild, 0);

	if (!IsDarkMode())
		::RemoveWindowSubclass(hWnd, DialogProc, c_nDialogSubclass);
}

CSuspendDarkDialogs::CSuspendDarkDialogs()
{
	++s_nSuspended;
}

CSuspendDarkDialogs::~CSuspendDarkDialogs()
{
	--s_nSuspended;
}
