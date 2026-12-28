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
#include "BookmarkDlg.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif


// CBookmarkDlg dialog

IMPLEMENT_DYNAMIC(CBookmarkDlg, CMyDialog)

CBookmarkDlg::CBookmarkDlg(UINT nTitle, CWnd* pParent)
	: CMyDialog(CBookmarkDlg::IDD, pParent), m_nTitle(nTitle), m_nPage(-1), m_nOldPage(-1), m_nPageCount(0)
{
}

void CBookmarkDlg::EnablePage(int nPage, int nPageCount)
{
	m_nPage = m_nOldPage = (nPage >= 0 && nPage < nPageCount ? nPage : -1);
	m_nPageCount = nPageCount;
}

CBookmarkDlg::~CBookmarkDlg()
{
}

void CBookmarkDlg::DoDataExchange(CDataExchange* pDX)
{
	CMyDialog::DoDataExchange(pDX);
	DDX_Text(pDX, IDC_BOOKMARK_TITLE, m_strTitle);
}


BEGIN_MESSAGE_MAP(CBookmarkDlg, CMyDialog)
END_MESSAGE_MAP()


// CBookmarkDlg message handlers

BOOL CBookmarkDlg::OnInitDialog()
{
	CMyDialog::OnInitDialog();
	
	SetWindowText(LoadString(m_nTitle));

	if (m_nPageCount > 0)
	{
		if (m_nPage != -1)
			SetDlgItemInt(IDC_PAGE, m_nPage + 1, false);
		SetDlgItemText(IDC_PAGE_COUNT, FormatString(IDS_OF_PAGE_COUNT, m_nPageCount));
		return true;
	}

	// Remove the row with the page
	static const UINT nHide[] = { IDC_PAGE_LABEL, IDC_PAGE, IDC_PAGE_COUNT };
	for (int i = 0; i < 3; ++i)
	{
		GetDlgItem(nHide[i])->ShowWindow(SW_HIDE);
		GetDlgItem(nHide[i])->EnableWindow(false);
	}

	CRect rcPage, rcButton, rcWindow;
	GetDlgItem(IDC_PAGE)->GetWindowRect(rcPage);
	GetDlgItem(IDOK)->GetWindowRect(rcButton);
	int nShift = rcButton.top - rcPage.top;
	static const UINT nButtons[] = { IDOK, IDCANCEL };
	for (int i = 0; i < 2; ++i)
	{
		GetDlgItem(nButtons[i])->GetWindowRect(rcButton);
		ScreenToClient(rcButton);
		GetDlgItem(nButtons[i])->SetWindowPos(NULL, rcButton.left, rcButton.top - nShift, 0, 0,
				SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
	}
	GetWindowRect(rcWindow);
	SetWindowPos(NULL, 0, 0, rcWindow.Width(), rcWindow.Height() - nShift,
			SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);

	return true;
}

void CBookmarkDlg::OnOK()
{
	if (m_nPageCount > 0)
	{
		CString strPage;
		GetDlgItemText(IDC_PAGE, strPage);
		strPage.Trim();

		int nPage = -1;
		if (!(strPage.IsEmpty() && m_nOldPage == -1) && !ParsePageNumber(strPage, m_nPageCount, nPage))
		{
			AfxMessageBox(FormatString(IDS_INVALID_PAGE_NUMBER, m_nPageCount), MB_ICONEXCLAMATION | MB_OK);
			CEdit* pEdit = (CEdit*) GetDlgItem(IDC_PAGE);
			pEdit->SetFocus();
			pEdit->SetSel(0, -1);
			return;
		}
		m_nPage = nPage;
	}

	CMyDialog::OnOK();
}
