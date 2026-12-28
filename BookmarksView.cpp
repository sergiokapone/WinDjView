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
#include "BookmarksView.h"

#include "DjVuSource.h"
#include "BookmarkDlg.h"
#include "DjVuView.h"
#include "NavPane.h"
#include "MDIChild.h"


// CBookmarksView

IMPLEMENT_DYNAMIC(CBookmarksView, CMyTreeView)

BEGIN_MESSAGE_MAP(CBookmarksView, CMyTreeView)
	ON_NOTIFY_REFLECT(TVN_SELCHANGED, OnSelChanged)
	ON_NOTIFY_REFLECT(TVN_ITEMCLICKED, OnItemClicked)
	ON_NOTIFY_REFLECT(TVN_KEYDOWN, OnKeyDown)
	ON_WM_CREATE()
	ON_WM_DESTROY()
	ON_WM_CONTEXTMENU()
	ON_WM_MENUSELECT()
	ON_WM_ENTERIDLE()
	ON_MESSAGE(WM_SHOW_SETTINGS, OnShowSettings)
	ON_WM_MOUSEACTIVATE()
END_MESSAGE_MAP()

CBookmarksView::CBookmarksView(DjVuSource* pSource)
	: m_bEnableEditing(false), m_bOutline(false), m_pSource(pSource)
{
}

CBookmarksView::~CBookmarksView()
{
}


// CBookmarksView message handlers

int CBookmarksView::OnCreate(LPCREATESTRUCT lpCreateStruct) 
{
	if (CMyTreeView::OnCreate(lpCreateStruct) == -1)
		return -1;

	m_imageList.Create(16, 16, ILC_COLOR24 | ILC_MASK, 0, 1);
	CBitmap bitmap;
	bitmap.LoadBitmap(IDB_BOOKMARKS);
	m_imageList.Add(&bitmap, RGB(192, 64, 32));
	SetImageList(&m_imageList, TVSIL_NORMAL);

	SetItemHeight(20);
	SetWrapLabels(theApp.GetAppSettings()->bWrapLongBookmarks);

	theApp.AddObserver(this);

	return 0;
}

void CBookmarksView::OnDestroy()
{
	theApp.RemoveObserver(this);

	CMyTreeView::OnDestroy();
}

//void CBookmarksView::LoadContents()
//{
//	BeginBatchUpdate();
//	DeleteAllItems();
//	m_links.clear();
//
//	const GPList<DjVmNav::DjVuBookMark>& bookmarks = m_pSource->GetContents()->getBookMarkList();
//	GPosition pos = bookmarks;
//	AddBookmarks(bookmarks, TVI_ROOT, pos, bookmarks.size());
//
//	EndBatchUpdate();
//}

void CBookmarksView::LoadContents()
{
	BeginBatchUpdate();
	DeleteAllItems();
	m_links.clear();
	m_contents.clear();

	GP<DjVmNav> pContents = m_pSource->GetContents();
	if (pContents == NULL || pContents->getBookMarkList().size() == 0)
	{
		EndBatchUpdate();
		return;
	}

	const GPList<DjVmNav::DjVuBookMark>& bookmarks = pContents->getBookMarkList();
	GPosition pos = bookmarks;
	AddBookmarks(bookmarks, TVI_ROOT, pos, bookmarks.size());
	
	if (!m_links.empty())
	{
		TreeNode* pNode = reinterpret_cast<TreeNode*>(m_links.back().hIt);
		TreeNode* pParentNode = (pNode != NULL ? pNode->pParent : NULL);
		if (pParentNode != NULL && pParentNode->pParent != NULL
				&& pParentNode->strLabel == _T("bookmarks_showposition") && pParentNode->pParent->dwUserData == NULL)
		{
			AddShowpositionToContents(pParentNode, static_cast<int>(m_contents.size()));
			size_t nRemove = 1;
			for (TreeNode* c = pParentNode->pChild; c != NULL; c = c->pNext)
				++nRemove;
			while (nRemove-- > 0 && !m_links.empty())
			{
				m_links.pop_back();
				if (!m_contents.empty())
					m_contents.pop_back();
			}
			DeleteItem((HTREEITEM) pParentNode);
		}
	}
	EndBatchUpdate();
}

