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
#include "resource.h"
#include "CommandList.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif


// Commands which have a separate ID for the keyboard
static const UINT s_aliases[][2] =
{
	{ ID_VIEW_NEXTPAGE_SHORTCUT, ID_VIEW_NEXTPAGE },
	{ ID_VIEW_PREVIOUSPAGE_SHORTCUT, ID_VIEW_PREVIOUSPAGE },
	{ ID_VIEW_FIRSTPAGE_SHORTCUT, ID_VIEW_FIRSTPAGE },
	{ ID_VIEW_LASTPAGE_SHORTCUT, ID_VIEW_LASTPAGE },
	{ ID_VIEW_BACK_SHORTCUT, ID_VIEW_BACK },
	{ ID_VIEW_FORWARD_SHORTCUT, ID_VIEW_FORWARD },
	{ ID_SAVE_SHORTCUT, ID_FILE_SAVE_CHANGES },
};

// Keys from CDjVuView::OnKeyDown which run commands
static const struct { UINT nID; WORD nKey; } s_viewKeys[] =
{
	{ ID_VIEW_GOTO_PAGE, 'G' },
	{ ID_EDIT_FIND, 'F' },
	{ ID_VIEW_WARM_PAPER, 'C' },
	{ ID_VIEW_DARK_PAGES, 'D' },
	{ ID_VIEW_FIRSTPAGE, VK_HOME },
	{ ID_VIEW_LASTPAGE, VK_END },
	{ ID_ZOOM_IN, VK_ADD },
	{ ID_ZOOM_OUT, VK_SUBTRACT },
	{ ID_ZOOM_FITPAGE, VK_MULTIPLY },
};

// "Section\nName\tKeys\nName\tKeys..."
static const UINT s_paneKeys[] = { IDS_COMMANDS_KEYS_DOCUMENT, IDS_COMMANDS_KEYS_CONTENTS, IDS_COMMANDS_KEYS_TEXT };

static CString LoadText(HINSTANCE hInstance, UINT nID)
{
	CString strText;
	if (!strText.LoadString(hInstance, nID))
		strText.Empty();
	return strText;
}

static bool IsListedInMenu(UINT nID)
{
	// Recent files, windows and languages are not commands
	return nID != 0 && !(nID >= ID_FILE_MRU_FILE1 && nID <= ID_FILE_MRU_FILE16)
			&& !(nID >= ID_WINDOW_ACTIVATE_FIRST && nID <= ID_WINDOW_ACTIVATE_LAST)
			&& !(nID >= ID_LANGUAGE_FIRST && nID <= ID_LANGUAGE_LAST);
}

static CString GetMenuText(HMENU hMenu, int nPos)
{
	CString strText;
	int nLength = ::GetMenuString(hMenu, nPos, NULL, 0, MF_BYPOSITION);
	::GetMenuString(hMenu, nPos, strText.GetBuffer(nLength + 1), nLength + 1, MF_BYPOSITION);
	strText.ReleaseBuffer();

	int nTab = strText.Find('\t');
	if (nTab != -1)
		strText = strText.Left(nTab);
	strText.Replace(_T("&&"), _T("\x01"));
	strText.Remove('&');
	strText.Replace(_T("\x01"), _T("&"));
	return strText;
}

static void AddMenu(HINSTANCE hInstance, HMENU hMenu, const CString& strSection,
		vector<CommandItem>& items, map<UINT, size_t>& index)
{
	for (int i = 0; i < ::GetMenuItemCount(hMenu); ++i)
	{
		CString strText = GetMenuText(hMenu, i);
		HMENU hSubMenu = ::GetSubMenu(hMenu, i);
		if (hSubMenu != NULL)
		{
			AddMenu(hInstance, hSubMenu, strSection.IsEmpty() ? strText : strSection + L" \x203A " + strText, items, index);
			continue;
		}

		UINT nID = ::GetMenuItemID(hMenu, i);
		if (!IsListedInMenu(nID) || !index.insert(make_pair(nID, items.size())).second)
			continue;

		CommandItem item;
		item.nID = nID;
		item.strName = strText;
		item.strSection = strSection;
		item.strHint = LoadText(hInstance, nID).SpanExcluding(_T("\n"));
		items.push_back(item);
	}
}

