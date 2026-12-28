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


// CBookmarkDlg dialog

class CBookmarkDlg : public CMyDialog
{
	DECLARE_DYNAMIC(CBookmarkDlg)

public:
	CBookmarkDlg(UINT nTitle, CWnd* pParent = NULL);
	virtual ~CBookmarkDlg();

// Dialog Data
	enum { IDD = IDD_RENAME_BOOKMARK };
	CString m_strTitle;

	// Also edits the page. nPage is zero-based, or -1 if the destination is not
	// a page: then the field is empty and can be left empty.
	void EnablePage(int nPage, int nPageCount);
	int GetPage() const { return m_nPage; }
	bool IsPageChanged() const { return m_nPage != m_nOldPage; }

protected:
	UINT m_nTitle;
	int m_nPage, m_nOldPage, m_nPageCount;

	virtual void DoDataExchange(CDataExchange* pDX);
	virtual BOOL OnInitDialog();
	virtual void OnOK();
	DECLARE_MESSAGE_MAP()
};
