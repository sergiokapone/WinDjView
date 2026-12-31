//	WinDjView
//	Editing of links and other annotations which are stored in a document.
//
//	This program is free software; you can redistribute it and/or modify
//	it under the terms of the GNU General Public License as published by
//	the Free Software Foundation; either version 2 of the License, or
//	(at your option) any later version.

#include "stdafx.h"
#include "AnnoEdit.h"
#include "libdjvu/ByteStream.h"
#include "libdjvu/DjVuAnno.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif


static bool IsSpace(char c)
{
	return isspace(static_cast<unsigned char>(c)) != 0;
}

static void SkipSpace(const string& str, size_t& i)
{
	while (i < str.length() && IsSpace(str[i]))
		++i;
}

static bool SkipString(const string& str, size_t& i)
{
	for (++i; i < str.length() && str[i] != '"'; ++i)
		if (str[i] == '\\')
			++i;
	return i < str.length() && str[i++] == '"';
}

// Moves to the end of the expression which starts here
static bool SkipElement(const string& str, size_t& i)
{
	if (str[i] == '"')
		return SkipString(str, i);
	if (str[i] == ')')
		return false;
	if (str[i] != '(')
	{
		while (i < str.length() && str[i] != '(' && str[i] != ')' && str[i] != '"' && !IsSpace(str[i]))
			++i;
		return true;
	}

	int nDepth = 0;
	while (i < str.length())
	{
		if (str[i] == '"')
		{
			if (!SkipString(str, i))
				return false;
			continue;
		}
		if (str[i] == '(')
			++nDepth;
		else if (str[i] == ')')
			--nDepth;
		++i;
		if (nDepth == 0)
			return true;
	}
	return false;
}

// Some old programs do not use the backslash as a special character, except for
// quotes. The library finds it out from the text in the same way.
static bool HasOldStrings(const string& str)
{
	char state = 0;
	for (size_t i = 0; i < str.length(); ++i)
	{
		char c = str[i];
		if (state == 0)
		{
			if (c == '"')
				state = '"';
		}
		else if (state == '"')
		{
			if (c == '"')
				state = 0;
			else if (c == '\\')
				state = '\\';
			else if (static_cast<unsigned char>(c) < 0x20 || c == 0x7f)
				return true;
		}
		else
		{
			if (strchr("01234567tnrbfva\"\\", c) == NULL)
				return true;
			state = '"';
		}
	}
	return false;
}

static string Quote(const string& str)
{
	string result = "\"";
	for (size_t i = 0; i < str.length(); ++i)
	{
		unsigned char c = str[i];
		if (c == '"' || c == '\\')
		{
			result += '\\';
			result += c;
		}
		else if (c < 0x20 || c == 0x7f)
		{
			char buf[8];
			sprintf(buf, "\\%03o", c);
			result += buf;
		}
		else
		{
			result += c;
		}
	}
	return result + "\"";
}

static string Quote(const GUTF8String& str)
{
	return Quote(string((const char*) str, str.length()));
}

static bool ConvertOldStrings(string& str)
{
	string result;
	for (size_t i = 0; i < str.length();)
	{
		if (str[i] != '"')
		{
			result += str[i++];
			continue;
		}

		string value;
		for (++i; i < str.length() && str[i] != '"'; ++i)
		{
			if (str[i] == '\\' && i + 1 < str.length() && str[i + 1] == '"')
				++i;
			value += str[i];
		}
		if (i++ >= str.length())
			return false;
		result += Quote(value);
	}
	str = result;
	return true;
}

static GP<DjVuANT> Decode(const string& strText)
{
	GP<DjVuANT> pAnt = DjVuANT::create();
	pAnt->decode(*ByteStream::create(strText.data(), strText.length()));
	return pAnt;
}

