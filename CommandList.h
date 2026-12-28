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

// All commands of the program with their keys, for the window with the search.
// There is no user interface here, so everything can be tested separately.

struct CommandItem
{
	CommandItem() : nID(0), bEnabled(true), bChecked(false) {}

	UINT nID;  // 0 for keys which work only in their own pane
	CString strName;
	CString strSection;
	CString strKeys;
	CString strHint;
	bool bEnabled;
	bool bChecked;
};

// Names are taken from the menu, keys only from the table of accelerators, so
// that the list is always up to date. Commands which are not in the menu have
// names in their hints: "Hint\nName". Keys which are handled in the code
// (CDjVuView::OnKeyDown and PreTranslateMessage of the panes) are listed in
// CommandList.cpp and in the strings IDS_COMMANDS_KEYS_*.
void LoadCommands(HINSTANCE hInstance, HMENU hMenu, HACCEL hAccel, vector<CommandItem>& items);

CString GetKeyName(BYTE fVirt, WORD nKey);

// All words should be found in the name, section, keys or hint, in any order.
// Items with the words in the name are first. The result has indices of items.
void FindCommands(const vector<CommandItem>& items, const CString& strQuery, vector<int>& result);
