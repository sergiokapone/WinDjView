//	WinDjView
//	Links and other annotations which are stored in a document.
//
//	This program is free software; you can redistribute it and/or modify
//	it under the terms of the GNU General Public License as published by
//	the Free Software Foundation; either version 2 of the License, or
//	(at your option) any later version.

#include "stdafx.h"
#include "WinDjView.h"
#include "LinkDlg.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif


// Shared with the dialog for the annotations of the user
extern const TCHAR* s_pszCustomColors;

// Colors are stored in the other order of bytes
static COLORREF SwapColor(DWORD dwColor)
{
	return RGB(GetBValue(dwColor), GetGValue(dwColor), GetRValue(dwColor));
}

// In the order of the list
static const GMapArea::BorderType s_borders[] =
{
	GMapArea::NO_BORDER, GMapArea::SOLID_BORDER, GMapArea::XOR_BORDER, GMapArea::SHADOW_IN_BORDER,
	GMapArea::SHADOW_OUT_BORDER, GMapArea::SHADOW_EIN_BORDER, GMapArea::SHADOW_EOUT_BORDER
};


// CLinkDlg dialog

IMPLEMENT_DYNAMIC(CLinkDlg, CMyDialog)

CLinkDlg::CLinkDlg(UINT nTitle, DjVuSource* pSource, CWnd* pParent)
	: CMyDialog(CLinkDlg::IDD, pParent), m_change(AreaChange::All), m_nScope(ThisOnly), m_nTitle(nTitle),
	  m_pSource(pSource), m_nTarget(Page), m_nOldPage(-1), m_bInit(false), m_crBorder(RGB(0, 0, 255)),
	  m_crFill(RGB(255, 255, 0))
{
	// The usual look of a link: a frame which appears under the mouse
	m_change.nBorderType = GMapArea::XOR_BORDER;
	m_change.dwBorderColor = SwapColor(m_crBorder);
}

CLinkDlg::~CLinkDlg()
{
}

void CLinkDlg::SetArea(const GP<GMapArea>& pArea)
{
	m_pArea = pArea;
	m_change.strURL = pArea->url;
	m_change.strComment = pArea->comment;
	m_change.nBorderType = pArea->border_type;
	if (pArea->border_type == GMapArea::SOLID_BORDER)
		m_change.dwBorderColor = pArea->border_color & 0xFFFFFF;
	m_change.nBorderWidth = max(3, min(32, pArea->border_width));
	m_change.bBorderVisible = pArea->border_always_visible;
	m_change.bFill = (pArea->hilite_color != 0xFFFFFFFF);
	if (m_change.bFill)
		m_change.dwFillColor = pArea->hilite_color & 0xFFFFFF;
	m_change.nOpacity = max(0, min(100, pArea->opacity));
}

void CLinkDlg::DoDataExchange(CDataExchange* pDX)
{
	CMyDialog::DoDataExchange(pDX);
	DDX_Control(pDX, IDC_BORDER_COLOR, m_colorBorder);
	DDX_Control(pDX, IDC_FILL_COLOR, m_colorFill);
	DDX_Color(pDX, IDC_BORDER_COLOR, m_crBorder);
	DDX_Color(pDX, IDC_FILL_COLOR, m_crFill);
	DDX_Control(pDX, IDC_BORDER_TYPE, m_cboBorderType);
	DDX_Control(pDX, IDC_FILL_TYPE, m_cboFillType);
	DDX_Control(pDX, IDC_LINK_SCOPE, m_cboScope);
	DDX_Control(pDX, IDC_FILL_TRANSPARENCY, m_sliderTransparency);
}


BEGIN_MESSAGE_MAP(CLinkDlg, CMyDialog)
	ON_CONTROL_RANGE(BN_CLICKED, IDC_LINK_NONE, IDC_LINK_ADDRESS, OnTarget)
	ON_CONTROL_RANGE(EN_CHANGE, IDC_PAGE, IDC_PAGE, OnEditTarget)
	ON_CONTROL_RANGE(EN_CHANGE, IDC_LINK_URL, IDC_LINK_URL, OnEditTarget)
	ON_CBN_SELCHANGE(IDC_BORDER_TYPE, OnChangeCombo)
	ON_CBN_SELCHANGE(IDC_FILL_TYPE, OnChangeCombo)
	ON_WM_HSCROLL()
END_MESSAGE_MAP()


// CLinkDlg message handlers