static void DescribeShape(GMapArea& area, ostringstream& out)
{
	out << area.get_shape_type() << ' ' << area.url.length() << ' ' << (const char*) area.url << ' '
		<< area.comment.length() << ' ' << (const char*) area.comment;
	if (area.get_shape_type() == GMapArea::POLY || area.get_shape_type() == GMapArea::LINE)
	{
		GMapPoly& poly = static_cast<GMapPoly&>(area);
		for (int i = 0; i < poly.get_points_num(); ++i)
			out << ' ' << poly.get_x(i) << ' ' << poly.get_y(i);
	}
	else
	{
		GRect rect = area.get_bound_rect();
		out << ' ' << rect.xmin << ' ' << rect.ymin << ' ' << rect.xmax << ' ' << rect.ymax;
	}
}

static void DescribeArea(GMapArea& area, ostringstream& out)
{
	DescribeShape(area, out);
	out << ' ' << (const char*) area.target << ' ' << area.border_type << ' ' << area.border_color << ' ' << area.border_width
		<< ' ' << area.border_always_visible << ' ' << area.hilite_color << ' ' << area.opacity << ' ' << area.foreground_color
		<< ' ' << area.has_arrow << ' ' << area.line_width << ' ' << area.has_pushpin << '\n';
}

static string DescribeAll(const GP<DjVuANT>& pAnt)
{
	ostringstream out;
	for (GPosition pos = pAnt->map_areas; pos; ++pos)
		DescribeArea(*pAnt->map_areas[pos], out);
	out << pAnt->bg_color << ' ' << pAnt->zoom << ' ' << pAnt->mode << ' ' << pAnt->hor_align << ' ' << pAnt->ver_align
		<< ' ' << (const char*) pAnt->xmpmetadata << '\n';
	for (size_t i = 0; i < pAnt->metadata.size(); ++i)
		for (GPosition pos = pAnt->metadata[i]; pos; ++pos)
			out << (const char*) pAnt->metadata[i].key(pos) << '=' << (const char*) pAnt->metadata[i][pos] << '\n';
	return out.str();
}

bool ParseAnnotations(const string& strChunk, AnnoItems& items)
{
	// The library also stops at the first zero
	string strText = strChunk.substr(0, strChunk.find('\0'));
	string strOriginal = strText;
	if (HasOldStrings(strText) && !ConvertOldStrings(strText))
		return false;

	AnnoItems result;
	for (size_t i = 0; ;)
	{
		size_t nStart = i;
		SkipSpace(strText, i);
		if (i == strText.length())
			break;
		if (!SkipElement(strText, i))
			return false;
		result.push_back(strText.substr(nStart, i - nStart));
	}
	// Do not let it join with the end of the previous chunk
	if (!result.empty() && !IsSpace(result[0][0]))
		result[0] = "\n" + result[0];

	try
	{
		GP<DjVuANT> pWhole = Decode(strOriginal);
		if (DescribeAll(pWhole) != DescribeAll(Decode(JoinAnnotations(result))))
			return false;

		ostringstream whole, parts;
		for (GPosition pos = pWhole->map_areas; pos; ++pos)
			DescribeArea(*pWhole->map_areas[pos], whole);
		for (size_t i = 0; i < result.size(); ++i)
			if (GP<GMapArea> pArea = GetMapArea(result[i]))
				DescribeArea(*pArea, parts);
		if (whole.str() != parts.str())
			return false;
	}
	catch (GException&)
	{
		return false;
	}

	items.insert(items.end(), result.begin(), result.end());
	return true;
}

string JoinAnnotations(const AnnoItems& items)
{
	string result;
	for (size_t i = 0; i < items.size(); ++i)
		result += items[i];
	if (!result.empty())
		result += "\n";
	return result;
}

GP<GMapArea> GetMapArea(const string& strItem)
{
	try
	{
		// The last space is necessary for the parser if the item is a word
		GP<DjVuANT> pAnt = Decode(strItem + "\n");
		GPosition pos = pAnt->map_areas;
		if (pos)
			return pAnt->map_areas[pos];
	}
	catch (GException&)
	{
	}
	return NULL;
}

