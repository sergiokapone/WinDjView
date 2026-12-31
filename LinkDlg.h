//	WinDjView
//	Links and other annotations which are stored in a document.
//
//	This program is free software; you can redistribute it and/or modify
//	it under the terms of the GNU General Public License as published by
//	the Free Software Foundation; either version 2 of the License, or
//	(at your option) any later version.

#pragma once

#include "AnnoEdit.h"
#include "MyColorPicker.h"
#include "MyDialog.h"
class DjVuSource;


// CLinkDlg dialog

class CLinkDlg : public CMyDialog
{
	DECLARE_DYNAMIC(CLinkDlg)

public:
	CLinkDlg(UINT nTitle, DjVuSource* pSource, CWnd* pParent = NULL);
	virtual ~CLinkDlg();

	enum Scope { ThisOnly, SamePage, WholeDocument };

	// Shows the values of this area. Without it the dialog is for a new one.
	void SetArea(const GP<GMapArea>& pArea);

// Dialog Data
	enum { IDD = IDD_LINK };
	AreaChange m_change;
	int m_nScope;

// Overrides
protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV support
	virtual BOOL OnInitDialog();
	virtual void OnOK();

// Implementation
protected:
	enum Target { NoLink, Page, Address };

	UINT m_nTitle;
	DjVuSource* m_pSource;
	GP<GMapArea> m_pArea;
	int m_nTarget;
	int m_nOldPage;
	bool m_bInit;

	CMyColorPicker m_colorBorder, m_colorFill;
	CComboBox m_cboBorderType, m_cboFillType, m_cboScope;
	CSliderCtrl m_sliderTransparency;
	COLORREF m_crBorder, m_crFill;

	void UpdateControls();
	bool ReadTarget();

// Generated message map functions
protected:
	afx_msg void OnTarget(UINT nID);
	afx_msg void OnEditTarget(UINT nID);
	afx_msg void OnChangeCombo();
	afx_msg void OnHScroll(UINT nSBCode, UINT nPos, CScrollBar* pScrollBar);
	DECLARE_MESSAGE_MAP()
};
