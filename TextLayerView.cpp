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
#include "TextLayerView.h"
#include "DjVuSource.h"
#include "DarkMode.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

#define WM_LOAD_TEXT (WM_USER + 101)
#define WM_FINISH_EDIT (WM_USER + 102)


// CTextLayerEdit

BEGIN_MESSAGE_MAP(CTextLayerEdit, CEdit)
	ON_WM_KILLFOCUS()
	ON_WM_CTLCOLOR_REFLECT()
END_MESSAGE_MAP()

BOOL CTextLayerEdit::PreTranslateMessage(MSG* pMsg)
{
	if (pMsg->message == WM_KEYDOWN)
	{
		bool bControl = (::GetKeyState(VK_CONTROL) < 0);
		if (pMsg->wParam == VK_RETURN || pMsg->wParam == VK_ESCAPE)
		{
			m_pOwner->EndEdit(pMsg->wParam == VK_RETURN);
			return true;
		}
		if (pMsg->wParam == VK_TAB && !bControl)
		{
			m_pOwner->EndEdit(true, ::GetKeyState(VK_SHIFT) < 0 ? -1 : 1);
			return true;
		}
		if (pMsg->wParam == 'S' && bControl)
		{
			// Save the document with this change
			m_pOwner->EndEdit(true);
			return false;
		}
		if (pMsg->wParam == 'A' && bControl)
		{
			SetSel(0, -1);
			return true;
		}
	}

	// Do not let the application use the keys as its shortcuts
	if (pMsg->message >= WM_KEYFIRST && pMsg->message <= WM_KEYLAST
			&& pMsg->message != WM_SYSKEYDOWN && pMsg->message != WM_SYSCHAR)
	{
		::TranslateMessage(pMsg);
		::DispatchMessage(pMsg);
		return true;
	}

	return CEdit::PreTranslateMessage(pMsg);
}

void CTextLayerEdit::OnKillFocus(CWnd* pNewWnd)
{
	CEdit::OnKillFocus(pNewWnd);

	// The window cannot be destroyed here
	m_pOwner->PostMessage(WM_FINISH_EDIT);
}

HBRUSH CTextLayerEdit::CtlColor(CDC* pDC, UINT nCtlColor)
{
	if (m_brush.m_hObject == NULL)
		m_brush.CreateSolidBrush(::UiColor(COLOR_WINDOW));
	pDC->SetBkColor(::UiColor(COLOR_WINDOW));
	pDC->SetTextColor(::UiColor(COLOR_WINDOWTEXT));
	return m_brush;
}


// CTextLayerView

IMPLEMENT_DYNAMIC(CTextLayerView, CMyTreeView)

BEGIN_MESSAGE_MAP(CTextLayerView, CMyTreeView)
	ON_NOTIFY_REFLECT(TVN_SELCHANGED, OnSelChanged)
	ON_NOTIFY_REFLECT(TVN_ITEMCLICKED, OnItemClicked)
	ON_WM_CREATE()
	ON_WM_DESTROY()
	ON_WM_LBUTTONDBLCLK()
	ON_WM_CONTEXTMENU()
	ON_WM_MENUSELECT()
	ON_WM_SHOWWINDOW()
	ON_WM_MOUSEACTIVATE()
	ON_MESSAGE(WM_LOAD_TEXT, OnLoadText)
	ON_MESSAGE(WM_FINISH_EDIT, OnFinishEdit)
END_MESSAGE_MAP()

CTextLayerView::CTextLayerView(DjVuSource* pSource)
	: m_pSource(pSource), m_nPage(-1), m_bOutdated(true), m_bUpdating(false)
{
	m_edit.m_pOwner = this;
}

CTextLayerView::~CTextLayerView()
{
}

int CTextLayerView::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
	if (CMyTreeView::OnCreate(lpCreateStruct) == -1)
		return -1;

	SetItemHeight(20);
	m_pSource->GetSettings()->AddObserver(this);
	return 0;
}