int FindMapArea(const AnnoItems& items, const GP<GMapArea>& pArea)
{
	if (pArea == NULL)
		return -1;

	ostringstream target;
	DescribeShape(*pArea, target);
	for (int i = static_cast<int>(items.size()) - 1; i >= 0; --i)
	{
		GP<GMapArea> pItem = GetMapArea(items[i]);
		if (pItem == NULL)
			continue;
		ostringstream current;
		DescribeShape(*pItem, current);
		if (current.str() == target.str())
			return i;
	}
	return -1;
}

// Name of an expression in brackets
static string GetName(const string& strElement)
{
	if (strElement.empty() || strElement[0] != '(')
		return string();
	size_t i = 1;
	while (i < strElement.length() && strElement[i] != '(' && strElement[i] != ')'
			&& strElement[i] != '"' && !IsSpace(strElement[i]))
		++i;
	return strElement.substr(1, i - 1);
}

// Splits "(name a b c)" into "(name", " a", " b", " c", ")"
static bool SplitElements(const string& strItem, vector<string>& parts)
{
	size_t i = 0;
	SkipSpace(strItem, i);
	if (i == strItem.length() || strItem[i] != '(')
		return false;
	++i;
	if (i == strItem.length() || !SkipElement(strItem, i))
		return false;
	parts.push_back(strItem.substr(0, i));
	for (;;)
	{
		size_t nStart = i;
		SkipSpace(strItem, i);
		if (i == strItem.length())
			return false;
		if (strItem[i] == ')')
		{
			parts.push_back(strItem.substr(nStart));
			return true;
		}
		if (!SkipElement(strItem, i))
			return false;
		parts.push_back(strItem.substr(nStart, i - nStart));
	}
}

static string Trim(const string& str)
{
	size_t i = 0;
	SkipSpace(str, i);
	return str.substr(i);
}

// Removes attributes with these names and puts the new one, if any, to the same
// place. The names are separated and surrounded with spaces.
static void SetAttribute(vector<string>& parts, const char* pszNames, const string& strNew)
{
	size_t nPlace = parts.size() - 1;
	for (size_t i = parts.size() - 2; i > 3; --i)
	{
		string strName = GetName(Trim(parts[i]));
		if (!strName.empty() && string(pszNames).find(" " + strName + " ") != string::npos)
		{
			parts.erase(parts.begin() + i);
			nPlace = i;
		}
	}
	if (!strNew.empty())
		parts.insert(parts.begin() + nPlace, " " + strNew);
}

static string FormatColor(const char* pszName, DWORD dwColor)
{
	char buf[40];
	sprintf(buf, "(%s #%06X)", pszName, dwColor & 0xFFFFFF);
	return buf;
}

static string FormatNumber(const char* pszName, int nValue)
{
	char buf[40];
	sprintf(buf, "(%s %d)", pszName, nValue);
	return buf;
}

