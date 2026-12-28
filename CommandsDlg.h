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
#include "CommandList.h"


// CCommandsDlg dialog

class CCommandsDlg : public CMyDialog
{
	DECLARE_DYNAMIC(CCommandsDlg)

public:
	CCommandsDlg(const vector<CommandItem>& items, CWnd* pParent = NULL);

// Dialog Data
	enum { IDD = IDD_COMMANDS };
	UINT m_nCommand;  // Selected command after OK

protected:
	const vector<CommandItem>& m_items;
	vector<int> m_found;
	CListCtrl m_list;
	CSize m_szClient, m_szMin;

	void UpdateList();
	void UpdateSelection();
	const CommandItem* GetSelected();
	void MoveControl(UINT nID, int dx, int dy, int dcx, int dcy);
	void ResizeColumns();

	virtual void DoDataExchange(CDataExchange* pDX);
	virtual BOOL OnInitDialog();
	virtual BOOL PreTranslateMessage(MSG* pMsg);
	virtual void OnOK();

	afx_msg void OnChangeQuery();
	afx_msg void OnItemChanged(NMHDR* pNMHDR, LRESULT* pResult);
	afx_msg void OnItemDblClk(NMHDR* pNMHDR, LRESULT* pResult);
	afx_msg void OnCustomDraw(NMHDR* pNMHDR, LRESULT* pResult);
	afx_msg void OnSize(UINT nType, int cx, int cy);
	afx_msg void OnGetMinMaxInfo(MINMAXINFO* pInfo);
	DECLARE_MESSAGE_MAP()
};