static void AddKey(CString& strKeys, const CString& strKey)
{
	if (!strKeys.IsEmpty())
		strKeys += _T(", ");
	strKeys += strKey;
}

CString GetKeyName(BYTE fVirt, WORD nKey)
{
	static const struct { WORD nKey; LPCWSTR pszName; } names[] =
	{
		{ VK_LEFT, L"\x2190" }, { VK_UP, L"\x2191" }, { VK_RIGHT, L"\x2192" }, { VK_DOWN, L"\x2193" },
		{ VK_HOME, L"Home" }, { VK_END, L"End" }, { VK_PRIOR, L"PgUp" }, { VK_NEXT, L"PgDn" },
		{ VK_INSERT, L"Ins" }, { VK_DELETE, L"Del" }, { VK_TAB, L"Tab" },
		{ VK_ADD, L"Num +" }, { VK_SUBTRACT, L"Num -" }, { VK_MULTIPLY, L"Num *" },
		{ VK_OEM_PLUS, L"=" }, { VK_OEM_MINUS, L"-" }, { VK_OEM_COMMA, L"," },
	};

	CString strName;
	if ((fVirt & FCONTROL) != 0)
		strName += _T("Ctrl+");
	if ((fVirt & FALT) != 0)
		strName += _T("Alt+");
	if ((fVirt & FSHIFT) != 0)
		strName += _T("Shift+");

	if (nKey >= VK_F1 && nKey <= VK_F24)
	{
		CString strKey;
		strKey.Format(_T("F%d"), nKey - VK_F1 + 1);
		return strName + strKey;
	}
	for (size_t i = 0; i < sizeof(names)/sizeof(names[0]); ++i)
		if (names[i].nKey == nKey)
			return strName + names[i].pszName;
	return strName + static_cast<TCHAR>(nKey);
}

// Arrows cannot be written in the resources
static CString ReplaceArrows(const CString& strKeys)
{
	static const LPCWSTR names[][2] = { { L"Left", L"\x2190" }, { L"Up", L"\x2191" }, { L"Right", L"\x2192" }, { L"Down", L"\x2193" } };

	CString strResult, strWord;
	for (int i = 0; i <= strKeys.GetLength(); ++i)
	{
		TCHAR ch = (i < strKeys.GetLength() ? strKeys[i] : 0);
		if (ch != 0 && ch != '+' && ch != ',' && ch != ' ')
		{
			strWord += ch;
			continue;
		}
		for (int j = 0; j < 4; ++j)
			if (strWord == names[j][0])
				strWord = names[j][1];
		strResult += strWord;
		strWord.Empty();
		if (ch != 0)
			strResult += ch;
	}
	return strResult;
}