void CBookmarksView::AddShowpositionToContents(TreeNode* pParentNode, int nCount)
{
	int i = 0;
	int nPageCount = m_pSource->GetPageCount();

	TreeNode* pPositionNode = pParentNode->pChild;
	TreeNode* pLastChildNode = pParentNode->pLastChild;

	list<CString> strList;
	for (; ; pPositionNode = pPositionNode->pNext)
	{
		strList.push_back(pPositionNode->strLabel);
		if (pPositionNode == pParentNode->pLastChild)
			break;
	}
	vector <ShowPosition> vShowPosition;
	vShowPosition.resize(max(0, nCount - (int) strList.size() - 1));
	if (vShowPosition.empty())
		return;
	
	for (list<CString>::iterator itList = strList.begin(); itList != strList.end(); ++itList, ++i)
	{
		int nItemPos = -1;
		CString strText = (*itList).Trim();
		strText.Replace(_T(","),_T(";"));
		if (strText.IsEmpty())
			continue;
		if (i >= 0 && i < (int) vShowPosition.size() && strText[0] == 't')
		{
			vShowPosition[i].type = text;
			strText.Replace(_T("t"),_T(""));
		}
		CString strFirst, strSecond, strThird, strFourth;
		int nFirst, nSecond, nThird, nFourth;

		int nPos = strText.Find('*');
		if (nPos != -1)
		{
			--i;
			strFirst = strText.Mid(0, nPos);
			strText = strText.Mid(nPos + 1, strText.GetLength() - nPos - 1);
			if (_stscanf(strFirst, _T("%d"), &nFirst) == 1 && nFirst >= 1)
				nItemPos = nFirst - 1;
			else
				continue;
		}
		if (nItemPos >= (int) vShowPosition.size() || (nItemPos < 0 && (i < 0 || i >= (int) vShowPosition.size())))
			continue;

		nPos = strText.Find(';');
		if (nPos != -1)
		{
			if (nItemPos >= 0 && IsRectCoord(strText, vShowPosition[nItemPos].rects))
			{
				vShowPosition[nItemPos].type = selection;
			}
			else
			{
				strFirst = strText.Mid(0, nPos);
				strSecond = strText.Mid(nPos + 1, strText.GetLength() - nPos - 1);
				nPos = strSecond.Find(';');
				if (nPos != -1)
				{
					strThird = strSecond.Mid(nPos + 1, strSecond.GetLength() - nPos - 1);
					strSecond = strSecond.Mid(0, nPos);
					nPos = strThird.Find(';');
					if (nPos != -1)
					{
						strFourth  = strThird.Mid(nPos + 1, strThird.GetLength() - nPos - 1);
						strThird = strThird.Mid(0, nPos);
					}
				}
			}
		}
		else
		{
			strFirst = _T("0");
			strSecond = strText;
		}
		if (_stscanf(strFirst, _T("%d"), &nFirst) == 1 && _stscanf(strSecond, _T("%d"), &nSecond) == 1)
		{
			if (nItemPos >= 0)
			{
				if (_stscanf(strThird, _T("%d"), &nThird) == 1 && _stscanf(strFourth, _T("%d"), &nFourth) == 1)
				{
					{
						GRect rect = GRect(nFirst, nSecond, nThird, nFourth);
						vShowPosition[nItemPos].type = selection;
						vShowPosition[nItemPos].rects.push_back(rect);
					}
				}
			}
			else if (nFirst + nSecond > 0 && strText.Find('-') == -1)
			{
				if (vShowPosition[i].type == text)
				{
					vShowPosition[i].textStart = max(nFirst, 0);
					vShowPosition[i].textLen = max(nSecond, 1);
				}
				else
				{
					vShowPosition[i].type = view;
					vShowPosition[i].nX = max(nFirst, 0);
					vShowPosition[i].nY = nSecond;
				}
			}
			else if (strText.Find('.') != -1 || strText.Find('-') != -1)
			{
				vShowPosition[i].type = url;
				vShowPosition[i].strURL = _T("?&showposition=") + strText;
			}
			else
				continue;
		}
		else
			continue;
	}
	list<BookmarkInfo>::iterator it = m_links.begin();
	for (i = 0; reinterpret_cast<TreeNode*>(it->hIt) != pParentNode; ++it)
	{
		GUTF8String strURL = it->strURL;
		int Num = m_pSource->GetUrlToPagenum(strURL);
		if (Num >= 0 && Num < nPageCount)
		{
			Bookmark* bm = it->pBookmark;
			bm->nPage = Num;
			if (vShowPosition[i].type == view)
			{
				bm->nLinkType = Bookmark::View;
				bm->ptOffset.x = vShowPosition[i].nX;
				bm->ptOffset.y = vShowPosition[i].nY;
				if (bm->ptOffset.y <= 0)
				{
					PageInfo pInfo = m_pSource->GetPageInfo(Num);
					bm->ptOffset.y += pInfo.szPage.cy;
				}
			}
			else if (vShowPosition[i].type == text)
			{
				bm->nLinkType = Bookmark::Text;
				bm->textStart = vShowPosition[i].textStart;
				bm->textLen = vShowPosition[i].textLen;
			}
			else if (vShowPosition[i].type == url)
			{
				bm->nLinkType = Bookmark::URL;
				bm->strURL = MakeUTF8String(vShowPosition[i].strURL + _T("&page=")) + GUTF8String(Num + 1);
			}
			else if (vShowPosition[i].type == selection)
			{
				bm->nLinkType = Bookmark::URL;
				CString strText = _T("?&showposition=");
				for (list<GRect>::iterator rect_it = vShowPosition[i].rects.begin(); rect_it != vShowPosition[i].rects.end(); ++rect_it)
				{
					strText = strText + MakeCString(rect_it->xmin) + _T(';') + MakeCString(rect_it->ymin) + _T(';') + 
						MakeCString(rect_it->width()) + _T(';') + MakeCString(rect_it->height()) + _T(';');
				}
				strText.TrimRight(';');
				bm->strURL = MakeUTF8String(strText + _T("&page=")) + GUTF8String(Num + 1);
			}
		}

		if ( ++i == vShowPosition.size())
			break;
	}
}

bool CBookmarksView::IsRectCoord(CString strString, list<GRect>& rects)
{
	strString += _T(';');
	bool bResult = false;
	int nCount = 0;
	int nPos = 0;
	int nOldPos = 0;
	while ((nPos = strString.Find(';', nPos)) > 0)
	{
		if (++nCount % 4 != 0)
		{
			++nPos;
			continue;
		}
		CString str = strString.Mid(nOldPos, nPos - nOldPos);
		nOldPos = ++nPos;
		int n1, n2, n3, n4;
		str.Replace(_T(';'),_T(' '));
		n1 = n2 = n3 = n4 = -1;
		if (_stscanf(str, _T("%d%d%d%d"), &n1, &n2, &n3, &n4) != 4)
			return bResult;
		rects.push_back(GRect(n1, n2, n3, n4));
		bResult = true;
	}
	return bResult;
}