void CTextLayerView::OnDestroy()
{
	m_pSource->GetSettings()->RemoveObserver(this);
	if (m_edit.m_hWnd != NULL)
		m_edit.DestroyWindow();

	CMyTreeView::OnDestroy();
}

void CTextLayerView::OnUpdate(const Observable* source, const Message* message)
{
	if (message->code == CURRENT_PAGE_CHANGED)
	{
		SetPage(static_cast<const PageMsg*>(message)->nPage);
	}
	else if (message->code == VIEW_INITIALIZED)
	{
		SetPage(static_cast<const CDjVuView*>(source)->GetCurrentPage());
	}
	else if (message->code == TEXT_ZONE_CLICKED && IsWindowVisible())
	{
		const TextZoneMsg* msg = static_cast<const TextZoneMsg*>(message);
		EndEdit(true);
		SetPage(msg->nPage);
		SelectPath(msg->path, false);
		NotifySelection(false);
	}
	else if (message->code == TEXT_CHANGED && !m_bUpdating)
	{
		if (static_cast<const PageMsg*>(message)->nPage == m_nPage)
			Reload(true);
	}
}

void CTextLayerView::SetPage(int nPage)
{
	// Scrolling to the selected item can change the current page, but the
	// item should not disappear
	if (nPage == m_nPage || m_bUpdating)
		return;

	EndEdit(true);
	m_nPage = nPage;
	Reload(false);
}

void CTextLayerView::OnDraw(CDC* pDC)
{
	if (m_bOutdated)
		PostMessage(WM_LOAD_TEXT);

	CMyTreeView::OnDraw(pDC);
}

LRESULT CTextLayerView::OnLoadText(WPARAM wParam, LPARAM lParam)
{
	if (m_bOutdated)
		Reload(false);
	return 0;
}

void CTextLayerView::OnShowWindow(BOOL bShow, UINT nStatus)
{
	CMyTreeView::OnShowWindow(bShow, nStatus);

	if (!bShow)
	{
		EndEdit(true);
		UpdateObservers(TextZoneMsg(TEXT_ZONE_SELECTED, -1, TextPath(), false));
	}
}

CString CTextLayerView::GetLabel(const TextZone& zone) const
{
	CString strText = MakeCString(zone.GetText());
	if (zone.nType >= DjVuTXT::LINE)
		return strText;

	const int nMaxLength = 120;
	if (strText.GetLength() > nMaxLength)
		strText = strText.Left(nMaxLength) + _T("...");

	switch (zone.nType)
	{
	case DjVuTXT::PAGE:
		return FormatString(zone.children.empty() && strText.IsEmpty() ? IDS_TEXT_NO_TEXT : IDS_TEXT_PAGE, m_nPage + 1);
	case DjVuTXT::COLUMN:
		return LoadString(IDS_TEXT_COLUMN) + _T(" ") + strText;
	case DjVuTXT::REGION:
		return LoadString(IDS_TEXT_REGION) + _T(" ") + strText;
	default:
		return CString(_T("\x00B6 ")) + strText;
	}
}

void CTextLayerView::AddZone(const TextZone& zone, const TextPath& path, HTREEITEM hParent)
{
	HTREEITEM hItem = InsertItem(GetLabel(zone), hParent);
	CString strLink(_T("text"));  // Items without links are gray
	SetItemData(hItem, m_paths.size(), strLink);
	m_paths.push_back(path);
	m_nodes.push_back(reinterpret_cast<TreeNode*>(hItem));

	for (size_t i = 0; i < zone.children.size(); ++i)
	{
		// Characters are not interesting, they are changed with their word
		if (zone.children[i].nType == DjVuTXT::CHARACTER)
			continue;
		TextPath child = path;
		child.push_back(static_cast<int>(i));
		AddZone(zone.children[i], child, hItem);
	}
}