void LoadCommands(HINSTANCE hInstance, HMENU hMenu, HACCEL hAccel, vector<CommandItem>& items)
{
	items.clear();
	map<UINT, size_t> index;
	AddMenu(hInstance, hMenu, _T(""), items, index);

	vector<ACCEL> keys(::CopyAcceleratorTable(hAccel, NULL, 0));
	if (!keys.empty())
		::CopyAcceleratorTable(hAccel, &keys[0], static_cast<int>(keys.size()));

	for (size_t i = 0; i < keys.size(); ++i)
	{
		UINT nID = keys[i].cmd;
		for (size_t j = 0; j < sizeof(s_aliases)/sizeof(s_aliases[0]); ++j)
			if (s_aliases[j][0] == nID)
				nID = s_aliases[j][1];

		map<UINT, size_t>::iterator it = index.find(nID);
		if (it == index.end())
		{
			CommandItem item;
			item.nID = nID;
			item.strSection = LoadText(hInstance, IDS_COMMANDS_OTHER);
			CString strText = LoadText(hInstance, nID);
			item.strHint = strText.SpanExcluding(_T("\n"));
			item.strName = strText.Mid(strText.Find('\n') + 1);
			it = index.insert(make_pair(nID, items.size())).first;
			items.push_back(item);
		}
		AddKey(items[it->second].strKeys, GetKeyName(keys[i].fVirt, keys[i].key));
	}

	for (size_t i = 0; i < sizeof(s_viewKeys)/sizeof(s_viewKeys[0]); ++i)
	{
		map<UINT, size_t>::iterator it = index.find(s_viewKeys[i].nID);
		if (it != index.end())
			AddKey(items[it->second].strKeys, GetKeyName(FVIRTKEY, s_viewKeys[i].nKey));
	}

	CString strHint = LoadText(hInstance, IDS_COMMANDS_PANE_HINT);
	for (size_t i = 0; i < sizeof(s_paneKeys)/sizeof(s_paneKeys[0]); ++i)
	{
		CString strText = LoadText(hInstance, s_paneKeys[i]);
		int nPos = 0;
		CommandItem item;
		item.strSection = strText.Tokenize(_T("\n"), nPos);
		item.strHint = strHint;
		while (nPos != -1)
		{
			CString strLine = strText.Tokenize(_T("\n"), nPos);
			int nTab = strLine.Find('\t');
			if (nTab == -1)
				continue;
			item.strName = strLine.Left(nTab);
			item.strKeys = ReplaceArrows(strLine.Mid(nTab + 1));
			items.push_back(item);
		}
	}
}

static CString Normalize(const CString& strText)
{
	CString strResult = strText;
	::CharLowerBuff(strResult.GetBuffer(), strResult.GetLength());
	strResult.ReleaseBuffer();
	strResult.Replace(L'\x0451', L'\x0435');  // Russian yo and ye
	return strResult;
}

// Arrows cannot be typed, so they are also found by their names
static CString AddArrowNames(const CString& strKeys)
{
	if (strKeys.FindOneOf(L"\x2190\x2191\x2192\x2193") == -1)
		return strKeys;

	static const LPCWSTR names[][3] =
	{
		{ L"\x2190", L"left", L"\x0432\x043B\x0435\x0432\x043E" },
		{ L"\x2191", L"up", L"\x0432\x0432\x0435\x0440\x0445" },
		{ L"\x2192", L"right", L"\x0432\x043F\x0440\x0430\x0432\x043E" },
		{ L"\x2193", L"down", L"\x0432\x043D\x0438\x0437" },
	};
	CString strResult = strKeys;
	for (int nLanguage = 1; nLanguage < 3; ++nLanguage)
	{
		CString strText = strKeys;
		for (int i = 0; i < 4; ++i)
			strText.Replace(names[i][0], names[i][nLanguage]);
		strResult += _T("\n") + strText;
	}
	return strResult;
}

void FindCommands(const vector<CommandItem>& items, const CString& strQuery, vector<int>& result)
{
	result.clear();
	vector<CString> words;
	CString strNormalized = Normalize(strQuery);
	int nPos = 0;
	while (nPos != -1)
	{
		CString strWord = strNormalized.Tokenize(_T(" \t"), nPos);
		if (!strWord.IsEmpty())
			words.push_back(strWord);
	}

	// The name starts with the first word; all words are in the name; in the
	// section or keys; in the hint
	vector<int> ranks[4];
	for (size_t i = 0; i < items.size(); ++i)
	{
		CString strName = Normalize(items[i].strName);
		CString strMore = Normalize(items[i].strSection + _T("\n") + AddArrowNames(items[i].strKeys));
		CString strHint = Normalize(items[i].strHint);

		int nRank = (words.empty() || strName.Find(words[0]) == 0 ? 0 : 1);
		for (size_t j = 0; j < words.size() && nRank < 4; ++j)
		{
			if (strName.Find(words[j]) != -1)
				continue;
			else if (strMore.Find(words[j]) != -1)
				nRank = max(nRank, 2);
			else
				nRank = (items[i].nID != 0 && strHint.Find(words[j]) != -1 ? 3 : 4);
		}
		if (nRank < 4)
			ranks[nRank].push_back(static_cast<int>(i));
	}
	for (int i = 0; i < 4; ++i)
		result.insert(result.end(), ranks[i].begin(), ranks[i].end());
}