int CBookmarksView::SearchInContents(GUTF8String& strFind, BOOL& MatchCase, BOOL& WholeWordsOnly, bool Prev)
{
	bool hitBeforeSel = false;
	bool hitAfterSel = false;
	bool firstEntry = true;

	if (m_links.empty())
		return 0;

	HTREEITEM selItem = GetSelectedItem();

	if (!selItem) 
		hitAfterSel = true;

	list<BookmarkInfo>::iterator itStart;
	list<BookmarkInfo>::iterator itEnd;

	if (Prev)
	{
		itStart = --m_links.end();
		itEnd = m_links.begin();
	}
	else
	{
		itStart = m_links.begin();
		itEnd = --m_links.end();
	}

	list<BookmarkInfo>::iterator it = itStart;

	do
	{
		if (!firstEntry)
			Prev ? --it : ++it;

		firstEntry = false;

		HTREEITEM hItem = it->hIt;
		TreeNode* pNode = reinterpret_cast<TreeNode*>(hItem);

		if (hItem == selItem) 
		{
			hitAfterSel = true;
			//continue;
		}

		GUTF8String strTitleUTF8 = MatchCase ? MakeUTF8String(pNode->strLabel) : MakeUTF8String(pNode->strLabel).upcase();

		int nPos = 0;		
		for(;;)
		{
			nPos = strTitleUTF8.search(strFind, nPos);
			if (nPos == -1)
				break;
			int nEnd = nPos + strFind.length();
			if (!WholeWordsOnly || ((nPos == 0 || strTitleUTF8[nPos - 1] == 0x20) && 
				(nEnd == strTitleUTF8.length() || strTitleUTF8[nEnd] == 0x20)))
				break;
			nPos = nEnd;
		}

		if (nPos == -1)
			continue;
		hitBeforeSel = true;


		if (!hitAfterSel || hItem == selItem) 
			continue;

		ExpandParent(hItem);
		SelectItem(hItem);
		return 1;	// совпадение есть	
	} while (it != itEnd);

	if (hitBeforeSel && selItem) 
	{		
		SelectNode(NULL);
		return 2; // совпадения есть выше по дереву
	}
	return 0; // совпадений нет
}





void CBookmarksView::SearchAllInContents(CBookmarksView* contentsTree, GUTF8String& strFind, BOOL& MatchCase, BOOL& WholeWordsOnly, int& nResult)
{
	BeginBatchUpdate();
	DeleteAllItems();
	m_links.clear();
	list<BookmarkInfo>::iterator it;
	for (it = contentsTree->m_links.begin(); it != contentsTree->m_links.end(); ++it)
	{
		TreeNode* pNode = reinterpret_cast<TreeNode*>(it->hIt);
		GUTF8String strTitleUTF8 = MatchCase ? MakeUTF8String(pNode->strLabel) : MakeUTF8String(pNode->strLabel).upcase();
			
		int nPos = 0;		
		for(;;)
		{
			nPos = strTitleUTF8.search(strFind, nPos);
			if (nPos == -1)
				break;
			int nEnd = nPos + strFind.length();
			if (!WholeWordsOnly || ((nPos == 0 || strTitleUTF8[nPos - 1] == 0x20) && 
				(nEnd == strTitleUTF8.length() || strTitleUTF8[nEnd] == 0x20)))
				break;
			nPos = nEnd;
		}
		if (nPos == -1)
			continue;
		HTREEITEM hItem = InsertItem(pNode->strLabel, 0, 1, TVI_ROOT);
		m_links.push_back(BookmarkInfo());
		BookmarkInfo& info = m_links.back();
		info.strURL = it->strURL;
		info.pBookmark = it->pBookmark;
		info.hIt = it->hIt;

		SetItemData(hItem, (DWORD_PTR)&info, pNode->nLink);
		++nResult;
	}
	EndBatchUpdate();
}

void CBookmarksView::LoadUserBookmarks()
{
	BeginBatchUpdate();
	DeleteAllItems();
	m_links.clear();

	DocSettings* pSettings = m_pSource->GetSettings();

	list<Bookmark>::iterator it;
	for (it = pSettings->bookmarks.begin(); it != pSettings->bookmarks.end(); ++it)
		AddBookmark(*it, TVI_ROOT);

	EndBatchUpdate();
}

//void CBookmarksView::AddBookmarks(const GPList<DjVmNav::DjVuBookMark>& bookmarks,
//	HTREEITEM hParent, GPosition& pos, int nCount)
//{
//	for (int i = 0; i < nCount && !!pos; ++i)
//	{
//		const GP<DjVmNav::DjVuBookMark> bm = bookmarks[pos];
//
//		bool hasLink = true;
//
//		CString strTitle = MakeCString(bm->displayname);
//
//		HTREEITEM hItem = InsertItem(strTitle, 0, 1, hParent);
//		m_links.push_back(BookmarkInfo());
//		BookmarkInfo& info = m_links.back();
//
//		info.strURL = bm->url;
//		info.pBookmark = NULL;
//		if (info.strURL.length() == 0) 
//			hasLink = false;
//
//		info.hIt = hItem;
//		SetItemData(hItem, (DWORD_PTR)&info, MakeCString(info.strURL));
//		AddBookmarks(bookmarks, hItem, ++pos, bm->count);
//	}
//}

void CBookmarksView::AddBookmarks(const GPList<DjVmNav::DjVuBookMark>& bookmarks,
	HTREEITEM hParent, GPosition& pos, int nCount)
{
	for (int i = 0; i < nCount && !!pos; ++i)
	{
		const GP<DjVmNav::DjVuBookMark> bm = bookmarks[pos];

		//bool hasLink = true;
		CString strTitle = MakeCString(bm->displayname);

		HTREEITEM hItem = InsertItem(strTitle, 0, 1, hParent);
		m_links.push_back(BookmarkInfo());
		BookmarkInfo& info = m_links.back();
		m_contents.push_back(Bookmark());

		Bookmark& bookmark = m_contents.back();
		bookmark.nLinkType = Bookmark::URL;
		bookmark.strURL = bm->url;
		bookmark.strTitle = bm->displayname;

		info.strURL = bm->url;
		//info.pBookmark = NULL;
		info.pBookmark = &bookmark;
		//if (info.strURL.length() == 0) 
		//	hasLink = false;

		info.hIt = hItem;
		SetItemData(hItem, (DWORD_PTR)&info, MakeCString(info.strURL));
		AddBookmarks(bookmarks, hItem, ++pos, bm->count);
	}
}