void CTextLayerView::Reload(bool bKeepState)
{
	m_bOutdated = !IsWindowVisible();
	bool bUpdating = m_bUpdating;
	m_bUpdating = true;

	set<TextPath> expanded;
	TextPath selected;
	bool bSelected = (bKeepState && GetSelectedIndex() != -1);
	if (bSelected)
		selected = m_paths[GetSelectedIndex()];
	for (size_t i = 0; bKeepState && i < m_nodes.size(); ++i)
		if (!m_nodes[i]->bCollapsed)
			expanded.insert(m_paths[i]);

	BeginBatchUpdate();
	DeleteAllItems();
	m_paths.clear();
	m_nodes.clear();
	m_root = TextZone();

	if (!m_bOutdated && m_nPage != -1)
	{
		m_pSource->GetTextZones(m_nPage, m_root);
		AddZone(m_root, TextPath(), TVI_ROOT);

		if (bKeepState)
		{
			for (size_t i = 0; i < m_nodes.size(); ++i)
				if (expanded.find(m_paths[i]) != expanded.end())
					ExpandNode(m_nodes[i]);
		}
		else
		{
			// Show the first level with more than one item
			for (TreeNode* pNode = m_nodes[0]; pNode != NULL && pNode->pChild != NULL; pNode = pNode->pChild)
			{
				ExpandNode(pNode);
				if (pNode->pChild->pNext != NULL)
					break;
			}
		}
	}
	EndBatchUpdate();
	Invalidate();

	m_bUpdating = bUpdating;
	if (bSelected && !m_bOutdated)
		SelectPath(selected, false);
}

int CTextLayerView::GetSelectedIndex() const
{
	if (m_pSelection == NULL || m_pSelection == m_pRoot || m_pSelection->dwUserData >= m_paths.size())
		return -1;
	return static_cast<int>(m_pSelection->dwUserData);
}

void CTextLayerView::SelectPath(const TextPath& path, bool bNotify)
{
	// Find the item or its closest parent
	TextPath current = path;
	for (;;)
	{
		for (size_t i = 0; i < m_paths.size(); ++i)
		{
			if (m_paths[i] == current)
			{
				bool bUpdating = m_bUpdating;
				m_bUpdating = true;
				ExpandParent(reinterpret_cast<HTREEITEM>(m_nodes[i]));
				SelectNode(m_nodes[i]);
				m_bUpdating = bUpdating;
				if (bNotify)
					NotifySelection(true);
				return;
			}
		}
		if (current.empty())
			return;
		current.pop_back();
	}
}

void CTextLayerView::NotifySelection(bool bGoTo)
{
	int nIndex = GetSelectedIndex();
	bool bUpdating = m_bUpdating;
	m_bUpdating = true;
	if (nIndex != -1)
		UpdateObservers(TextZoneMsg(TEXT_ZONE_SELECTED, m_nPage, m_paths[nIndex], bGoTo));
	else
		UpdateObservers(TextZoneMsg(TEXT_ZONE_SELECTED, -1, TextPath(), false));
	m_bUpdating = bUpdating;
}

void CTextLayerView::OnSelChanged(NMHDR* pNMHDR, LRESULT* pResult)
{
	if (!m_bUpdating)
		NotifySelection(true);
	*pResult = 0;
}

void CTextLayerView::OnItemClicked(NMHDR* pNMHDR, LRESULT* pResult)
{
	NotifySelection(true);
	*pResult = 0;
}

bool CTextLayerView::OnScrollBy(CSize szScrollBy, bool bDoScroll)
{
	if (!CMyTreeView::OnScrollBy(szScrollBy, bDoScroll))
		return false;

	EndEdit(true);
	return true;
}

bool CTextLayerView::CheckCanEdit()
{
	if (m_pSource->CanEdit())
		return true;

	AfxMessageBox(IDS_CANNOT_EDIT_DOCUMENT, MB_ICONINFORMATION | MB_OK);
	return false;
}

