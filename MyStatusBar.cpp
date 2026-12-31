//	WinDjView
//	Copyright (C) 2004-2012 Andrew Zhezherun
//
//	This program is free software; you can redistribute it and/or modify
//	it under the terms of the GNU General Public License as published by
//	the Free Software Foundation; either version 2 of the License, or
//	(at your option) any later version.
//
//	This program is distributed in the hope that it will be useful,
//	but WITHOUT ANY WARRANTY; without even the implied warranty of
//	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//	GNU General Public License for more details.
//
//	You should have received a copy of the GNU General Public License along
//	with this program; if not, write to the Free Software Foundation, Inc.,
//	51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.
//	http://www.gnu.org/copyleft/gpl.html

#include "stdafx.h"
#include "resource.h"
#include "MyStatusBar.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif


// CMyStatusBar

IMPLEMENT_DYNAMIC(CMyStatusBar, CStatusBar)
CMyStatusBar::CMyStatusBar()
{
}

CMyStatusBar::~CMyStatusBar()
{
}


BEGIN_MESSAGE_MAP(CMyStatusBar, CStatusBar)
	ON_MESSAGE(WM_SETTEXT, OnSetText)
	ON_WM_PAINT()
	ON_WM_LBUTTONUP()
	ON_WM_SETCURSOR()
	ON_WM_NCPAINT()
	ON_WM_ERASEBKGND()
END_MESSAGE_MAP()


// CMyStatusBar message handlers

LRESULT CMyStatusBar::OnSetText(WPARAM wParam, LPARAM lParam)
{
	ASSERT_VALID(this);
	ASSERT(::IsWindow(m_hWnd));

	m_strHilightMsg = _T("");
	LRESULT result = CStatusBar::OnSetText((LPCTSTR)lParam);
	GetStatusBarCtrl().SetText((LPCTSTR)lParam, 0, SBT_NOBORDERS);

	return result;
}

void CMyStatusBar::SetHilightMessage(LPCTSTR pszMessage)
{
	m_strHilightMsg = pszMessage;

	GetStatusBarCtrl().SetText(LPCTSTR(0x1234), 0, SBT_NOBORDERS | SBT_OWNERDRAW);
}

void CMyStatusBar::DrawItem(LPDRAWITEMSTRUCT lpDrawItem)
{
	if (lpDrawItem->itemData != (ULONG)0x1234)
		return;

	CRect rcItem;
	GetItemRect(0, &rcItem);

	rcItem.InflateRect(0, 1, 0, 0);

	CDC dc;
	dc.Attach(lpDrawItem->hDC);

	CBrush brush(::UiColor(COLOR_HIGHLIGHT));
	CBrush* pOldBrush = dc.SelectObject(&brush);
	dc.Rectangle(&rcItem);

	rcItem.DeflateRect(8, 0, 5, 0);

	COLORREF crTextColor = dc.SetTextColor(::UiColor(COLOR_HIGHLIGHTTEXT));
	dc.SetBkMode(TRANSPARENT);
	dc.DrawText(m_strHilightMsg, &rcItem, DT_SINGLELINE | DT_VCENTER | DT_LEFT);

	dc.SetTextColor(crTextColor);
	dc.SelectObject(pOldBrush);

	dc.Detach();
}

bool CMyStatusBar::IsOverUpdate(CPoint point)
{
	CRect rcItem;
	int nPane = CommandToIndex(ID_INDICATOR_UPDATE);
	if (nPane == -1 || (GetPaneStyle(nPane) & SBPS_DISABLED) != 0)
		return false;
	GetItemRect(nPane, rcItem);
	return rcItem.PtInRect(point) != 0;
}

void CMyStatusBar::OnLButtonUp(UINT nFlags, CPoint point)
{
	// The window can be closed after this command, so do not wait for it here
	if (IsOverUpdate(point))
		GetParentFrame()->PostMessage(WM_COMMAND, ID_UPDATE_INSTALL);

	CStatusBar::OnLButtonUp(nFlags, point);
}

BOOL CMyStatusBar::OnSetCursor(CWnd* pWnd, UINT nHitTest, UINT message)
{
	CPoint ptCursor;
	::GetCursorPos(&ptCursor);
	ScreenToClient(&ptCursor);
	if (nHitTest == HTCLIENT && IsOverUpdate(ptCursor))
	{
		::SetCursor(::LoadCursor(NULL, IDC_HAND));
		return true;
	}
	return CStatusBar::OnSetCursor(pWnd, nHitTest, message);
}

void CMyStatusBar::OnPaint()
{
	if (!IsDarkMode())
	{
		Default();
		return;
	}

	CPaintDC dc(this);

	CRect rcClient;
	GetClientRect(rcClient);
	dc.FillSolidRect(rcClient, ::UiColor(COLOR_BTNFACE));
	dc.FillSolidRect(0, 0, rcClient.right, 1, ::UiColor(COLOR_BTNSHADOW));

	CFont* pOldFont = dc.SelectObject(GetFont());
	dc.SetBkMode(TRANSPARENT);

	for (int nPane = 0; nPane < m_nCount; ++nPane)
	{
		UINT nID, nStyle;
		int cxWidth;
		GetPaneInfo(nPane, nID, nStyle, cxWidth);

		CRect rcItem;
		GetItemRect(nPane, rcItem);
		if (rcItem.Width() <= 0 || (nStyle & SBPS_DISABLED) != 0)
			continue;

		int nType = 0;
		GetStatusBarCtrl().GetTextLength(nPane, &nType);
		bool bHilight = (nPane == 0 && (nType & SBT_OWNERDRAW) != 0);

		CString strText = bHilight ? m_strHilightMsg : GetPaneText(nPane);
		if (bHilight)
			dc.FillSolidRect(rcItem, ::UiColor(COLOR_HIGHLIGHT));
		else if (nPane > 0)
			dc.FillSolidRect(rcItem.left, rcItem.top + 2, 1, rcItem.Height() - 4, ::UiColor(COLOR_BTNSHADOW));

		dc.SetTextColor(::UiColor(bHilight ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT));
		rcItem.DeflateRect(bHilight ? 8 : 4, 0, 2, 0);
		dc.DrawText(strText, rcItem, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
	}

	dc.SelectObject(pOldFont);
}

void CMyStatusBar::OnNcPaint()
{
	if (!IsDarkMode())
	{
		Default();
		return;
	}

	CWindowDC dc(this);

	CRect rcWindow, rcClient;
	GetWindowRect(rcWindow);
	GetClientRect(rcClient);
	ClientToScreen(rcClient);
	rcClient.OffsetRect(-rcWindow.TopLeft());
	rcWindow.OffsetRect(-rcWindow.TopLeft());

	dc.ExcludeClipRect(rcClient);
	dc.FillSolidRect(rcWindow, ::UiColor(COLOR_BTNFACE));
}

BOOL CMyStatusBar::OnEraseBkgnd(CDC* pDC)
{
	if (IsDarkMode())
		return true;

	return CStatusBar::OnEraseBkgnd(pDC);
}