bool ChangeMapArea(string& strItem, const AreaChange& change)
{
	GP<GMapArea> pOld = GetMapArea(strItem);
	vector<string> parts;
	if (pOld == NULL || !SplitElements(strItem, parts) || parts.size() < 5)
		return false;

	GMapArea::MapAreaType nShape = pOld->get_shape_type();
	bool bText = (nShape == GMapArea::TEXT);
	bool bRect = (nShape == GMapArea::RECT || bText);
	bool bShadow = (change.nBorderType != GMapArea::NO_BORDER && change.nBorderType != GMapArea::XOR_BORDER
			&& change.nBorderType != GMapArea::SOLID_BORDER);

	int nFields = change.nFields;
	if (!bRect)
		nFields &= ~(AreaChange::Fill | AreaChange::Opacity);
	if (!bRect && nShape != GMapArea::OVAL)
		nFields &= ~AreaChange::Rect;
	if (nShape != GMapArea::RECT && bShadow)
		nFields &= ~AreaChange::Border;

	// Without a fill its opacity does not matter
	unsigned long dwFill = (change.bFill ? (change.dwFillColor & 0xFFFFFF) : 0xFFFFFFFF);
	if (((nFields & AreaChange::Fill) != 0 ? dwFill : pOld->hilite_color) == 0xFFFFFFFF)
		nFields &= ~AreaChange::Opacity;

	// Leave everything that is already as it should be
	if (pOld->url == change.strURL)
		nFields &= ~AreaChange::URL;
	if (pOld->comment == change.strComment)
		nFields &= ~AreaChange::Comment;
	if ((nFields & AreaChange::Rect) != 0 && pOld->get_bound_rect() == change.rect)
		nFields &= ~AreaChange::Rect;
	if (pOld->border_type == change.nBorderType && (!bShadow || pOld->border_width == change.nBorderWidth)
			&& (change.nBorderType != GMapArea::SOLID_BORDER || pOld->border_color == (change.dwBorderColor & 0xFFFFFF)))
		nFields &= ~AreaChange::Border;
	if (pOld->border_always_visible == change.bBorderVisible)
		nFields &= ~AreaChange::BorderVisible;
	if (pOld->hilite_color == dwFill)
		nFields &= ~AreaChange::Fill;
	if (pOld->opacity == change.nOpacity)
		nFields &= ~AreaChange::Opacity;
	if (nFields == 0)
		return true;

	if ((nFields & AreaChange::Rect) != 0 && (change.rect.isempty() || change.rect.xmin < 0 || change.rect.ymin < 0))
		return false;
	if ((nFields & AreaChange::Border) != 0 && bShadow && (change.nBorderWidth < 3 || change.nBorderWidth > 32))
		return false;

	if ((nFields & AreaChange::URL) != 0)
	{
		string strURL = Quote(change.strURL);
		vector<string> url;
		// "(url address target)" keeps the target
		if (GetName(Trim(parts[1])) == GMapArea::URL_TAG && SplitElements(parts[1], url) && url.size() > 3)
		{
			url[1] = " " + strURL;
			parts[1].clear();
			for (size_t i = 0; i < url.size(); ++i)
				parts[1] += url[i];
		}
		else
		{
			parts[1] = " " + strURL;
		}
	}
	if ((nFields & AreaChange::Comment) != 0)
		parts[2] = " " + Quote(change.strComment);
	if ((nFields & AreaChange::Rect) != 0)
	{
		char buf[100];
		sprintf(buf, " (%s %d %d %d %d)", GetName(Trim(parts[3])).c_str(),
				change.rect.xmin, change.rect.ymin, change.rect.width(), change.rect.height());
		parts[3] = buf;
	}

	if ((nFields & AreaChange::Border) != 0)
	{
		string strBorder;
		switch (change.nBorderType)
		{
		case GMapArea::NO_BORDER: strBorder = string("(") + GMapArea::NO_BORDER_TAG + ")"; break;
		case GMapArea::XOR_BORDER: strBorder = string("(") + GMapArea::XOR_BORDER_TAG + ")"; break;
		case GMapArea::SOLID_BORDER: strBorder = FormatColor(GMapArea::SOLID_BORDER_TAG, change.dwBorderColor); break;
		case GMapArea::SHADOW_IN_BORDER: strBorder = FormatNumber(GMapArea::SHADOW_IN_BORDER_TAG, change.nBorderWidth); break;
		case GMapArea::SHADOW_OUT_BORDER: strBorder = FormatNumber(GMapArea::SHADOW_OUT_BORDER_TAG, change.nBorderWidth); break;
		case GMapArea::SHADOW_EIN_BORDER: strBorder = FormatNumber(GMapArea::SHADOW_EIN_BORDER_TAG, change.nBorderWidth); break;
		case GMapArea::SHADOW_EOUT_BORDER: strBorder = FormatNumber(GMapArea::SHADOW_EOUT_BORDER_TAG, change.nBorderWidth); break;
		default: return false;
		}
		string strNames = string(" ") + GMapArea::NO_BORDER_TAG + " " + GMapArea::XOR_BORDER_TAG + " " + GMapArea::SOLID_BORDER_TAG
				+ " " + GMapArea::SHADOW_IN_BORDER_TAG + " " + GMapArea::SHADOW_OUT_BORDER_TAG
				+ " " + GMapArea::SHADOW_EIN_BORDER_TAG + " " + GMapArea::SHADOW_EOUT_BORDER_TAG + " ";
		SetAttribute(parts, strNames.c_str(), strBorder);
	}
	if ((nFields & AreaChange::BorderVisible) != 0)
		SetAttribute(parts, (string(" ") + GMapArea::BORDER_AVIS_TAG + " ").c_str(),
				change.bBorderVisible ? string("(") + GMapArea::BORDER_AVIS_TAG + ")" : string());
	if ((nFields & AreaChange::Fill) != 0)
		SetAttribute(parts, (string(" ") + GMapArea::HILITE_TAG + " " + GMapArea::BACKCLR_TAG + " ").c_str(),
				change.bFill ? FormatColor(bText ? GMapArea::BACKCLR_TAG : GMapArea::HILITE_TAG, change.dwFillColor) : string());
	if ((nFields & AreaChange::Opacity) != 0)
		SetAttribute(parts, (string(" ") + GMapArea::OPACITY_TAG + " ").c_str(),
				FormatNumber(GMapArea::OPACITY_TAG, max(0, min(100, change.nOpacity))));

	string strNew;
	for (size_t i = 0; i < parts.size(); ++i)
		strNew += parts[i];

	// Everything must be read back as it was intended
	GP<GMapArea> pNew = GetMapArea(strNew);
	if (pNew == NULL || pNew->get_shape_type() != nShape)
		return false;
	if ((nFields & AreaChange::URL) != 0 && pNew->url != change.strURL
			|| (nFields & AreaChange::Comment) != 0 && pNew->comment != change.strComment
			|| (nFields & AreaChange::Rect) != 0 && pNew->get_bound_rect() != change.rect
			|| (nFields & AreaChange::Border) != 0 && pNew->border_type != change.nBorderType
			|| (nFields & AreaChange::BorderVisible) != 0 && pNew->border_always_visible != change.bBorderVisible
			|| (nFields & AreaChange::Fill) != 0 && pNew->hilite_color != dwFill)
		return false;

	strItem = strNew;
	return true;
}

