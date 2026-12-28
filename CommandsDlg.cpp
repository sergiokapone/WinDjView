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
#include "WinDjView.h"
#include "CommandsDlg.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif


// CCommandsDlg dialog

IMPLEMENT_DYNAMIC(CCommandsDlg, CMyDialog)

CCommandsDlg::CCommandsDlg(const vector<CommandItem>& items, CWnd* pParent)
	: CMyDialog(CCommandsDlg::IDD, pParent), m_nCommand(0), m_items(items), m_szClient(0, 0), m_szMin(0, 0)
{
}

void CCommandsDlg::DoDataExchange(CDataExchange* pDX)
{
	CMyDialog::DoDataExchange(pDX);
	DDX_Control(pDX, IDC_COMMANDS_LIST, m_list);
}


BEGIN_MESSAGE_MAP(CCommandsDlg, CMyDialog)
	ON_EN_CHANGE(IDC_COMMANDS_QUERY, OnChangeQuery)
	ON_NOTIFY(LVN_ITEMCHANGED, IDC_COMMANDS_LIST, OnItemChanged)
	ON_NOTIFY(NM_DBLCLK, IDC_COMMANDS_LIST, OnItemDblClk)
	ON_NOTIFY(NM_CUSTOMDRAW, IDC_COMMANDS_LIST, OnCustomDraw)
	ON_WM_SIZE()
	ON_WM_GETMINMAXINFO()
END_MESSAGE_MAP()


// CCommandsDlg message handlers