void CBookmarksView::AddBookmark(Bookmark& bookmark)
{
	HTREEITEM hItem = AddBookmark(bookmark, TVI_ROOT);
	SelectItem(hItem);
}

HTREEITEM CBookmarksView::AddBookmark(Bookmark& bookmark, HTREEITEM hParent)
{
	CString strTitle = MakeCString(bookmark.strTitle);
	HTREEITEM hItem = InsertItem(strTitle, 0, 1, hParent);
	TreeNode* pNode = reinterpret_cast<TreeNode*>(hItem);

	m_links.push_back(BookmarkInfo());
	BookmarkInfo& info = m_links.back();
	info.pBookmark = &bookmark;
	info.hIt = hItem;
	pNode->dwUserData = (DWORD_PTR) &info;
	UpdateBookmarkLink(pNode);

	list<Bookmark>::iterator it;
	for (it = bookmark.children.begin(); it != bookmark.children.end(); ++it)
		AddBookmark(*it, hItem);

	return hItem;
}

void CBookmarksView::GoToBookmark(HTREEITEM hItem)
{
	BookmarkInfo* pInfo = (BookmarkInfo*) GetItemData(hItem);
	if (pInfo->pBookmark != NULL)
	{
		if (pInfo->pBookmark->HasLink())
			UpdateObservers(BookmarkMsg(BOOKMARK_CLICKED, pInfo->pBookmark));
	}
	else
	{
		if (pInfo->strURL.length() > 0)
			UpdateObservers(LinkClicked(pInfo->strURL));
	}
}

void CBookmarksView::OnSelChanged(NMHDR* pNMHDR, LRESULT* pResult)
{
	LPNMTREEVIEW pNMTreeView = reinterpret_cast<LPNMTREEVIEW>(pNMHDR);

	if (pNMTreeView->action == TVC_BYMOUSE)
	{
		HTREEITEM hItem = pNMTreeView->itemNew.hItem;
		if (hItem != NULL)
			GoToBookmark(hItem);
	}

	*pResult = 0;
}

void CBookmarksView::OnItemClicked(NMHDR* pNMHDR, LRESULT* pResult)
{
	LPNMTREEVIEW pNMTreeView = reinterpret_cast<LPNMTREEVIEW>(pNMHDR);

	if (pNMTreeView->action == TVC_BYMOUSE)
	{
		HTREEITEM hItem = pNMTreeView->itemNew.hItem;
		if (hItem != NULL)
			GoToBookmark(hItem);
	}

	*pResult = 0;
}

void CBookmarksView::OnKeyDown(NMHDR* pNMHDR, LRESULT* pResult)
{
	LPNMTVKEYDOWN pTVKeyDown = reinterpret_cast<LPNMTVKEYDOWN>(pNMHDR);

	if (pTVKeyDown->wVKey == VK_RETURN || pTVKeyDown->wVKey == VK_SPACE)
	{
		HTREEITEM hItem = GetSelectedItem();
		if (hItem != NULL)
			GoToBookmark(hItem);

		*pResult = 0;
	}
	else
		*pResult = 1;
}

void CBookmarksView::OnUpdate(const Observable* source, const Message* message)
{
	if (message->code == APP_SETTINGS_CHANGED)
	{
		SetWrapLabels(theApp.GetAppSettings()->bWrapLongBookmarks);
	}
}

void CBookmarksView::OnContextMenu(CWnd* pWnd, CPoint point)
{
	TreeNode* pNode = m_pSelection;
	if (m_bOutline && pWnd == this)
	{
		CRect rcView = ::GetClientRect(this);
		ClientToScreen(rcView);
		if (!rcView.PtInRect(point) && pNode != NULL && pNode != m_pRoot)
		{
			point = CPoint(pNode->rcLabel.left + 2, pNode->rcLabel.bottom)
					+ rcView.TopLeft() - GetScrollPosition();
		}
		ShowOutlineMenu(pNode, point);
		return;
	}
	if (!m_bEnableEditing || pNode == NULL || pNode == m_pRoot)
		return;

	CRect rcClient = ::GetClientRect(this);
	ClientToScreen(rcClient);

	if (!rcClient.PtInRect(point))
	{
		point = CPoint(pNode->rcLabel.left + 2, pNode->rcLabel.bottom)
				+ rcClient.TopLeft() - GetScrollPosition();
	}

	CMenu menu;
	menu.LoadMenu(IDR_POPUP);

	CMenu* pPopup = menu.GetSubMenu(1);
	ASSERT(pPopup != NULL);

	if (pNode->pNext == NULL)
		pPopup->EnableMenuItem(ID_BOOKMARK_MOVEDOWN, MF_BYCOMMAND | MF_DISABLED | MF_GRAYED);
	if (pNode->pParent->pChild == pNode)
		pPopup->EnableMenuItem(ID_BOOKMARK_MOVEUP, MF_BYCOMMAND | MF_DISABLED | MF_GRAYED);

	int nCommand = pPopup->TrackPopupMenu(TPM_LEFTBUTTON | TPM_RIGHTBUTTON | TPM_RETURNCMD,
			point.x, point.y, this);

	switch (nCommand)
	{
	case ID_BOOKMARK_DELETE_ALL:
		DeleteAllBookmarks();
		break;

	case ID_BOOKMARK_DELETE:
		DeleteBookmark(pNode);
		break;
	
	case ID_BOOKMARK_RENAME:
		RenameBookmark(pNode);
		break;

	case ID_BOOKMARK_SETDESTINATION:
		SetBookmarkDestination(pNode);
		break;

	case ID_BOOKMARK_MOVEUP:
	case ID_BOOKMARK_MOVEDOWN:
		MoveBookmark(pNode, nCommand == ID_BOOKMARK_MOVEUP);
		break;
	}
}

