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
#include "AnnoEdit.h"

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
// Returns the last word of the previous line when pZone is the first word of a
// line and the previous line ends with an empty placeholder word or with the
// hyphenated prefix of pZone (e.g. "lin-" followed by "linear"), provided
// nStart falls inside that prefix (or nStart < 0 to skip the range check).
const DjVuTXT::Zone* FindPrevHyphenWord(const DjVuTXT& text, const DjVuTXT::Zone* pZone, int nStart = -1);

// Lines, words and characters, and also bigger zones without children.
// The text of a line can have a different number of words, the words which
// were not changed keep their places.
bool CanEditTextZone(TextZone& root, const TextPath& path);
bool SetTextZone(TextZone& root, const TextPath& path, const GUTF8String& strText);

// Moves or resizes the zone together with its children. Parents are changed so
// that they contain the zone. The page itself cannot be changed.
bool SetTextZoneRect(TextZone& root, const TextPath& path, const GRect& rect);

// Two borders of a zone and the distance between them, changed one at a time
struct ZoneSpan
{
	enum Part { First, Last, Size };

	ZoneSpan(int nFirst_ = 0, int nLast_ = 0) : nFirst(nFirst_), nLast(nLast_) {}
	int GetSize() const { return nLast - nFirst; }
	bool IsValid() const { return nFirst >= 0 && nLast > nFirst && nLast <= 32767; }
	// With bKeepSize the other border moves as well
	void Set(Part part, int nValue, bool bKeepSize);

	int nFirst, nLast;
};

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

	// Exact place on the page, see AttachPositions()
	GUTF8String strPosition;
	vector<GUTF8String> regions;

	vector<OutlineItem> children;
};

void LoadOutline(const GP<DjVmNav>& pNav, vector<OutlineItem>& items);
// NULL if the outline is empty or cannot be stored in the file
GP<DjVmNav> BuildOutline(const vector<OutlineItem>& items);
bool IsValidOutline(const vector<OutlineItem>& items);

// Some programs keep exact places of items as children of an additional last
// item "bookmarks_showposition". They refer to other items by their order, so
// they should be moved to their items before the outline is changed, and put
// back after that. AttachPositions returns false if they cannot be understood.
bool AttachPositions(vector<OutlineItem>& items);
void DetachPositions(vector<OutlineItem>& items);

// Path has indices of items, as for the text
// The exact place belongs to the old page, so it is removed
void SetOutlineItemURL(OutlineItem& item, const GUTF8String& strURL);
OutlineItem* FindOutlineItem(vector<OutlineItem>& items, const TextPath& path);
enum OutlineMove { MoveUp, MoveDown, MoveIn, MoveOut };
// Up and down: exchange with a sibling. In: becomes the last child of the
// previous sibling. Out: becomes the next sibling of its parent.
// The path is changed to the new place.
bool MoveOutlineItem(vector<OutlineItem>& items, TextPath& path, OutlineMove move);
bool DeleteOutlineItem(vector<OutlineItem>& items, TextPath& path);
// Inserts after the item with the given path, or as the first if it is empty.
// The path is changed to the new item.
bool InsertOutlineItem(vector<OutlineItem>& items, TextPath& path, const OutlineItem& item);


struct DocumentEdits
{
	DocumentEdits() : bOutline(false) {}

	map<int, TextZone> text;
	map<int, AnnoItems> anno;  // All own annotations of the page
	bool bOutline;
	vector<OutlineItem> outline;

	bool IsEmpty() const { return text.empty() && anno.empty() && !bOutline; }
};

bool IsAnnoChunk(const GUTF8String& chkid);
// Annotations which are stored in the page itself. Shared ones, which are in
// other files, do not belong to it. Returns false if they cannot be edited.
bool ReadPageAnnotations(const GP<DataPool>& pPage, AnnoItems& items);

// Writes the document with the changes to a new file and then compares it with
// the original: everything except for the changes must be the same.
// Only single page and bundled documents are supported.
bool WriteEditedDocument(const CString& strSource, const CString& strTarget, const DocumentEdits& edits);
