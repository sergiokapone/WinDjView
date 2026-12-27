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

#pragma once

#include "MyDialog.h"
#include "DocEdit.h"
class CTextLayerView;


// Text and position of a zone of the text layer

class CTextZoneDlg : public CMyDialog
{
	DECLARE_DYNAMIC(CTextZoneDlg)

public:
	CTextZoneDlg(CTextLayerView* pOwner, const CString& strText, bool bCanEditText, const GRect& rect);
	virtual ~CTextZoneDlg();

// Dialog Data
	enum { IDD = IDD_TEXT_ZONE };
	CString m_strText;
	GRect GetRect() const;

protected:
	CTextLayerView* m_pOwner;
	bool m_bCanEditText;
	bool m_bUpdating;
	ZoneSpan m_spanX, m_spanY;

	void ShowValues(UINT nExcept);
	virtual void DoDataExchange(CDataExchange* pDX);
	virtual BOOL OnInitDialog();
	afx_msg void OnChangeValue(UINT nID);
	DECLARE_MESSAGE_MAP()
};