void CBookmarksView::Clear()
{
	BeginBatchUpdate();
	DeleteAllItems();
	m_links.clear();
	EndBatchUpdate();
}

TextPath CBookmarksView::GetOutlinePath(TreeNode* pNode) const
{
	TextPath path;
	for (; pNode != NULL && pNode != m_pRoot; pNode = pNode->pParent)
	{
		int nIndex = 0;
		for (TreeNode* pPrev = pNode->pParent->pChild; pPrev != pNode; pPrev = pPrev->pNext)
			++nIndex;
		path.insert(path.begin(), nIndex);
	}
	return path;
}

CBookmarksView::TreeNode* CBookmarksView::FindOutlineNode(const TextPath& path) const
{
	TreeNode* pNode = m_pRoot;
	for (size_t i = 0; i < path.size() && pNode != NULL; ++i)
	{
		pNode = pNode->pChild;
		for (int j = 0; j < path[i] && pNode != NULL; ++j)
			pNode = pNode->pNext;
	}
	return pNode == m_pRoot ? NULL : pNode;
}

void CBookmarksView::ReloadContents()
{
	TextPath selected = GetOutlinePath(m_pSelection);

	// Items can be moved, so remember them by their titles
	set<pair<CString, CString> > expanded;
	vector<TreeNode*> nodes(1, m_pRoot);
	while (!nodes.empty())
	{
		TreeNode* pNode = nodes.back();
		nodes.pop_back();
		if (pNode != m_pRoot && !pNode->bCollapsed)
			expanded.insert(make_pair(pNode->strLabel, pNode->nLink));
		for (TreeNode* pChild = pNode->pChild; pChild != NULL; pChild = pChild->pNext)
			nodes.push_back(pChild);
	}

	LoadContents();

	BeginBatchUpdate();
	nodes.push_back(m_pRoot);
	while (!nodes.empty())
	{
		TreeNode* pNode = nodes.back();
		nodes.pop_back();
		if (pNode != m_pRoot && pNode->HasChildren()
				&& expanded.find(make_pair(pNode->strLabel, pNode->nLink)) != expanded.end())
			ExpandNode(pNode);
		for (TreeNode* pChild = pNode->pChild; pChild != NULL; pChild = pChild->pNext)
			nodes.push_back(pChild);
	}
	EndBatchUpdate();
	ShowOutlineItem(selected);
	Invalidate();
}

bool CBookmarksView::ApplyOutline(vector<OutlineItem>& items, const TextPath& path)
{
	DetachPositions(items);
	if (!m_pSource->SetOutline(items))
	{
		AfxMessageBox(IDS_OUTLINE_TOO_LARGE, MB_ICONEXCLAMATION | MB_OK);
		return false;
	}

	// The tree is already loaded again
	ShowOutlineItem(path);
	return true;
}

void CBookmarksView::ShowOutlineItem(const TextPath& path)
{
	// The item or its closest parent which exists
	TextPath current = path;
	TreeNode* pNode = FindOutlineNode(current);
	while (pNode == NULL && !current.empty())
	{
		current.pop_back();
		pNode = FindOutlineNode(current);
	}
	if (pNode != NULL)
	{
		ExpandParent(reinterpret_cast<HTREEITEM>(pNode));
		SelectNode(pNode);
	}
}

void CBookmarksView::ShowOutlineMenu(TreeNode* pNode, CPoint point)
{
	CMenu menu;
	menu.LoadMenu(IDR_POPUP);
	CMenu* pPopup = menu.GetSubMenu(6);
	ASSERT(pPopup != NULL);

	vector<OutlineItem> items;
	m_pSource->GetOutline(items);
	AttachPositions(items);
	TextPath path = GetOutlinePath(pNode);

	static const UINT nMoves[] = { ID_BOOKMARK_MOVEUP, ID_BOOKMARK_MOVEDOWN, ID_OUTLINE_IN, ID_OUTLINE_OUT };
	for (int i = 0; i < 4; ++i)
	{
		vector<OutlineItem> copy = items;
		TextPath copyPath = path;
		if (!MoveOutlineItem(copy, copyPath, static_cast<OutlineMove>(MoveUp + i)))
			pPopup->EnableMenuItem(nMoves[i], MF_BYCOMMAND | MF_DISABLED | MF_GRAYED);
	}
	if (path.empty())
	{
		pPopup->EnableMenuItem(ID_BOOKMARK_RENAME, MF_BYCOMMAND | MF_DISABLED | MF_GRAYED);
		pPopup->EnableMenuItem(ID_BOOKMARK_DELETE, MF_BYCOMMAND | MF_DISABLED | MF_GRAYED);
		pPopup->EnableMenuItem(ID_BOOKMARK_SETDESTINATION, MF_BYCOMMAND | MF_DISABLED | MF_GRAYED);
	}
	if (!m_pSource->CanUndo())
		pPopup->EnableMenuItem(ID_EDIT_UNDO, MF_BYCOMMAND | MF_DISABLED | MF_GRAYED);

	int nCommand = pPopup->TrackPopupMenu(TPM_LEFTBUTTON | TPM_RIGHTBUTTON | TPM_RETURNCMD,
			point.x, point.y, this);
	if (nCommand == ID_EDIT_UNDO)
		m_pSource->Undo();
	else if (nCommand != 0)
		OnOutlineCommand(nCommand);
}