BOOL CLinkDlg::OnInitDialog()
{
	m_crBorder = SwapColor(m_change.dwBorderColor);
	m_crFill = SwapColor(m_change.dwFillColor);

	CMyDialog::OnInitDialog();

	SetWindowText(LoadString(m_nTitle));

	// Target
	CString strURL = MakeCString(m_change.strURL);
	SetDlgItemText(IDC_PAGE_COUNT, FormatString(IDS_OF_PAGE_COUNT, m_pSource->GetPageCount()));
	if (m_change.strURL.length() > 0)
	{
		if (!IsWebLink(strURL))
			m_nOldPage = m_pSource->GetUrlToPagenum(m_change.strURL);
		if (m_nOldPage < 0 || m_nOldPage >= m_pSource->GetPageCount())
			m_nOldPage = -1;
		m_nTarget = (m_nOldPage != -1 ? Page : Address);
	}
	else if (m_pArea != NULL)
	{
		m_nTarget = NoLink;
	}
	if (m_nTarget == Address)
		SetDlgItemText(IDC_LINK_URL, strURL);
	if (m_nOldPage != -1)
		SetDlgItemInt(IDC_PAGE, m_nOldPage + 1, false);
	CheckRadioButton(IDC_LINK_NONE, IDC_LINK_ADDRESS, IDC_LINK_NONE + m_nTarget);

	CString strComment = MakeCString(m_change.strComment);
	strComment.Replace(_T("\r\n"), _T("\n"));
	strComment.Replace(_T("\n"), _T("\r\n"));
	SetDlgItemText(IDC_COMMENT, strComment);

	// Look
	GMapArea::MapAreaType nShape = (m_pArea != NULL ? m_pArea->get_shape_type() : GMapArea::RECT);
	CString strBorders = LoadString(IDS_BORDER_TYPES), strFills = LoadString(IDS_FILL_TYPES), strPart;
	if (nShape == GMapArea::RECT)
		strBorders += _T(",") + LoadString(IDS_SHADOW_BORDERS);
	for (int i = 0; i < sizeof(s_borders)/sizeof(s_borders[0]) && AfxExtractSubString(strPart, strBorders, i, ','); ++i)
	{
		m_cboBorderType.AddString(strPart);
		if (s_borders[i] == m_change.nBorderType)
			m_cboBorderType.SetCurSel(i);
	}
	for (int i = 0; i < 2 && AfxExtractSubString(strPart, strFills, i, ','); ++i)
		m_cboFillType.AddString(strPart);
	m_cboFillType.SetCurSel(m_change.bFill ? 1 : 0);
	CheckDlgButton(IDC_BORDER_VISIBLE, m_change.bBorderVisible);

	m_colorBorder.SetCustomText(LoadString(IDS_MORE_COLORS));
	m_colorBorder.SetColorNames(IDS_COLOR_PALETTE);
	m_colorBorder.SetRegSection(s_pszCustomColors);
	m_colorFill.SetCustomText(LoadString(IDS_MORE_COLORS));
	m_colorFill.SetColorNames(IDS_COLOR_PALETTE);
	m_colorFill.SetRegSection(s_pszCustomColors);

	m_sliderTransparency.SetRange(0, 100);
	m_sliderTransparency.SetPos(100 - m_change.nOpacity);
	m_sliderTransparency.SetLineSize(1);
	m_sliderTransparency.SetPageSize(5);
	m_cboFillType.EnableWindow(nShape == GMapArea::RECT || nShape == GMapArea::TEXT);

	// A new link does not change others
	CString strScopes = LoadString(m_pArea == NULL || m_pArea->url.length() > 0 ? IDS_LINK_SCOPES : IDS_NOTE_SCOPES);
	for (int i = 0; i < 3 && AfxExtractSubString(strPart, strScopes, i, '\n'); ++i)
		m_cboScope.AddString(strPart);
	m_cboScope.SetCurSel(ThisOnly);
	m_cboScope.EnableWindow(m_pArea != NULL);

	UpdateControls();
	m_bInit = true;

	if (m_nTarget == Address || m_nTarget == Page)
	{
		CEdit* pEdit = (CEdit*) GetDlgItem(m_nTarget == Page ? IDC_PAGE : IDC_LINK_URL);
		pEdit->SetFocus();
		pEdit->SetSel(0, -1);
		return false;
	}
	return true;
}

