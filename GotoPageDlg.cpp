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
#include "GotoPageDlg.h"
#include "MyGdiPlus.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif


// CGotoPageDlg dialog

IMPLEMENT_DYNAMIC(CGotoPageDlg, CMyDialog)

CGotoPageDlg::CGotoPageDlg(int nPage, int nPageCount, CWnd* pParent)
	: CMyDialog(CGotoPageDlg::IDD, pParent), m_nPage(nPage + 1), m_nPageCount(nPageCount)
{
	m_edtPage.SetInteger();
}

CGotoPageDlg::~CGotoPageDlg()
{
}

void CGotoPageDlg::DoDataExchange(CDataExchange* pDX)
{
	CMyDialog::DoDataExchange(pDX);
	DDX_Control(pDX, IDC_PAGE, m_edtPage);
	DDX_Text(pDX, IDC_PAGE, m_nPage);

	if (!pDX->m_bSaveAndValidate)
	{
		CString strPageCount = FormatString(IDS_OF_PAGE_COUNT, m_nPageCount);
		DDX_Text(pDX, IDC_PAGE_COUNT, strPageCount);
	}
}


BEGIN_MESSAGE_MAP(CGotoPageDlg, CMyDialog)
	ON_NOTIFY(UDN_DELTAPOS, IDC_SPIN_PAGE, OnPageUpDown)
	ON_EN_KILLFOCUS(IDC_PAGE, OnUpdateDialogData)
END_MESSAGE_MAP()


// CGotoPageDlg message handlers

void CGotoPageDlg::OnPageUpDown(NMHDR* pNMHDR, LRESULT* pResult)
{
	UpdateData();

	LPNMUPDOWN pNMUpDown = reinterpret_cast<LPNMUPDOWN>(pNMHDR);

	if (pNMUpDown->iDelta < 0)
		++m_nPage;
	else
		--m_nPage;

	if (m_nPage < 1)
		m_nPage = 1;
	else if (m_nPage > m_nPageCount)
		m_nPage = m_nPageCount;

	UpdateData(false);

	*pResult = 0;
}

void CGotoPageDlg::OnUpdateDialogData()
{
	UpdateData();

	if (m_nPage < 1)
		m_nPage = 1;
	else if (m_nPage > m_nPageCount)
		m_nPage = m_nPageCount;

	UpdateData(false);
}

void CGotoPageDlg::OnOK()
{
	OnUpdateDialogData();

	CMyDialog::OnOK();
}


// CSavePagesDlg dialog

IMPLEMENT_DYNAMIC(CSavePagesDlg, CMyDialog)

CSavePagesDlg::CSavePagesDlg(const CString& strPages, int nPageCount, CWnd* pParent)
	: CMyDialog(CSavePagesDlg::IDD, pParent), m_strPages(strPages), m_nImageFormat(0),
	  m_nPageCount(nPageCount)
{
}

void CSavePagesDlg::DoDataExchange(CDataExchange* pDX)
{
	CMyDialog::DoDataExchange(pDX);
	DDX_Control(pDX, IDC_SAVE_FORMAT, m_cboFormat);
	DDX_Text(pDX, IDC_PAGE, m_strPages);

	if (!pDX->m_bSaveAndValidate)
	{
		CString strHint = FormatString(IDS_SAVE_PAGES_HINT, m_nPageCount);
		DDX_Text(pDX, IDC_PAGE_COUNT, strHint);
	}
}

BOOL CSavePagesDlg::OnInitDialog()
{
	CMyDialog::OnInitDialog();

	// Image formats have the same order as in CDIB::ImageFormat. The last
	// type in the DjVu filter is "All files", and it may be in the BMP one.
	m_cboFormat.AddString(GetFilterNames(LoadString(IDS_DJVU_FILTER))[0]);
	vector<CString> images = GetFilterNames(LoadString(Gdip::IsLoaded() ? IDS_IMAGE_FILTER : IDS_BMP_FILTER));
	size_t nCount = (Gdip::IsLoaded() ? images.size() : 1);
	for (size_t i = 0; i < nCount; ++i)
		m_cboFormat.AddString(images[i]);
	m_cboFormat.SetCurSel(m_nImageFormat);

	return true;
}

void CSavePagesDlg::OnOK()
{
	UpdateData();
	m_nImageFormat = max(0, m_cboFormat.GetCurSel());

	if (!ParsePageNumbers(m_strPages, m_nPageCount, m_pages))
	{
		AfxMessageBox(FormatString(IDS_INVALID_PAGE_NUMBERS, m_nPageCount), MB_ICONEXCLAMATION | MB_OK);
		CEdit* pEdit = (CEdit*) GetDlgItem(IDC_PAGE);
		pEdit->SetFocus();
		pEdit->SetSel(0, -1);
		return;
	}

	CMyDialog::OnOK();
}