void CBookmarksView::OnOutlineCommand(int nCommand)
{
	if (!m_pSource->CanEdit())
	{
		AfxMessageBox(IDS_CANNOT_EDIT_DOCUMENT, MB_ICONINFORMATION | MB_OK);
		return;
	}

	vector<OutlineItem> items;
	m_pSource->GetOutline(items);
	bool bPositions = AttachPositions(items);
	TextPath path = GetOutlinePath(m_pSelection);
	OutlineItem* pItem = FindOutlineItem(items, path);

	CDjVuView* pView = (CDjVuView*) GetTopLevelFrame()->GetActiveView();
	int nCurrentPage = (pView != NULL ? pView->GetCurrentPage() : 0);
	bool bChanged = false;
	bool bExpanded = (m_pSelection != NULL && !m_pSelection->bCollapsed);

	if (nCommand == ID_OUTLINE_ADD || nCommand == ID_BOOKMARK_RENAME)
	{
		bool bAdd = (nCommand == ID_OUTLINE_ADD);
		if (!bAdd && pItem == NULL)
			return;
		CBookmarkDlg dlg(bAdd ? IDS_ADD_OUTLINE_ITEM : IDS_RENAME_OUTLINE_ITEM);
		if (!bAdd)
		{
			dlg.m_strTitle = MakeCString(pItem->strTitle);
			int nPage = (pItem->strURL.length() > 0 ? m_pSource->GetUrlToPagenum(pItem->strURL) : -1);
			dlg.EnablePage(nPage, m_pSource->GetPageCount());
		}
		bool bNothingToDo = true;
		if (dlg.DoModal() == IDOK)
		{
			dlg.m_strTitle.Replace(_T("\r\n"), _T(" "));
			dlg.m_strTitle.Trim();
			GUTF8String strTitle = MakeUTF8String(dlg.m_strTitle);
			if (bAdd && strTitle.length() > 0 && bPositions)
			{
				OutlineItem item;
				item.strTitle = strTitle;
				item.strURL = m_pSource->GetPageURL(nCurrentPage);
				bChanged = InsertOutlineItem(items, path, item);
			}
			else if (!bAdd && strTitle.length() > 0)
			{
				// One change, so that it can be undone at once
				if (strTitle != pItem->strTitle)
				{
					pItem->strTitle = strTitle;
					bChanged = true;
				}
				if (dlg.IsPageChanged())
				{
					SetOutlineItemURL(*pItem, m_pSource->GetPageURL(dlg.GetPage()));
					bChanged = true;
				}
			}
			bNothingToDo = (!bAdd && strTitle.length() > 0 && !bChanged);
		}
		SetFocus();
		if (bNothingToDo)
			return;
	}
	else if (pItem != NULL && nCommand == ID_BOOKMARK_SETDESTINATION)
	{
		SetOutlineItemURL(*pItem, m_pSource->GetPageURL(nCurrentPage));
		bChanged = true;
	}
	else if (bPositions)
	{
		if (nCommand == ID_BOOKMARK_DELETE)
			bChanged = DeleteOutlineItem(items, path);
		else if (nCommand == ID_BOOKMARK_MOVEUP)
			bChanged = MoveOutlineItem(items, path, MoveUp);
		else if (nCommand == ID_BOOKMARK_MOVEDOWN)
			bChanged = MoveOutlineItem(items, path, MoveDown);
		else if (nCommand == ID_OUTLINE_IN)
			bChanged = MoveOutlineItem(items, path, MoveIn);
		else if (nCommand == ID_OUTLINE_OUT)
			bChanged = MoveOutlineItem(items, path, MoveOut);
	}

	if (bChanged)
	{
		bool bEdited = (nCommand == ID_BOOKMARK_RENAME || nCommand == ID_BOOKMARK_SETDESTINATION);
		if (ApplyOutline(items, path) && bEdited && bExpanded)
		{
			// ReloadContents could not recognize it by the title and the link
			TreeNode* pNode = FindOutlineNode(path);
			if (pNode != NULL && pNode->HasChildren())
				ExpandNode(pNode);
		}
	}
	else
		::MessageBeep(MB_OK);
}

BOOL CBookmarksView::PreTranslateMessage(MSG* pMsg)
{
	// Keys are also listed in the window with commands, see CommandList.cpp
	if (m_bOutline && pMsg->message == WM_KEYDOWN && pMsg->hwnd == m_hWnd)
	{
		int nCommand = 0;
		if (::GetKeyState(VK_CONTROL) < 0 && ::GetKeyState(VK_SHIFT) >= 0)
		{
			switch (pMsg->wParam)
			{
			case VK_UP: nCommand = ID_BOOKMARK_MOVEUP; break;
			case VK_DOWN: nCommand = ID_BOOKMARK_MOVEDOWN; break;
			case VK_RIGHT: nCommand = ID_OUTLINE_IN; break;
			case VK_LEFT: nCommand = ID_OUTLINE_OUT; break;
			}
		}
		else if (pMsg->wParam == VK_F2)
			nCommand = ID_BOOKMARK_RENAME;
		else if (pMsg->wParam == VK_DELETE)
			nCommand = ID_BOOKMARK_DELETE;
		else if (pMsg->wParam == VK_INSERT)
			nCommand = ID_OUTLINE_ADD;

		if (nCommand != 0)
		{
			OnOutlineCommand(nCommand);
			return true;
		}
	}

	return CMyTreeView::PreTranslateMessage(pMsg);
}

