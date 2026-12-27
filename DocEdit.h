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

#include "Global.h"

// Editing of the text layer and of the outline. There is no user interface
// here, so everything can be tested separately.


// A zone of the text layer: page, column, region, paragraph, line, word, char.
// Children have the same order as in DjVuTXT, so that a path (indices of
// children starting from the page) means the same zone in both.
struct TextZone
{
	TextZone(int nType_ = DjVuTXT::PAGE) : nType(nType_) {}

	int nType;
	GRect rect;
	GUTF8String strText;  // Own text, only if children do not have any
	GUTF8String strTail;  // Separators after the text
	vector<TextZone> children;

	bool HasOwnText() const { return strText.length() > 0; }
	GUTF8String GetText() const;  // One line, without separators
};

typedef vector<int> TextPath;

bool LoadTextZones(const GP<DjVuTXT>& pText, TextZone& root);
GP<DjVuTXT> BuildText(const TextZone& root);

TextZone* FindTextZone(TextZone& root, const TextPath& path);
const DjVuTXT::Zone* FindTextZone(const DjVuTXT::Zone& root, const TextPath& path);
// The deepest zone with the given point
bool FindTextPath(const DjVuTXT::Zone& root, int x, int y, TextPath& path);
// The deepest zone with the given position in the text
bool FindTextPath(const DjVuTXT::Zone& root, int nPos, TextPath& path);

// Lines, words and characters, and also bigger zones without children.
// The text of a line can have a different number of words, the words which
// were not changed keep their places.
bool CanEditTextZone(TextZone& root, const TextPath& path);
bool SetTextZone(TextZone& root, const TextPath& path, const GUTF8String& strText);

// Joins the zone with the next one (or with the previous one if it is the
// last). The path is changed to the resulting zone.
bool MergeTextZone(TextZone& root, TextPath& path);

// Deletes the zone and its parents which became empty. The path is changed to
// the zone which should be selected next.
bool DeleteTextZone(TextZone& root, TextPath& path);


struct OutlineItem
{
	GUTF8String strTitle;
	GUTF8String strURL;
	vector<OutlineItem> children;
};

void LoadOutline(const GP<DjVmNav>& pNav, vector<OutlineItem>& items);
// NULL if the outline is empty or cannot be stored in the file
GP<DjVmNav> BuildOutline(const vector<OutlineItem>& items);
bool IsValidOutline(const vector<OutlineItem>& items);


struct DocumentEdits
{
	DocumentEdits() : bOutline(false) {}

	map<int, TextZone> text;
	bool bOutline;
	vector<OutlineItem> outline;

	bool IsEmpty() const { return text.empty() && !bOutline; }
};

// Writes the document with the changes to a new file and then compares it with
// the original: everything except for the changes must be the same.
// Only single page and bundled documents are supported.
bool WriteEditedDocument(const CString& strSource, const CString& strTarget, const DocumentEdits& edits);

// Name for a new file in the same folder; the file is created
bool GetTempNameNear(const CString& strPathName, CString& strTemp);