void CTextLayerView::Apply(const TextZone& root, const TextPath& path)
{
	m_bUpdating = true;
	m_pSource->SetTextZones(m_nPage, root);
	m_bUpdating = false;

	Reload(true);
	SelectPath(path, true);
}

void CTextLayerView::BeginEdit()
{
	int nIndex = GetSelectedIndex();
	if (nIndex == -1 || m_edit.m_hWnd != NULL || !CanEditTextZone(m_root, m_paths[nIndex]) || !CheckCanEdit())
		return;

	EnsureVisible(m_pSelection);
	SetHoverNode(NULL);

	CRect rcEdit = m_pSelection->rcLabel - GetScrollPosition();
	CSize szViewport = GetViewportSize();
	rcEdit.left = max(0, min(rcEdit.left, szViewport.cx - 120));
	rcEdit.right = szViewport.cx - 2;
	rcEdit.bottom += 2;
	// Long lines are wrapped, as in the tree
	if (!m_edit.Create(WS_CHILD | WS_VISIBLE | WS_BORDER | ES_MULTILINE | ES_AUTOVSCROLL, rcEdit, this, 1))
		return;

	m_edit.SetFont(&m_font);
	m_edit.SetWindowText(MakeCString(FindTextZone(m_root, m_paths[nIndex])->GetText()));
	m_edit.SetSel(0, -1);
	m_edit.SetFocus();
}

void CTextLayerView::EndEdit(bool bSave, int nNext)
{
	if (m_edit.m_hWnd == NULL)
		return;

	CString strText;
	m_edit.GetWindowText(strText);
	strText.Replace(_T("\r\n"), _T(" "));
	bool bHadFocus = (::GetFocus() == m_edit.m_hWnd);
	HWND hWndEdit = m_edit.Detach();
	::DestroyWindow(hWndEdit);
	if (bHadFocus)
		SetFocus();

	int nIndex = GetSelectedIndex();
	if (nIndex == -1)
		return;

	TextPath path = m_paths[nIndex];
	int nType = FindTextZone(m_root, path)->nType;
	TextZone root = m_root;
	if (bSave && SetTextZone(root, path, MakeUTF8String(strText)))
		Apply(root, path);

	nIndex = GetSelectedIndex();
	for (int i = nIndex + nNext; nNext != 0 && i >= 0 && i < static_cast<int>(m_paths.size()); i += nNext)
	{
		TextPath next = m_paths[i];
		if (FindTextZone(m_root, next)->nType == nType && CanEditTextZone(m_root, next))
		{
			SelectPath(next, true);
			BeginEdit();
			break;
		}
	}
}

LRESULT CTextLayerView::OnFinishEdit(WPARAM wParam, LPARAM lParam)
{
	// Moving to the next item creates a new edit control
	if (m_edit.m_hWnd != NULL && ::GetFocus() != m_edit.m_hWnd)
		EndEdit(true);
	return 0;
}

void CTextLayerView::MergeSelected()
{
	int nIndex = GetSelectedIndex();
	if (nIndex == -1 || !CheckCanEdit())
		return;

	TextPath path = m_paths[nIndex];
	TextZone root = m_root;
	if (MergeTextZone(root, path))
		Apply(root, path);
	else
		::MessageBeep(MB_OK);
}

void CTextLayerView::DeleteSelected()
{
	int nIndex = GetSelectedIndex();
	if (nIndex == -1 || !CheckCanEdit())
		return;

	TextPath path = m_paths[nIndex];
	TextZone root = m_root;
	if (DeleteTextZone(root, path))
		Apply(root, path);
}