LRESULT CBookmarksView::OnShowSettings(WPARAM wParam, LPARAM lParam)
{
	CMenu menu;
	menu.LoadMenu(IDR_POPUP);

	CMenu* pPopup = menu.GetSubMenu(3);
	ASSERT(pPopup != NULL);

	CRect rcButton = (LPRECT) lParam;
	TPMPARAMS tpm;
	tpm.cbSize = sizeof(tpm);
	tpm.rcExclude = rcButton;

	bool bCanToggleTopLevel = false;
	bool bExpandTopLevel = true;
	for (TreeNode* pNode = m_pRoot->pChild; pNode != NULL; pNode = pNode->pNext)
	{
		if (pNode->pChild != NULL)
		{
			bCanToggleTopLevel = true;
			if (!pNode->bCollapsed)
				bExpandTopLevel = false;
		}
	}

	CString strToggle;
	AfxExtractSubString(strToggle, LoadString(IDS_BOOKMARK_TOP_LEVEL), bExpandTopLevel ? 0 : 1);
	pPopup->ModifyMenu(ID_BOOKMARK_TOP_LEVEL, MF_BYCOMMAND | MF_STRING,
			ID_BOOKMARK_TOP_LEVEL, strToggle);
	if (!bCanToggleTopLevel)
	{
		pPopup->EnableMenuItem(ID_BOOKMARK_TOP_LEVEL, MF_BYCOMMAND | MF_DISABLED | MF_GRAYED);
		pPopup->EnableMenuItem(ID_BOOKMARK_ALL_LEVEL, MF_BYCOMMAND | MF_DISABLED | MF_GRAYED);
	}
	else if (!HasCollapsedChildren(m_pRoot->pChild))
		pPopup->EnableMenuItem(ID_BOOKMARK_ALL_LEVEL, MF_BYCOMMAND | MF_DISABLED | MF_GRAYED);

	if (theApp.GetAppSettings()->bFindBookmarkTitle)
		pPopup->CheckMenuItem(ID_SEARCH_BOOKMARK_TITLE, MF_BYCOMMAND | MF_CHECKED);

	if (theApp.GetAppSettings()->bWrapLongBookmarks)
		pPopup->CheckMenuItem(ID_BOOKMARK_WRAP, MF_BYCOMMAND | MF_CHECKED);

	int nID = ::TrackPopupMenuEx(pPopup->m_hMenu, TPM_LEFTBUTTON | TPM_RIGHTBUTTON | TPM_RETURNCMD,
			rcButton.left, rcButton.bottom, m_hWnd, &tpm);

	if (nID == ID_BOOKMARK_WRAP)
	{
		theApp.GetAppSettings()->bWrapLongBookmarks = !theApp.GetAppSettings()->bWrapLongBookmarks;
		theApp.UpdateObservers(APP_SETTINGS_CHANGED);
	}
	else if (nID == ID_SEARCH_BOOKMARK_TITLE)
	{
		theApp.GetAppSettings()->bFindBookmarkTitle = !theApp.GetAppSettings()->bFindBookmarkTitle;
	}
	else if (nID == ID_BOOKMARK_TOP_LEVEL && bCanToggleTopLevel)
	{
		BeginBatchUpdate();
		for (TreeNode* pNode = m_pRoot->pChild; pNode != NULL; pNode = pNode->pNext)
		{
			ExpandNode(pNode, bExpandTopLevel);
			if (bExpandTopLevel && pNode->pChild != NULL)
			{
				for (TreeNode* pChildNode = pNode->pChild; pChildNode != NULL; pChildNode = pChildNode->pNext)
					ExpandNode(pChildNode, false);
			}
		}
		EndBatchUpdate();
	}
	else if (nID == ID_BOOKMARK_ALL_LEVEL && bCanToggleTopLevel)
	{
		BeginBatchUpdate();
		for (TreeNode* pNode = m_pRoot->pChild; pNode != NULL; pNode = pNode->pNext)
			ExpandNode(pNode, true, true);
		EndBatchUpdate();
	}
	return 0;
}

void CBookmarksView::DeleteBookmark(TreeNode* pNode)
{
	if (pNode == NULL)
		return;

	BookmarkInfo* pInfo = (BookmarkInfo*) pNode->dwUserData;
	if (pInfo->pBookmark == NULL)
		return;

	if (AfxMessageBox(IDS_PROMPT_BOOKMARK_DELETE, MB_ICONEXCLAMATION | MB_YESNO) == IDYES)
	{
		Bookmark* pBm = pInfo->pBookmark;
		vector<TreeNode*> stack(1, pNode);
		while (!stack.empty())
		{
			TreeNode* cur = stack.back();
			stack.pop_back();
			for (TreeNode* c = cur->pChild; c != NULL; c = c->pNext)
				stack.push_back(c);
			BookmarkInfo* ci = (BookmarkInfo*) cur->dwUserData;
			if (ci != NULL)
			{
				ci->hIt = NULL;
				ci->pBookmark = NULL;
				ci->strURL.empty();
			}
		}
		m_pSource->GetSettings()->DeleteBookmark(pBm);
		DeleteItem((HTREEITEM) pNode);
	}

	SetFocus();
}

int CBookmarksView::GetBookmarksCount()
{
	int nCount = 0;
	list<BookmarkInfo>::iterator it;
	for (it = m_links.begin(); it != m_links.end(); ++it)
	{
		if (it->hIt != NULL && it->pBookmark != NULL)
			nCount++;
	}
	return nCount;
}

void CBookmarksView::DeleteAllBookmarks()
{
	if (AfxMessageBox(IDS_PROMPT_BOOKMARK_DELETE_ALL, MB_ICONEXCLAMATION | MB_YESNO) == IDYES)
	{
		list<BookmarkInfo>::iterator it;
		for (it = m_links.begin(); it != m_links.end(); ++it)
		{
			TreeNode* pNode = reinterpret_cast<TreeNode*>(it->hIt);
			if (pNode == NULL || it->pBookmark == NULL)
				continue;

			Bookmark* pBm = it->pBookmark;
			vector<TreeNode*> stack(1, pNode);
			while (!stack.empty())
			{
				TreeNode* cur = stack.back();
				stack.pop_back();
				for (TreeNode* c = cur->pChild; c != NULL; c = c->pNext)
					stack.push_back(c);
				BookmarkInfo* ci = (BookmarkInfo*) cur->dwUserData;
				if (ci != NULL)
				{
					ci->hIt = NULL;
					ci->pBookmark = NULL;
					ci->strURL.empty();
				}
			}
			m_pSource->GetSettings()->DeleteBookmark(pBm);
			DeleteItem((HTREEITEM) pNode);
		}
	}

	SetFocus();
}

