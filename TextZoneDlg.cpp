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
#include "TextZoneDlg.h"
#include "TextLayerView.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

static const UINT s_nSpanControls[2][3] = {
	{ IDC_ZONE_X1, IDC_ZONE_X2, IDC_ZONE_WIDTH },
	{ IDC_ZONE_Y1, IDC_ZONE_Y2, IDC_ZONE_HEIGHT } };


// CTextZoneDlg dialog

IMPLEMENT_DYNAMIC(CTextZoneDlg, CMyDialog)

CTextZoneDlg::CTextZoneDlg(CTextLayerView* pOwner, const CString& strText, bool bCanEditText, const GRect& rect)
	: CMyDialog(CTextZoneDlg::IDD), m_pOwner(pOwner), m_strText(strText), m_bCanEditText(bCanEditText),
	  m_bUpdating(true), m_spanX(rect.xmin, rect.xmax), m_spanY(rect.ymin, rect.ymax)
{
}

CTextZoneDlg::~CTextZoneDlg()
{
}

GRect CTextZoneDlg::GetRect() const
{
	return GRect(m_spanX.nFirst, m_spanY.nFirst, m_spanX.GetSize(), m_spanY.GetSize());
}

void CTextZoneDlg::DoDataExchange(CDataExchange* pDX)
{
	CMyDialog::DoDataExchange(pDX);
	DDX_Text(pDX, IDC_ZONE_TEXT, m_strText);
}

BEGIN_MESSAGE_MAP(CTextZoneDlg, CMyDialog)
	ON_CONTROL_RANGE(EN_CHANGE, IDC_ZONE_X1, IDC_ZONE_HEIGHT, OnChangeValue)
END_MESSAGE_MAP()


// CTextZoneDlg message handlers

BOOL CTextZoneDlg::OnInitDialog()
{
	CMyDialog::OnInitDialog();

	((CEdit*) GetDlgItem(IDC_ZONE_TEXT))->SetReadOnly(!m_bCanEditText);
	for (UINT nID = IDC_ZONE_SPIN1; nID <= IDC_ZONE_SPIN6; ++nID)
		((CSpinButtonCtrl*) GetDlgItem(nID))->SetRange32(0, 32767);
	ShowValues(0);
	return true;
}

void CTextZoneDlg::ShowValues(UINT nExcept)
{
	m_bUpdating = true;
	for (int i = 0; i < 2; ++i)
	{
		const ZoneSpan& span = (i == 0 ? m_spanX : m_spanY);
		int values[3] = { span.nFirst, span.nLast, span.GetSize() };
		for (int j = 0; j < 3; ++j)
			if (s_nSpanControls[i][j] != nExcept)
				SetDlgItemInt(s_nSpanControls[i][j], values[j], true);
	}
	m_bUpdating = false;

	bool bValid = m_spanX.IsValid() && m_spanY.IsValid();
	GetDlgItem(IDOK)->EnableWindow(bValid);
	if (bValid)
		m_pOwner->PreviewRect(GetRect());
}

void CTextZoneDlg::OnChangeValue(UINT nID)
{
	// Up-down controls change the text when they are created
	if (m_bUpdating)
		return;

	BOOL bNumber;
	int nValue = GetDlgItemInt(nID, &bNumber, true);
	if (!bNumber)
	{
		GetDlgItem(IDOK)->EnableWindow(false);
		return;
	}

	bool bKeepSize = (IsDlgButtonChecked(IDC_ZONE_KEEP_SIZE) == BST_CHECKED);
	for (int i = 0; i < 2; ++i)
		for (int j = 0; j < 3; ++j)
			if (s_nSpanControls[i][j] == nID)
				(i == 0 ? m_spanX : m_spanY).Set(static_cast<ZoneSpan::Part>(j), nValue, bKeepSize);
	ShowValues(nID);
}