BOOL CTextLayerView::PreTranslateMessage(MSG* pMsg)
{
	if (pMsg->message == WM_KEYDOWN && pMsg->hwnd == m_hWnd)
	{
		bool bControl = (::GetKeyState(VK_CONTROL) < 0);
		if ((pMsg->wParam == VK_F2 || pMsg->wParam == VK_RETURN) && !bControl)
		{
			BeginEdit();
			return true;
		}
		if (pMsg->wParam == VK_DELETE && !bControl)
		{
			DeleteSelected();
			return true;
		}
		if (pMsg->wParam == 'M' && bControl)
		{
			MergeSelected();
			return true;
		}
	}

	return CMyTreeView::PreTranslateMessage(pMsg);
}

void CTextLayerView::OnLButtonDblClk(UINT nFlags, CPoint point)
{
	int nArea;
	TreeNode* pNode = HitTest(point, &nArea);
	if (pNode != NULL && !pNode->HasChildren() && nArea == HT_LABEL)
	{
		SelectNode(pNode, TVC_BYMOUSE);
		BeginEdit();
		return;
	}

	CMyTreeView::OnLButtonDblClk(nFlags, point);
}

void CTextLayerView::OnContextMenu(CWnd* pWnd, CPoint point)
{
	int nIndex = GetSelectedIndex();
	if (nIndex == -1 || pWnd != this)
		return;

	CRect rcClient = ::GetClientRect(this);
	ClientToScreen(rcClient);
	if (!rcClient.PtInRect(point))
	{
		point = CPoint(m_pSelection->rcLabel.left + 2, m_pSelection->rcLabel.bottom)
				+ rcClient.TopLeft() - GetScrollPosition();
	}

	CMenu menu;
	menu.LoadMenu(IDR_POPUP);
	CMenu* pPopup = menu.GetSubMenu(5);
	ASSERT(pPopup != NULL);

	TextPath path = m_paths[nIndex];
	TextZone root = m_root;
	if (!CanEditTextZone(root, path))
		pPopup->EnableMenuItem(ID_TEXT_EDIT, MF_BYCOMMAND | MF_DISABLED | MF_GRAYED);
	if (!MergeTextZone(root, path))
		pPopup->EnableMenuItem(ID_TEXT_MERGE, MF_BYCOMMAND | MF_DISABLED | MF_GRAYED);
	if (!m_pSource->CanUndo())
		pPopup->EnableMenuItem(ID_EDIT_UNDO, MF_BYCOMMAND | MF_DISABLED | MF_GRAYED);

	int nCommand = pPopup->TrackPopupMenu(TPM_LEFTBUTTON | TPM_RIGHTBUTTON | TPM_RETURNCMD,
			point.x, point.y, this);
	if (nCommand == ID_TEXT_EDIT)
		BeginEdit();
	else if (nCommand == ID_TEXT_MERGE)
		MergeSelected();
	else if (nCommand == ID_TEXT_DELETE)
		DeleteSelected();
	else if (nCommand == ID_EDIT_UNDO)
		m_pSource->Undo();
}

void CTextLayerView::OnMenuSelect(UINT nItemID, UINT nFlags, HMENU hSysMenu)
{
	CMyTreeView::OnMenuSelect(nItemID, nFlags, hSysMenu);

	GetTopLevelFrame()->SendMessage(WM_MENUSELECT, MAKEWPARAM(nItemID, nFlags), (LPARAM) hSysMenu);
}

int CTextLayerView::OnMouseActivate(CWnd* pDesktopWnd, UINT nHitTest, UINT message)
{
	// From MFC: CView::OnMouseActivate
	// Don't call CFrameWnd::SetActiveView

	int nResult = CWnd::OnMouseActivate(pDesktopWnd, nHitTest, message);
	if (nResult == MA_NOACTIVATE || nResult == MA_NOACTIVATEANDEAT)
		return nResult;

	if (message == WM_LBUTTONDOWN && m_edit.m_hWnd == NULL)
	{
		// set focus to this view, but don't notify the parent frame
		OnActivateView(true, this, this);
	}

	return nResult;
}