string CreateMapArea(const AreaChange& change)
{
	string strItem = "\n(maparea \"\" \"\" (rect 0 0 1 1) (none))";
	AreaChange all = change;
	all.nFields |= AreaChange::URL | AreaChange::Comment | AreaChange::Rect;
	return ChangeMapArea(strItem, all) ? strItem : string();
}

int ChangeSimilarAreas(AnnoItems& items, const GP<GMapArea>& pSample, const AreaChange& change)
{
	int nChanged = 0;
	for (size_t i = 0; i < items.size(); ++i)
	{
		GP<GMapArea> pArea = GetMapArea(items[i]);
		if (pArea == NULL || (pArea->url.length() > 0) != (pSample->url.length() > 0)
				|| pArea->is_text != pSample->is_text || pArea->is_line != pSample->is_line)
			continue;
		string strItem = items[i];
		if (ChangeMapArea(strItem, change) && strItem != items[i])
		{
			items[i] = strItem;
			++nChanged;
		}
	}
	return nChanged;
}

void JoinLineRects(vector<GRect>& rects)
{
	vector<GRect> result;
	for (size_t i = 0; i < rects.size(); ++i)
	{
		const GRect& rect = rects[i];
		if (rect.isempty())
			continue;
		if (!result.empty())
		{
			GRect& last = result.back();
			int nOverlap = min(last.ymax, rect.ymax) - max(last.ymin, rect.ymin);
			int nHeight = min(last.height(), rect.height());
			// A larger distance is probably between two columns
			if (2*nOverlap >= nHeight && rect.xmin >= last.xmin && rect.xmin - last.xmax <= 2*max(last.height(), rect.height()))
			{
				last.recthull(GRect(last), rect);
				continue;
			}
		}
		result.push_back(rect);
	}
	rects.swap(result);
}