void CBookmarksView::RenameBookmark(TreeNode* pNode)
{
	if (pNode == NULL)
		return;

	BookmarkInfo* pInfo = (BookmarkInfo*) pNode->dwUserData;
	if (pInfo->pBookmark == NULL)
		return;

	CBookmarkDlg dlg(IDS_RENAME_BOOKMARK);
	dlg.m_strTitle = pNode->strLabel;

	Bookmark& bookmark = *pInfo->pBookmark;
	int nPage = bookmark.nPage;
	if (bookmark.nLinkType == Bookmark::URL)
		nPage = (bookmark.strURL.length() > 0 ? m_pSource->GetUrlToPagenum(bookmark.strURL) : -1);
	dlg.EnablePage(nPage, m_pSource->GetPageCount());

	if (dlg.DoModal() == IDOK)
	{
		// The exact place is kept if the page is the same
		if (dlg.IsPageChanged())
		{
			bookmark.SetPage(dlg.GetPage());
			UpdateBookmarkLink(pNode);
		}
		pNode->strLabel = dlg.m_strTitle;
		pInfo->pBookmark->strTitle = MakeUTF8String(dlg.m_strTitle);
		RecalcLayout();
	}

	SetFocus();
}

void CBookmarksView::SetBookmarkDestination(TreeNode* pNode)
{
	if (pNode == NULL)
		return;

	BookmarkInfo* pInfo = (BookmarkInfo*) pNode->dwUserData;
	if (pInfo->pBookmark == NULL)
		return;

	if (AfxMessageBox(IDS_PROMPT_BOOKMARK_DESTINATION, MB_ICONEXCLAMATION | MB_YESNO) == IDYES)
	{
		CDjVuView* pView = (CDjVuView*) GetTopLevelFrame()->GetActiveView();
		ASSERT(pView != NULL);
		pView->CreateBookmarkFromView(*pInfo->pBookmark);
		UpdateBookmarkLink(pNode);
	}

	SetFocus();
}

void CBookmarksView::UpdateBookmarkLink(TreeNode* pNode)
{
	BookmarkInfo* pInfo = (BookmarkInfo*) pNode->dwUserData;
	pInfo->strURL = pInfo->pBookmark->strURL;
	pNode->nLink = (pInfo->strURL.length() > 0 ? MakeCString(pInfo->strURL)
			: FormatString(_T("#%d"), pInfo->pBookmark->nPage + 1));
}

void CBookmarksView::OnMenuSelect(UINT nItemID, UINT nFlags, HMENU hSysMenu)
{
	CMyTreeView::OnMenuSelect(nItemID, nFlags, hSysMenu);

	GetTopLevelFrame()->SendMessage(WM_MENUSELECT, MAKEWPARAM(nItemID, nFlags),
			(LPARAM) hSysMenu);
}

void CBookmarksView::OnEnterIdle(UINT nWhy, CWnd* pWho)
{
	CMyTreeView::OnEnterIdle(nWhy, pWho);

	GetTopLevelFrame()->SendMessage(WM_ENTERIDLE, nWhy, (LPARAM) pWho->GetSafeHwnd());
}

void CBookmarksView::MoveBookmark(TreeNode* pNode, bool bUp)
{
	if (pNode == m_pRoot)
		return;

	TreeNode* pSwapNode = pNode->pNext;
	if (bUp)
	{
		pSwapNode = pNode->pParent->pChild;
		while (pSwapNode != NULL && pSwapNode != pNode && pSwapNode->pNext != NULL && pSwapNode->pNext != pNode)
			pSwapNode = pSwapNode->pNext;
	}
	if (pSwapNode == NULL || pSwapNode == pNode)
		return;

	BookmarkInfo* pInfo = (BookmarkInfo*) pNode->dwUserData;
	BookmarkInfo* pSwapInfo = (BookmarkInfo*) pSwapNode->dwUserData;

	pInfo->pBookmark->swap(*pSwapInfo->pBookmark);
	swap(pNode->strLabel, pSwapNode->strLabel);
	UpdateBookmarkLink(pNode);
	UpdateBookmarkLink(pSwapNode);

	// Children move together with their bookmarks
	swap(pNode->pChild, pSwapNode->pChild);
	swap(pNode->pLastChild, pSwapNode->pLastChild);
	swap(pNode->bCollapsed, pSwapNode->bCollapsed);
	for (TreeNode* pChild = pNode->pChild; pChild != NULL; pChild = pChild->pNext)
		pChild->pParent = pNode;
	for (TreeNode* pChild = pSwapNode->pChild; pChild != NULL; pChild = pChild->pNext)
		pChild->pParent = pSwapNode;

	RecalcLayout();
	SelectNode(pSwapNode);
}

int CBookmarksView::OnMouseActivate(CWnd* pDesktopWnd, UINT nHitTest, UINT message)
{
	// From MFC: CView::OnMouseActivate
	// Don't call CFrameWnd::SetActiveView

	int nResult = CWnd::OnMouseActivate(pDesktopWnd, nHitTest, message);
	if (nResult == MA_NOACTIVATE || nResult == MA_NOACTIVATEANDEAT)
		return nResult;

	if (message == WM_LBUTTONDOWN)
	{
		// set focus to this view, but don't notify the parent frame
		OnActivateView(true, this, this);
	}

	return nResult;
}