BOOL CCommandsDlg::OnInitDialog()
{
	CMyDialog::OnInitDialog();

	// No icon in the caption
	ModifyStyleEx(0, WS_EX_DLGMODALFRAME, SWP_FRAMECHANGED);

	CRect rcWindow, rcClient;
	GetWindowRect(rcWindow);
	GetClientRect(rcClient);
	m_szMin = CSize(rcWindow.Width()*2/3, rcWindow.Height()*2/3);
	m_szClient = rcClient.Size();

	GetDlgItem(IDC_COMMANDS_QUERY)->SendMessage(EM_SETCUEBANNER, true,
			(LPARAM) (LPCWSTR) LoadString(IDS_COMMANDS_SEARCH));

	m_list.SetExtendedStyle(LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
	static const UINT nColumns[] = { IDS_COMMANDS_NAME, IDS_COMMANDS_KEYS, IDS_COMMANDS_SECTION };
	for (int i = 0; i < 3; ++i)
		m_list.InsertColumn(i, LoadString(nColumns[i]));
	UpdateList();
	ResizeColumns();

	return true;
}

void CCommandsDlg::UpdateList()
{
	CString strQuery;
	GetDlgItemText(IDC_COMMANDS_QUERY, strQuery);
	FindCommands(m_items, strQuery, m_found);

	m_list.SetRedraw(false);
	m_list.DeleteAllItems();
	for (int i = 0; i < static_cast<int>(m_found.size()); ++i)
	{
		const CommandItem& item = m_items[m_found[i]];
		m_list.InsertItem(i, item.bChecked ? L"\x2713 " + item.strName : item.strName);
		m_list.SetItemText(i, 1, item.strKeys);
		m_list.SetItemText(i, 2, item.strSection);
	}
	if (!m_found.empty())
	{
		m_list.SetItemState(0, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
		m_list.EnsureVisible(0, false);
	}
	m_list.SetRedraw(true);
	UpdateSelection();
}

const CommandItem* CCommandsDlg::GetSelected()
{
	int nItem = m_list.GetNextItem(-1, LVNI_SELECTED);
	return nItem >= 0 && nItem < static_cast<int>(m_found.size()) ? &m_items[m_found[nItem]] : NULL;
}

void CCommandsDlg::UpdateSelection()
{
	const CommandItem* pItem = GetSelected();
	CString strHint;
	if (m_found.empty())
		strHint = LoadString(IDS_COMMANDS_NOT_FOUND);
	else if (pItem != NULL)
	{
		strHint = pItem->strHint;
		if (!pItem->bEnabled)
			strHint = LoadString(IDS_COMMANDS_DISABLED) + (strHint.IsEmpty() ? _T("") : _T(" ") + strHint);
	}
	SetDlgItemText(IDC_COMMANDS_HINT, strHint);
	GetDlgItem(IDOK)->EnableWindow(pItem != NULL && pItem->nID != 0 && pItem->bEnabled);
}

void CCommandsDlg::OnChangeQuery()
{
	UpdateList();
}

void CCommandsDlg::OnItemChanged(NMHDR* pNMHDR, LRESULT* pResult)
{
	NMLISTVIEW* pInfo = reinterpret_cast<NMLISTVIEW*>(pNMHDR);
	if ((pInfo->uChanged & LVIF_STATE) != 0 && (pInfo->uNewState & LVIS_SELECTED) != 0)
		UpdateSelection();
	*pResult = 0;
}

void CCommandsDlg::OnItemDblClk(NMHDR* pNMHDR, LRESULT* pResult)
{
	if (reinterpret_cast<NMITEMACTIVATE*>(pNMHDR)->iItem != -1)
		OnOK();
	*pResult = 0;
}

void CCommandsDlg::OnCustomDraw(NMHDR* pNMHDR, LRESULT* pResult)
{
	NMLVCUSTOMDRAW* pDraw = reinterpret_cast<NMLVCUSTOMDRAW*>(pNMHDR);
	*pResult = CDRF_DODEFAULT;
	if (pDraw->nmcd.dwDrawStage == CDDS_PREPAINT)
	{
		*pResult = CDRF_NOTIFYITEMDRAW;
	}
	else if (pDraw->nmcd.dwDrawStage == CDDS_ITEMPREPAINT && pDraw->nmcd.dwItemSpec < m_found.size())
	{
		int nItem = static_cast<int>(pDraw->nmcd.dwItemSpec);
		bool bEnabled = m_items[m_found[nItem]].bEnabled;
		if (!bEnabled)
			pDraw->clrText = RGB(128, 128, 128);

		// The focus is in the search field, but the selection should be visible
		if (m_list.GetItemState(nItem, LVIS_SELECTED) != 0)
		{
			pDraw->nmcd.uItemState &= ~(CDIS_SELECTED | CDIS_FOCUS);
			pDraw->clrTextBk = ::GetSysColor(COLOR_HIGHLIGHT);
			pDraw->clrText = (bEnabled ? ::GetSysColor(COLOR_HIGHLIGHTTEXT) : RGB(200, 200, 200));
		}
	}
}

BOOL CCommandsDlg::PreTranslateMessage(MSG* pMsg)
{
	// The list is moved from the search field
	if (pMsg->message == WM_KEYDOWN && pMsg->hwnd == GetDlgItem(IDC_COMMANDS_QUERY)->m_hWnd
			&& (pMsg->wParam == VK_UP || pMsg->wParam == VK_DOWN || pMsg->wParam == VK_PRIOR || pMsg->wParam == VK_NEXT))
	{
		m_list.SendMessage(WM_KEYDOWN, pMsg->wParam, pMsg->lParam);
		return true;
	}

	return CMyDialog::PreTranslateMessage(pMsg);
}

void CCommandsDlg::OnOK()
{
	const CommandItem* pItem = GetSelected();
	if (pItem == NULL || pItem->nID == 0 || !pItem->bEnabled)
	{
		::MessageBeep(MB_OK);
		return;
	}

	m_nCommand = pItem->nID;
	CMyDialog::OnOK();
}

void CCommandsDlg::MoveControl(UINT nID, int dx, int dy, int dcx, int dcy)
{
	CWnd* pWnd = GetDlgItem(nID);
	CRect rect;
	pWnd->GetWindowRect(rect);
	ScreenToClient(rect);
	pWnd->SetWindowPos(NULL, rect.left + dx, rect.top + dy, rect.Width() + dcx, rect.Height() + dcy,
			SWP_NOZORDER | SWP_NOACTIVATE);
}

void CCommandsDlg::ResizeColumns()
{
	CRect rect;
	m_list.GetWindowRect(rect);
	int nWidth = rect.Width() - ::GetSystemMetrics(SM_CXVSCROLL) - 2*::GetSystemMetrics(SM_CXEDGE);
	int nName = nWidth*39/100, nKeys = nWidth*37/100;
	m_list.SetColumnWidth(0, nName);
	m_list.SetColumnWidth(1, nKeys);
	m_list.SetColumnWidth(2, nWidth - nName - nKeys);
}

void CCommandsDlg::OnSize(UINT nType, int cx, int cy)
{
	CMyDialog::OnSize(nType, cx, cy);
	if (nType == SIZE_MINIMIZED || m_szClient.cx == 0)
		return;

	int dx = cx - m_szClient.cx, dy = cy - m_szClient.cy;
	m_szClient = CSize(cx, cy);
	MoveControl(IDC_COMMANDS_QUERY, 0, 0, dx, 0);
	MoveControl(IDC_COMMANDS_LIST, 0, 0, dx, dy);
	MoveControl(IDC_COMMANDS_HINT, 0, dy, dx, 0);
	MoveControl(IDOK, dx, dy, 0, 0);
	MoveControl(IDCANCEL, dx, dy, 0, 0);
	ResizeColumns();
	Invalidate();
}

void CCommandsDlg::OnGetMinMaxInfo(MINMAXINFO* pInfo)
{
	if (m_szMin.cx != 0)
		pInfo->ptMinTrackSize = CPoint(m_szMin.cx, m_szMin.cy);
}
