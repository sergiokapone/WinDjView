//	WinDjView
//	Editing of links and other annotations which are stored in a document.
//
//	This program is free software; you can redistribute it and/or modify
//	it under the terms of the GNU General Public License as published by
//	the Free Software Foundation; either version 2 of the License, or
//	(at your option) any later version.

#pragma once

#include "libdjvu/GMapAreas.h"

// There is no user interface here, so everything can be tested separately.
//
// Annotations of a page are a text with expressions in brackets. Only map areas
// (links, highlights, notes) can be changed. Other expressions, and attributes
// which are not known here, are kept as they are.
typedef vector<string> AnnoItems;

// Adds the expressions of one chunk. Returns false if the text cannot be
// understood in exactly the same way as the library does; such annotations
// must not be changed.
bool ParseAnnotations(const string& strChunk, AnnoItems& items);
string JoinAnnotations(const AnnoItems& items);

// NULL if the item is not an area or if it is damaged, so that it is not shown
GP<GMapArea> GetMapArea(const string& strItem);

// The item with the same shape, address and comment. Returns -1 if there is
// none, and the last one, which is drawn above the others, if there are many.
int FindMapArea(const AnnoItems& items, const GP<GMapArea>& pArea);

struct AreaChange
{
	enum Field
	{
		URL = 1,
		Comment = 2,
		Rect = 4,           // Rectangles, ovals and text only
		Border = 8,         // Borders with a shadow are for rectangles only
		BorderVisible = 16,
		Fill = 32,          // Rectangles and text only
		Opacity = 64,       // The same
		Look = Border | BorderVisible | Fill | Opacity,
		All = URL | Comment | Rect | Look
	};

	AreaChange(int nFields_ = 0)
		: nFields(nFields_), nBorderType(GMapArea::NO_BORDER), dwBorderColor(0), nBorderWidth(3),
		  bBorderVisible(false), bFill(false), dwFillColor(0xFFFF00), nOpacity(50) {}

	int nFields;  // Only these values are used
	GUTF8String strURL;
	GUTF8String strComment;
	GRect rect;  // As it is stored, see DjVuSource::GetStoredRect
	int nBorderType;  // GMapArea::BorderType
	DWORD dwBorderColor;  // 0xRRGGBB
	int nBorderWidth;  // For shadows
	bool bBorderVisible;  // Also without the mouse
	bool bFill;
	DWORD dwFillColor;
	int nOpacity;  // 0 - 100
};

// Fields which have no meaning for the shape of this area are ignored. If the
// area has these values already, its text is not touched at all.
// Returns false and leaves the item as it was if the change is not possible.
bool ChangeMapArea(string& strItem, const AreaChange& change);
// Empty if the change is not possible
string CreateMapArea(const AreaChange& change);

// Changes the look of all areas which are similar to this one: links if it is a
// link, notes if it is a note. Returns the number of changed areas.
int ChangeSimilarAreas(AnnoItems& items, const GP<GMapArea>& pSample, const AreaChange& change);

// Joins neighbouring rectangles which are on one line, for example words
void JoinLineRects(vector<GRect>& rects);