void CLinkDlg::UpdateControls()
{
	int nBorder = m_cboBorderType.GetCurSel();
	m_colorBorder.EnableWindow(nBorder >= 0 && s_borders[nBorder] == GMapArea::SOLID_BORDER);
	GetDlgItem(IDC_BORDER_VISIBLE)->EnableWindow(nBorder > 0);

	bool bFill = (m_cboFillType.GetCurSel() == 1 && m_cboFillType.IsWindowEnabled());
	m_colorFill.EnableWindow(bFill);
	m_sliderTransparency.EnableWindow(bFill);
	GetDlgItem(IDC_FILL_TRANSPARENCY_TEXT)->EnableWindow(bFill);
	SetDlgItemText(IDC_FILL_TRANSPARENCY_TEXT, FormatString(_T("%d%%"), m_sliderTransparency.GetPos()));
}

void CLinkDlg::OnTarget(UINT nID)
{
	m_nTarget = nID - IDC_LINK_NONE;
	if (m_nTarget != NoLink && GetFocus() == GetDlgItem(nID))
	{
		// Arrow keys must still be able to go through all three
		if (GetKeyState(VK_LBUTTON) < 0 || GetKeyState(VK_SPACE) < 0)
			GetDlgItem(m_nTarget == Page ? IDC_PAGE : IDC_LINK_URL)->SetFocus();
	}
}

void CLinkDlg::OnEditTarget(UINT nID)
{
	if (!m_bInit)
		return;
	m_nTarget = (nID == IDC_PAGE ? Page : Address);
	CheckRadioButton(IDC_LINK_NONE, IDC_LINK_ADDRESS, IDC_LINK_NONE + m_nTarget);
}

void CLinkDlg::OnChangeCombo()
{
	UpdateControls();
}

void CLinkDlg::OnHScroll(UINT nSBCode, UINT nPos, CScrollBar* pScrollBar)
{
	UpdateControls();
	CMyDialog::OnHScroll(nSBCode, nPos, pScrollBar);
}

bool CLinkDlg::ReadTarget()
{
	if (m_nTarget == NoLink)
	{
		m_change.strURL = GUTF8String();
		return true;
	}

	CString strText;
	GetDlgItemText(m_nTarget == Page ? IDC_PAGE : IDC_LINK_URL, strText);
	strText.Trim();
	CString strError;
	if (m_nTarget == Page)
	{
		int nPage = -1;
		if (ParsePageNumber(strText, m_pSource->GetPageCount(), nPage))
		{
			// The old address may have a name of the page, do not lose it
			if (nPage != m_nOldPage)
				m_change.strURL = m_pSource->GetPageURL(nPage);
			return true;
		}
		strError = FormatString(IDS_INVALID_PAGE_NUMBER, m_pSource->GetPageCount());
	}
	else
	{
		// Leave an old address exactly as it was
		if (strText == MakeCString(m_change.strURL) && !strText.IsEmpty())
			return true;
		strText = NormalizeLink(strText);
		if (!strText.IsEmpty())
		{
			m_change.strURL = MakeUTF8String(strText);
			return true;
		}
		strError = LoadString(IDS_ENTER_ADDRESS);
	}

	AfxMessageBox(strError, MB_ICONEXCLAMATION | MB_OK);
	CEdit* pEdit = (CEdit*) GetDlgItem(m_nTarget == Page ? IDC_PAGE : IDC_LINK_URL);
	pEdit->SetFocus();
	pEdit->SetSel(0, -1);
	return false;
}

void CLinkDlg::OnOK()
{
	if (!UpdateData() || !ReadTarget())
		return;

	CString strComment, strOld = MakeCString(m_change.strComment);
	GetDlgItemText(IDC_COMMENT, strComment);
	strComment.Replace(_T("\r\n"), _T("\n"));
	strOld.Replace(_T("\r\n"), _T("\n"));
	if (strComment != strOld)
		m_change.strComment = MakeUTF8String(strComment);

	int nBorder = m_cboBorderType.GetCurSel();
	m_change.nBorderType = s_borders[max(0, nBorder)];
	m_change.dwBorderColor = SwapColor(m_crBorder);
	m_change.bBorderVisible = (IsDlgButtonChecked(IDC_BORDER_VISIBLE) == BST_CHECKED);
	m_change.bFill = (m_cboFillType.GetCurSel() == 1);
	m_change.dwFillColor = SwapColor(m_crFill);
	m_change.nOpacity = 100 - m_sliderTransparency.GetPos();
	m_nScope = m_cboScope.GetCurSel();

	CMyDialog::OnOK();
}
