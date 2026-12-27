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

#include "DocEdit.h"
#include "MyTreeView.h"
class DjVuSource;
class CTextLayerView;


// Edit control over an item of the tree

class CTextLayerEdit : public CEdit
{
public:
	CTextLayerEdit() : m_pOwner(NULL) {}
	CTextLayerView* m_pOwner;

	// Makes the control as high as its text
	void AdjustHeight();

protected:
	CBrush m_brush;

	virtual BOOL PreTranslateMessage(MSG* pMsg);
	afx_msg void OnKillFocus(CWnd* pNewWnd);
	afx_msg HBRUSH CtlColor(CDC* pDC, UINT nCtlColor);
	afx_msg void OnNcPaint();
	afx_msg void OnChange();
	DECLARE_MESSAGE_MAP()
};


// Tree with the text layer of the current page

class CTextLayerView : public CMyTreeView, public Observer, public Observable
{
	DECLARE_DYNAMIC(CTextLayerView)

public:
	CTextLayerView(DjVuSource* pSource);
	virtual ~CTextLayerView();

	virtual void OnUpdate(const Observable* source, const Message* message);
	virtual void OnDraw(CDC* pDC);
	virtual bool OnScrollBy(CSize szScrollBy, bool bDoScroll = true);

	// nNext: edit the next (1) or the previous (-1) item of the same type
	void EndEdit(bool bSave, int nNext = 0);
	// Shows the selected item in a different place
	void PreviewRect(const GRect& rect);

protected:
	DjVuSource* m_pSource;
	int m_nPage;
	bool m_bOutdated;  // Loaded when the tab becomes visible
	bool m_bUpdating;
	TextZone m_root;
	vector<TextPath> m_paths;
	vector<TreeNode*> m_nodes;
	CTextLayerEdit m_edit;
	TextPath m_editPath;

	void SetPage(int nPage);
	void Reload(bool bKeepState);
	void AddZone(const TextZone& zone, const TextPath& path, HTREEITEM hParent);
	CString GetLabel(const TextZone& zone, const TextPath& path) const;
	int GetSelectedIndex() const;
	void SelectPath(const TextPath& path, bool bNotify);
	void NotifySelection(bool bGoTo);
	bool CheckCanEdit();
	void Apply(const TextZone& root, const TextPath& path);
	void BeginEdit();
	void EditInDialog();
	void MergeSelected();
	void DeleteSelected();

	virtual BOOL PreTranslateMessage(MSG* pMsg);

	// Message map functions
	afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
	afx_msg void OnDestroy();
	afx_msg void OnSelChanged(NMHDR* pNMHDR, LRESULT* pResult);
	afx_msg void OnItemClicked(NMHDR* pNMHDR, LRESULT* pResult);
	afx_msg void OnLButtonDblClk(UINT nFlags, CPoint point);
	afx_msg void OnContextMenu(CWnd* pWnd, CPoint point);
	afx_msg void OnMenuSelect(UINT nItemID, UINT nFlags, HMENU hSysMenu);
	afx_msg void OnShowWindow(BOOL bShow, UINT nStatus);
	afx_msg int OnMouseActivate(CWnd* pDesktopWnd, UINT nHitTest, UINT message);
	afx_msg LRESULT OnLoadText(WPARAM wParam, LPARAM lParam);
	afx_msg LRESULT OnFinishEdit(WPARAM wParam, LPARAM lParam);
	DECLARE_MESSAGE_MAP()
};
