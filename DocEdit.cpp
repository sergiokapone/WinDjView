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
#include "DocEdit.h"
#include "libdjvu/BSByteStream.h"
#include "libdjvu/DataPool.h"
#include "libdjvu/DjVmDir.h"
#include "libdjvu/DjVmDoc.h"
#include "libdjvu/IFFByteStream.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif


static bool IsTextSeparator(char c)
{
	return c == ' ' || c == '\r' || c == '\t' || c == DjVuTXT::end_of_column || c == DjVuTXT::end_of_region
			|| c == DjVuTXT::end_of_paragraph || c == DjVuTXT::end_of_line;
}

static GUTF8String MakeText(const string& text)
{
	return text.empty() ? GUTF8String() : GUTF8String(text.c_str(), static_cast<unsigned int>(text.length()));
}

static GUTF8String DefaultTail(int nType)
{
	switch (nType)
	{
	case DjVuTXT::COLUMN: return GUTF8String(&DjVuTXT::end_of_column, 1);
	case DjVuTXT::REGION: return GUTF8String(&DjVuTXT::end_of_region, 1);
	case DjVuTXT::PARAGRAPH: return GUTF8String(&DjVuTXT::end_of_paragraph, 1);
	case DjVuTXT::LINE: return GUTF8String(&DjVuTXT::end_of_line, 1);
	case DjVuTXT::WORD: return GUTF8String(" ");
	default: return GUTF8String();
	}
}

static void LoadZone(const DjVuTXT::Zone& zone, const string& text, TextZone& result)
{
	int nLength = static_cast<int>(text.length());
	int nStart = max(0, min(zone.text_start, nLength));
	int nEnd = max(nStart, min(nLength, nStart + max(0, zone.text_length)));

	result.nType = zone.ztype;
	result.rect = zone.rect;
	result.children.resize(zone.children.size());

	bool bChildText = false;
	int nChildEnd = nStart, i = 0;
	for (GPosition pos = zone.children; pos; ++pos, ++i)
	{
		const DjVuTXT::Zone& child = zone.children[pos];
		LoadZone(child, text, result.children[i]);
		if (child.text_length > 0)
		{
			bChildText = true;
			nChildEnd = max(nChildEnd, min(nEnd, child.text_start + child.text_length));
		}
	}

	if (!bChildText)
	{
		nChildEnd = nEnd;
		while (nChildEnd > nStart && IsTextSeparator(text[nChildEnd - 1]))
			--nChildEnd;
		result.strText = MakeText(text.substr(nStart, nChildEnd - nStart));
	}
	result.strTail = MakeText(text.substr(nChildEnd, nEnd - nChildEnd));
}

bool LoadTextZones(const GP<DjVuTXT>& pText, TextZone& root)
{
	root = TextZone();
	if (pText == NULL)
		return false;

	LoadZone(pText->page_zone, string((const char*) pText->textUTF8, pText->textUTF8.length()), root);
	return true;
}

static void BuildZone(const TextZone& zone, DjVuTXT::Zone& result, string& text, bool bHasText)
{
	result.ztype = static_cast<DjVuTXT::ZoneType>(zone.nType);
	result.rect = zone.rect;
	result.text_start = static_cast<int>(text.length());

	if (bHasText)
		text.append((const char*) zone.strText, zone.strText.length());
	for (size_t i = 0; i < zone.children.size(); ++i)
		BuildZone(zone.children[i], *result.append_child(), text, bHasText && !zone.HasOwnText());
	if (bHasText)
		text.append((const char*) zone.strTail, zone.strTail.length());

	result.text_length = (bHasText ? static_cast<int>(text.length()) - result.text_start : 0);
}

GP<DjVuTXT> BuildText(const TextZone& root)
{
	GP<DjVuTXT> pText = DjVuTXT::create();
	string text;
	BuildZone(root, pText->page_zone, text, true);
	pText->textUTF8 = MakeText(text);
	return pText;
}

static void CollectText(const TextZone& zone, string& text)
{
	text.append((const char*) zone.strText, zone.strText.length());
	if (!zone.HasOwnText())
	{
		for (size_t i = 0; i < zone.children.size(); ++i)
			CollectText(zone.children[i], text);
	}
	text.append((const char*) zone.strTail, zone.strTail.length());
}

static void SplitWords(const string& text, vector<string>& words)
{
	words.clear();
	bool bInWord = false;
	for (size_t i = 0; i < text.length(); ++i)
	{
		// All control characters are separators
		if (IsTextSeparator(text[i]) || (unsigned char) text[i] < ' ')
		{
			bInWord = false;
			continue;
		}
		if (!bInWord)
			words.push_back(string());
		bInWord = true;
		words.back() += text[i];
	}
}

static string JoinWords(const vector<string>& words)
{
	string text;
	for (size_t i = 0; i < words.size(); ++i)
		text += (i == 0 ? "" : " ") + words[i];
	return text;
}

GUTF8String TextZone::GetText() const
{
	string text;
	CollectText(*this, text);
	vector<string> words;
	SplitWords(text, words);
	return MakeText(JoinWords(words));
}

static string ZoneText(const TextZone& zone)
{
	return string((const char*) zone.GetText());
}

TextZone* FindTextZone(TextZone& root, const TextPath& path)
{
	TextZone* pZone = &root;
	for (size_t i = 0; i < path.size(); ++i)
	{
		if (path[i] < 0 || path[i] >= static_cast<int>(pZone->children.size()))
			return NULL;
		pZone = &pZone->children[path[i]];
	}
	return pZone;
}

const DjVuTXT::Zone* FindTextZone(const DjVuTXT::Zone& root, const TextPath& path)
{
	const DjVuTXT::Zone* pZone = &root;
	for (size_t i = 0; i < path.size(); ++i)
	{
		if (path[i] < 0 || path[i] >= pZone->children.size())
			return NULL;
		pZone = &pZone->children[pZone->children.nth(path[i])];
	}
	return pZone;
}

bool FindTextPath(const DjVuTXT::Zone& root, int x, int y, TextPath& path)
{
	// Zones can overlap, prefer the deepest one
	TextPath best;
	bool bFound = false;
	int i = 0;
	for (GPosition pos = root.children; pos; ++pos, ++i)
	{
		const DjVuTXT::Zone& child = root.children[pos];
		if (!child.rect.contains(x, y))
			continue;

		TextPath deeper;
		FindTextPath(child, x, y, deeper);
		deeper.insert(deeper.begin(), i);
		if (deeper.size() > best.size())
			best = deeper;
		bFound = true;
	}
	path = best;
	return bFound;
}

bool FindTextPath(const DjVuTXT::Zone& root, int nPos, TextPath& path)
{
	path.clear();
	const DjVuTXT::Zone* pZone = &root;
	for (bool bFound = true; bFound;)
	{
		bFound = false;
		int i = 0;
		for (GPosition pos = pZone->children; pos; ++pos, ++i)
		{
			const DjVuTXT::Zone& child = pZone->children[pos];
			if (nPos >= child.text_start && nPos < child.text_start + child.text_length)
			{
				path.push_back(i);
				pZone = &child;
				bFound = true;
				break;
			}
		}
	}
	return !path.empty();
}

static bool IsTrailingHyphen(wchar_t c)
{
	return c == L'-' || c == L'\x00AC' || c == L'\x00AD' || c == L'\x2010' || c == L'\x2011';
}

static bool IsOpeningPunct(wchar_t c)
{
	return c == L'(' || c == L'[' || c == L'{' || c == L'"' || c == L'\''
			|| c == L'\x00AB' || c == L'\x201E' || c == L'\x201C' || c == L'\x2018';
}

static bool HasWordChar(const wstring& str, size_t nFrom)
{
	if (nFrom >= str.length())
		return false;
	vector<WORD> types(str.length() - nFrom);
	if (!::GetStringTypeW(CT_CTYPE1, str.c_str() + nFrom, static_cast<int>(types.size()), &types[0]))
		return true;
	for (size_t i = 0; i < types.size(); ++i)
		if ((types[i] & (C1_ALPHA | C1_DIGIT)) != 0)
			return true;
	return false;
}

static bool StartsWithIgnoreCase(const wstring& strText, const wstring& strPrefix)
{
	if (strPrefix.empty() || strText.length() <= strPrefix.length())
		return false;
	return ::CompareStringW(LOCALE_INVARIANT, NORM_IGNORECASE,
			strText.c_str(), static_cast<int>(strPrefix.length()),
			strPrefix.c_str(), static_cast<int>(strPrefix.length())) == CSTR_EQUAL;
}

static const DjVuTXT::Zone* FindPrevLine(const DjVuTXT::Zone* pLine)
{
	const DjVuTXT::Zone* pCur = pLine;
	while (pCur != NULL)
	{
		const DjVuTXT::Zone* pParent = pCur->get_parent();
		if (pParent == NULL)
			return NULL;

		GPosition pos = pParent->children;
		for (; pos; ++pos)
		{
			if (&pParent->children[pos] == pCur)
				break;
		}
		if (pos)
		{
			while (--pos)
			{
				const DjVuTXT::Zone* pNode = &pParent->children[pos];
				while (pNode != NULL && pNode->ztype < DjVuTXT::LINE && !pNode->children.isempty())
					pNode = &pNode->children[pNode->children.lastpos()];
				if (pNode != NULL && pNode->ztype == DjVuTXT::LINE)
					return pNode;
			}
		}
		pCur = pParent;
	}
	return NULL;
}

const DjVuTXT::Zone* FindPrevHyphenWord(const DjVuTXT& text, const DjVuTXT::Zone* pZone, int nStart)
{
	if (pZone == NULL || pZone->ztype == DjVuTXT::CHARACTER)
		return NULL;

	while (pZone->ztype < DjVuTXT::WORD && !pZone->children.isempty())
		pZone = &pZone->children[pZone->children];

	const DjVuTXT::Zone* pLine = pZone->get_parent();
	if (pLine == NULL || pLine->ztype != DjVuTXT::LINE || pLine->children.isempty())
		return NULL;
	if (&pLine->children[pLine->children] != pZone)
		return NULL;

	const DjVuTXT::Zone* pPrevLine = FindPrevLine(pLine);
	if (pPrevLine == NULL || pPrevLine->children.isempty())
		return NULL;

	const DjVuTXT::Zone* pPrevWord = &pPrevLine->children[pPrevLine->children.lastpos()];
	if (pPrevWord->ztype != DjVuTXT::WORD)
		return NULL;

	const int nTotal = static_cast<int>(text.textUTF8.length());
	int nPrevStart = max(0, min(pPrevWord->text_start, nTotal));
	int nPrevEnd = max(nPrevStart, min(nTotal, nPrevStart + max(0, pPrevWord->text_length)));
	wstring wPrev;
	MakeWString(text.textUTF8.substr(nPrevStart, nPrevEnd - nPrevStart), wPrev);

	size_t nPrevFirst = 0;
	while (nPrevFirst < wPrev.length() && wPrev[nPrevFirst] <= 0x20)
		++nPrevFirst;
	size_t nPrevLast = wPrev.length();
	while (nPrevLast > nPrevFirst && wPrev[nPrevLast - 1] <= 0x20)
		--nPrevLast;

	// Empty placeholder word at the end of the previous line
	if (nPrevFirst == nPrevLast)
		return pPrevWord;

	wPrev = wPrev.substr(nPrevFirst, nPrevLast - nPrevFirst);
	if (!IsTrailingHyphen(wPrev[wPrev.length() - 1]))
		return NULL;

	wstring wPrefix = wPrev.substr(0, wPrev.length() - 1);
	if (!HasWordChar(wPrefix, 0))
		return NULL;

	int nZoneStart = max(0, min(pZone->text_start, nTotal));
	int nZoneEnd = max(nZoneStart, min(nTotal, nZoneStart + max(0, pZone->text_length)));
	int nZoneTextStart = nZoneStart;
	while (nZoneTextStart < nZoneEnd && static_cast<unsigned char>(text.textUTF8[nZoneTextStart]) <= 0x20)
		++nZoneTextStart;

	wstring wZone;
	MakeWString(text.textUTF8.substr(nZoneTextStart, nZoneEnd - nZoneTextStart), wZone);
	size_t nZoneLast = wZone.length();
	while (nZoneLast > 0 && wZone[nZoneLast - 1] <= 0x20)
		--nZoneLast;
	wZone.resize(nZoneLast);

	size_t nMatchedPrefixLen = 0;
	if (StartsWithIgnoreCase(wZone, wPrefix))
	{
		nMatchedPrefixLen = wPrefix.length();
	}
	else
	{
		size_t nTrim = 0;
		while (nTrim < wPrefix.length() && IsOpeningPunct(wPrefix[nTrim]))
			++nTrim;
		if (nTrim > 0)
		{
			wstring wCore = wPrefix.substr(nTrim);
			if (HasWordChar(wCore, 0) && StartsWithIgnoreCase(wZone, wCore))
				nMatchedPrefixLen = wCore.length();
		}
	}

	if (nMatchedPrefixLen == 0 || !HasWordChar(wZone, nMatchedPrefixLen))
		return NULL;

	if (nStart >= 0)
	{
		int nPrefixBytes = static_cast<int>(MakeUTF8String(wZone.substr(0, nMatchedPrefixLen)).length());
		if (nStart >= nZoneTextStart + nPrefixBytes)
			return NULL;
	}

	return pPrevWord;
}

static bool HasChildText(const TextZone& zone)
{
	if (zone.HasOwnText())
		return false;
	for (size_t i = 0; i < zone.children.size(); ++i)
		if (zone.children[i].GetText().length() > 0)
			return true;
	return false;
}

bool CanEditTextZone(TextZone& root, const TextPath& path)
{
	TextZone* pZone = FindTextZone(root, path);
	return pZone != NULL && !path.empty()
			&& (pZone->nType >= DjVuTXT::LINE || !HasChildText(*pZone));
}

// Rectangles of the parents must contain all their children
static void UpdateParentRects(TextZone& root, TextPath path)
{
	while (!path.empty())
	{
		path.pop_back();
		TextZone* pZone = FindTextZone(root, path);
		if (pZone == NULL || pZone->nType == DjVuTXT::PAGE || pZone->children.empty())
			continue;

		GRect rect = pZone->children[0].rect;
		for (size_t i = 1; i < pZone->children.size(); ++i)
			rect.recthull(GRect(rect), pZone->children[i].rect);
		pZone->rect = rect;
	}
}

static vector<string> SplitChars(const string& text)
{
	vector<string> chars;
	for (size_t i = 0; i < text.length(); ++i)
	{
		if ((text[i] & 0xC0) != 0x80 || chars.empty())
			chars.push_back(string());
		chars.back() += text[i];
	}
	return chars;
}

static void SetPlainText(TextZone& zone, const string& text)
{
	if (ZoneText(zone) == text)
		return;

	// Keep the places of characters if possible
	vector<string> chars = SplitChars(text);
	bool bChars = (HasChildText(zone) && chars.size() == zone.children.size());
	for (size_t i = 0; bChars && i < zone.children.size(); ++i)
		bChars = (zone.children[i].nType == DjVuTXT::CHARACTER && zone.children[i].children.empty());

	if (bChars)
	{
		for (size_t i = 0; i < chars.size(); ++i)
			zone.children[i].strText = MakeText(chars[i]);
	}
	else
	{
		zone.children.clear();
		zone.strText = MakeText(text);
	}
	if (zone.strTail.length() == 0)
		zone.strTail = DefaultTail(zone.nType);
}

// Divides the rectangle between the words, in proportion to their lengths
static vector<TextZone> MakeWords(const GRect& rect, const vector<string>& words)
{
	int nTotal = static_cast<int>(words.size()) - 1;
	for (size_t i = 0; i < words.size(); ++i)
		nTotal += static_cast<int>(SplitChars(words[i]).size());

	// Lines of rotated text go from top to bottom
	bool bVertical = (rect.height() > 2*rect.width() && nTotal > 2);
	int nSize = (bVertical ? rect.height() : rect.width());

	vector<TextZone> result;
	int nPos = 0;
	for (size_t i = 0; i < words.size(); ++i)
	{
		int nLength = static_cast<int>(SplitChars(words[i]).size());
		int nStart = MulDiv(nSize, nPos, nTotal);
		int nEnd = max(nStart + 1, MulDiv(nSize, nPos + nLength, nTotal));
		nPos += nLength + 1;

		TextZone word(DjVuTXT::WORD);
		word.strText = MakeText(words[i]);
		word.strTail = DefaultTail(DjVuTXT::WORD);
		word.rect = rect;
		if (bVertical)
		{
			word.rect.ymax = rect.ymax - nStart;
			word.rect.ymin = rect.ymax - nEnd;
		}
		else
		{
			word.rect.xmin = rect.xmin + nStart;
			word.rect.xmax = rect.xmin + nEnd;
		}
		result.push_back(word);
	}
	return result;
}

static void SetLineText(TextZone& line, const vector<string>& words)
{
	vector<TextZone>& old = line.children;
	for (size_t i = old.size(); i-- > 0;)
		if (old[i].GetText().length() == 0)
			old.erase(old.begin() + i);

	// Find the words which were not changed
	int nOld = static_cast<int>(old.size()), nNew = static_cast<int>(words.size());
	int nStart = 0, nEnd = 0;
	while (nStart < min(nOld, nNew) && ZoneText(old[nStart]) == words[nStart])
		++nStart;
	while (nEnd < min(nOld, nNew) - nStart && ZoneText(old[nOld - nEnd - 1]) == words[nNew - nEnd - 1])
		++nEnd;

	if (nOld == nNew)
	{
		for (int i = nStart; i < nNew - nEnd; ++i)
			SetPlainText(old[i], words[i]);
		return;
	}

	// There is no place for the added words, take a part of the neighbour
	if (nOld - nStart - nEnd == 0)
	{
		if (nStart > 0)
			--nStart;
		else
			--nEnd;
	}

	GUTF8String strLastTail = old.back().strTail;
	vector<TextZone> added;
	if (nNew - nStart - nEnd > 0)
	{
		GRect rect = old[nStart].rect;
		for (int i = nStart + 1; i < nOld - nEnd; ++i)
			rect.recthull(GRect(rect), old[i].rect);
		added = MakeWords(rect, vector<string>(words.begin() + nStart, words.end() - nEnd));
		if (nEnd == 0 && !added.empty())
			added.back().strTail = strLastTail;
	}
	old.erase(old.begin() + nStart, old.end() - nEnd);
	old.insert(old.begin() + nStart, added.begin(), added.end());
}

struct HyphenPair
{
	wstring wLead;
	wstring wPrefix;
	wchar_t cHyphen;
	wstring wNextPrefix;
	wstring wSuffix;
};

static bool EndsWithIgnoreCase(const wstring& strText, const wstring& strSuffix)
{
	if (strSuffix.empty() || strText.length() <= strSuffix.length())
		return false;
	return ::CompareStringW(LOCALE_INVARIANT, NORM_IGNORECASE,
			strText.c_str() + (strText.length() - strSuffix.length()), static_cast<int>(strSuffix.length()),
			strSuffix.c_str(), static_cast<int>(strSuffix.length())) == CSTR_EQUAL;
}

static bool EqualCharIgnoreCase(wchar_t a, wchar_t b)
{
	return ::CompareStringW(LOCALE_INVARIANT, NORM_IGNORECASE, &a, 1, &b, 1) == CSTR_EQUAL;
}

static string MakeStdUTF8(const wstring& wtext)
{
	GUTF8String utf8 = MakeUTF8String(wtext);
	return string((const char*) utf8, utf8.length());
}

static bool ParseHyphenPair(const string& strPrevUtf8, const string& strNextUtf8, HyphenPair& pair)
{
	wstring wPrev, wNext;
	MakeWString(MakeText(strPrevUtf8), wPrev);
	MakeWString(MakeText(strNextUtf8), wNext);

	if (wPrev.empty() || !IsTrailingHyphen(wPrev[wPrev.length() - 1]))
		return false;

	pair.cHyphen = wPrev[wPrev.length() - 1];
	wstring wFullPrefix = wPrev.substr(0, wPrev.length() - 1);
	if (!HasWordChar(wFullPrefix, 0))
		return false;

	if (StartsWithIgnoreCase(wNext, wFullPrefix) && HasWordChar(wNext, wFullPrefix.length()))
	{
		pair.wLead.clear();
		pair.wPrefix = wFullPrefix;
		pair.wNextPrefix = wNext.substr(0, wFullPrefix.length());
		pair.wSuffix = wNext.substr(wFullPrefix.length());
		return true;
	}

	size_t nTrim = 0;
	while (nTrim < wFullPrefix.length() && IsOpeningPunct(wFullPrefix[nTrim]))
		++nTrim;
	if (nTrim > 0)
	{
		wstring wCore = wFullPrefix.substr(nTrim);
		if (HasWordChar(wCore, 0) && StartsWithIgnoreCase(wNext, wCore) && HasWordChar(wNext, wCore.length()))
		{
			pair.wLead = wFullPrefix.substr(0, nTrim);
			pair.wPrefix = wCore;
			pair.wNextPrefix = wNext.substr(0, wCore.length());
			pair.wSuffix = wNext.substr(wCore.length());
			return true;
		}
	}

	return false;
}

static TextZone* FindAdjacentLine(TextZone& root, const TextPath& linePath, int nDir)
{
	TextPath cur = linePath;
	while (!cur.empty())
	{
		int nIdx = cur.back();
		cur.pop_back();
		TextZone* pParent = FindTextZone(root, cur);
		if (pParent == NULL)
			return NULL;

		for (nIdx += nDir; nIdx >= 0 && nIdx < static_cast<int>(pParent->children.size()); nIdx += nDir)
		{
			TextZone* pNode = &pParent->children[nIdx];
			while (pNode != NULL && pNode->nType < DjVuTXT::LINE && !pNode->children.empty())
				pNode = (nDir < 0 ? &pNode->children.back() : &pNode->children.front());
			if (pNode != NULL && pNode->nType == DjVuTXT::LINE)
				return pNode;
		}
	}
	return NULL;
}

bool SetTextZone(TextZone& root, const TextPath& path, const GUTF8String& strText)
{
	if (!CanEditTextZone(root, path))
		return false;

	vector<string> words;
	SplitWords(string((const char*) strText, strText.length()), words);
	TextZone* pZone = FindTextZone(root, path);
	string text = JoinWords(words);
	if (text.empty() || text == ZoneText(*pZone))
		return false;

	bool bWords = HasChildText(*pZone);
	for (size_t i = 0; bWords && i < pZone->children.size(); ++i)
		bWords = (pZone->children[i].nType == DjVuTXT::WORD);

	TextPath parent = path;
	parent.pop_back();
	TextZone* pParent = FindTextZone(root, parent);

	// Capture hyphenated word pairs across adjacent lines before modifying the tree
	TextPath linePath;
	bool bTouchFirst = false, bTouchLast = false;
	if (pZone->nType == DjVuTXT::LINE)
	{
		linePath = path;
		bTouchFirst = bTouchLast = true;
	}
	else if (pZone->nType == DjVuTXT::WORD && pParent != NULL && pParent->nType == DjVuTXT::LINE)
	{
		linePath = parent;
		bTouchFirst = (path.back() == 0);
		bTouchLast = (path.back() == static_cast<int>(pParent->children.size()) - 1);
	}
	else if (pZone->nType == DjVuTXT::CHARACTER && pParent != NULL && pParent->nType == DjVuTXT::WORD
			&& parent.size() >= 2)
	{
		TextPath grandParent = parent;
		grandParent.pop_back();
		TextZone* pLine = FindTextZone(root, grandParent);
		if (pLine != NULL && pLine->nType == DjVuTXT::LINE)
		{
			linePath = grandParent;
			bTouchFirst = (parent.back() == 0);
			bTouchLast = (parent.back() == static_cast<int>(pLine->children.size()) - 1);
		}
	}

	bool bHadPrevPair = false, bHadNextPair = false;
	HyphenPair prevPair, nextPair;
	if (!linePath.empty())
	{
		TextZone* pLine = FindTextZone(root, linePath);
		if (pLine != NULL && !pLine->children.empty())
		{
			if (bTouchFirst && pLine->children.front().nType == DjVuTXT::WORD)
			{
				TextZone* pPrevLine = FindAdjacentLine(root, linePath, -1);
				if (pPrevLine != NULL && !pPrevLine->children.empty()
						&& pPrevLine->children.back().nType == DjVuTXT::WORD)
				{
					bHadPrevPair = ParseHyphenPair(
							ZoneText(pPrevLine->children.back()),
							ZoneText(pLine->children.front()), prevPair);
				}
			}
			if (bTouchLast && pLine->children.back().nType == DjVuTXT::WORD)
			{
				TextZone* pNextLine = FindAdjacentLine(root, linePath, +1);
				if (pNextLine != NULL && !pNextLine->children.empty()
						&& pNextLine->children.front().nType == DjVuTXT::WORD)
				{
					bHadNextPair = ParseHyphenPair(
							ZoneText(pLine->children.back()),
							ZoneText(pNextLine->children.front()), nextPair);
				}
			}
		}
	}

	if (bWords)
	{
		SetLineText(*pZone, words);
	}
	else if (pZone->nType == DjVuTXT::WORD && words.size() > 1 && pParent->nType != DjVuTXT::WORD)
	{
		// One word was split
		vector<TextZone> added = MakeWords(pZone->rect, words);
		added.back().strTail = pZone->strTail;
		vector<TextZone>& siblings = pParent->children;
		siblings.erase(siblings.begin() + path.back());
		siblings.insert(siblings.begin() + path.back(), added.begin(), added.end());
	}
	else
	{
		SetPlainText(*pZone, text);
	}

	// Synchronize the paired half of a hyphenated word across the line break
	if (bHadPrevPair)
	{
		TextZone* pLine = FindTextZone(root, linePath);
		TextZone* pPrevLine = FindAdjacentLine(root, linePath, -1);
		if (pLine != NULL && !pLine->children.empty()
				&& pPrevLine != NULL && !pPrevLine->children.empty())
		{
			wstring wNewNext;
			MakeWString(MakeText(ZoneText(pLine->children.front())), wNewNext);
			bool bSamePrefix = (wNewNext.length() > prevPair.wPrefix.length()
					&& wNewNext.substr(0, prevPair.wPrefix.length()) == prevPair.wNextPrefix);
			if (!bSamePrefix)
			{
				wstring wNewPrefix;
				if (EndsWithIgnoreCase(wNewNext, prevPair.wSuffix))
				{
					wNewPrefix = wNewNext.substr(0, wNewNext.length() - prevPair.wSuffix.length());
				}
				else if (StartsWithIgnoreCase(wNewNext, prevPair.wPrefix))
				{
					wNewPrefix = wNewNext.substr(0, prevPair.wPrefix.length());
				}
				else if (wNewNext.length() == prevPair.wPrefix.length() + prevPair.wSuffix.length()
						&& prevPair.wSuffix.length() >= 2)
				{
					size_t nMatches = 0;
					for (size_t i = 0; i < prevPair.wSuffix.length(); ++i)
					{
						if (EqualCharIgnoreCase(prevPair.wSuffix[i], wNewNext[prevPair.wPrefix.length() + i]))
							++nMatches;
					}
					if (nMatches * 2 > prevPair.wSuffix.length())
						wNewPrefix = wNewNext.substr(0, prevPair.wPrefix.length());
				}

				if (HasWordChar(wNewPrefix, 0))
					SetPlainText(pPrevLine->children.back(),
							MakeStdUTF8(prevPair.wLead + wNewPrefix + prevPair.cHyphen));
			}
		}
	}

	if (bHadNextPair)
	{
		TextZone* pLine = FindTextZone(root, linePath);
		TextZone* pNextLine = FindAdjacentLine(root, linePath, +1);
		if (pLine != NULL && !pLine->children.empty()
				&& pNextLine != NULL && !pNextLine->children.empty())
		{
			wstring wNewPrev;
			MakeWString(MakeText(ZoneText(pLine->children.back())), wNewPrev);
			if (!wNewPrev.empty() && IsTrailingHyphen(wNewPrev[wNewPrev.length() - 1]))
			{
				wstring wNewPrefix = wNewPrev.substr(0, wNewPrev.length() - 1);
				if (!nextPair.wLead.empty())
				{
					if (wNewPrefix.length() > nextPair.wLead.length()
							&& wNewPrefix.substr(0, nextPair.wLead.length()) == nextPair.wLead)
					{
						wNewPrefix = wNewPrefix.substr(nextPair.wLead.length());
					}
					else
					{
						size_t nTrim = 0;
						while (nTrim < wNewPrefix.length() && IsOpeningPunct(wNewPrefix[nTrim]))
							++nTrim;
						if (nTrim > 0)
							wNewPrefix = wNewPrefix.substr(nTrim);
					}
				}
				if (HasWordChar(wNewPrefix, 0) && wNewPrefix != nextPair.wPrefix)
					SetPlainText(pNextLine->children.front(), MakeStdUTF8(wNewPrefix + nextPair.wSuffix));
			}
		}
	}

	return true;
}

static int Rescale(int n, const ZoneSpan& from, const ZoneSpan& to)
{
	if (from.GetSize() <= 0)
		return to.nFirst;
	double f = to.nFirst + static_cast<double>(n - from.nFirst) * to.GetSize() / from.GetSize();
	return static_cast<int>(floor(f + 0.5));
}

static void RescaleZone(TextZone& zone, const GRect& from, const GRect& to)
{
	ZoneSpan fromX(from.xmin, from.xmax), fromY(from.ymin, from.ymax);
	ZoneSpan toX(to.xmin, to.xmax), toY(to.ymin, to.ymax);

	GRect& rect = zone.rect;
	int xmin = max(0, min(32766, Rescale(rect.xmin, fromX, toX)));
	int xmax = max(xmin + 1, min(32767, Rescale(rect.xmax, fromX, toX)));
	int ymin = max(0, min(32766, Rescale(rect.ymin, fromY, toY)));
	int ymax = max(ymin + 1, min(32767, Rescale(rect.ymax, fromY, toY)));
	rect = GRect(xmin, ymin, xmax - xmin, ymax - ymin);
	for (size_t i = 0; i < zone.children.size(); ++i)
		RescaleZone(zone.children[i], from, to);
}

bool SetTextZoneRect(TextZone& root, const TextPath& path, const GRect& rect)
{
	TextZone* pZone = FindTextZone(root, path);
	if (path.empty() || pZone == NULL || pZone->rect == rect
			|| !ZoneSpan(rect.xmin, rect.xmax).IsValid() || !ZoneSpan(rect.ymin, rect.ymax).IsValid())
		return false;

	GRect old = pZone->rect;
	for (size_t i = 0; i < pZone->children.size(); ++i)
		RescaleZone(pZone->children[i], old, rect);
	pZone->rect = rect;
	UpdateParentRects(root, path);
	return true;
}

void ZoneSpan::Set(Part part, int nValue, bool bKeepSize)
{
	int nSize = GetSize();
	if (part == First)
	{
		nFirst = nValue;
		if (bKeepSize)
			nLast = nFirst + nSize;
	}
	else if (part == Last)
	{
		nLast = nValue;
		if (bKeepSize)
			nFirst = nLast - nSize;
	}
	else
	{
		nLast = nFirst + nValue;
	}
}

bool MergeTextZone(TextZone& root, TextPath& path)
{
	if (path.empty() || FindTextZone(root, path) == NULL)
		return false;

	TextPath parent = path;
	parent.pop_back();
	vector<TextZone>& siblings = FindTextZone(root, parent)->children;
	int nFirst = min(path.back(), static_cast<int>(siblings.size()) - 2);
	if (nFirst < 0)
		return false;

	TextZone& first = siblings[nFirst];
	const TextZone& second = siblings[nFirst + 1];
	bool bFirstText = HasChildText(first), bSecondText = HasChildText(second);
	if (first.nType != second.nType)
		return false;

	if (bFirstText && bSecondText)
	{
		if (first.nType < DjVuTXT::WORD && !first.children.empty()
				&& first.children.back().strTail.length() == 0 && first.strTail.length() > 0)
			first.children.back().strTail = GUTF8String(" ");
		first.children.insert(first.children.end(), second.children.begin(), second.children.end());
	}
	else if (first.nType >= DjVuTXT::WORD || !bFirstText && !bSecondText)
	{
		string text1 = ZoneText(first), text2 = ZoneText(second);
		bool bSpace = (first.nType < DjVuTXT::WORD && !text1.empty() && !text2.empty());
		first.children.clear();
		first.strText = MakeText(text1 + (bSpace ? " " : "") + text2);
	}
	else
	{
		return false;
	}

	first.rect.recthull(GRect(first.rect), second.rect);
	first.strTail = second.strTail;
	siblings.erase(siblings.begin() + nFirst + 1);
	path.back() = nFirst;
	return true;
}

bool DeleteTextZone(TextZone& root, TextPath& path)
{
	if (FindTextZone(root, path) == NULL)
		return false;

	for (;;)
	{
		if (path.empty())
		{
			// Nothing is left on the page
			root.children.clear();
			root.strText = root.strTail = GUTF8String();
			return true;
		}

		int nIndex = path.back();
		path.pop_back();
		vector<TextZone>& siblings = FindTextZone(root, path)->children;
		siblings.erase(siblings.begin() + nIndex);
		if (!siblings.empty())
		{
			path.push_back(min(nIndex, static_cast<int>(siblings.size()) - 1));
			UpdateParentRects(root, path);
			return true;
		}
	}
}


// Outline

static void LoadOutlineItems(const GPList<DjVmNav::DjVuBookMark>& list, GPosition& pos,
		int nCount, int nDepth, vector<OutlineItem>& items)
{
	for (int i = 0; i < nCount && !!pos; ++i)
	{
		const GP<DjVmNav::DjVuBookMark> pBookmark = list[pos];
		++pos;
		items.push_back(OutlineItem());
		items.back().strTitle = pBookmark->displayname;
		items.back().strURL = pBookmark->url;
		if (nDepth < 100)
			LoadOutlineItems(list, pos, pBookmark->count, nDepth + 1, items.back().children);
	}
}

void LoadOutline(const GP<DjVmNav>& pNav, vector<OutlineItem>& items)
{
	items.clear();
	if (pNav == NULL)
		return;

	const GPList<DjVmNav::DjVuBookMark>& list = pNav->getBookMarkList();
	GPosition pos = list;
	LoadOutlineItems(list, pos, list.size(), 0, items);
}

static int CountOutline(const vector<OutlineItem>& items, bool bRoot, bool bAllowLarge = false)
{
	// The file format has one byte for the number of children (except root and bookmarks_showposition)
	if (!bRoot && !bAllowLarge && items.size() > 255)
		return 0x10000;

	int nCount = static_cast<int>(items.size());
	for (size_t i = 0; i < items.size() && nCount <= 0xFFFF; ++i)
	{
		bool bShowPos = (bRoot && items[i].strTitle == GUTF8String("bookmarks_showposition"));
		nCount += CountOutline(items[i].children, false, bShowPos);
	}
	return nCount;
}

bool IsValidOutline(const vector<OutlineItem>& items)
{
	return CountOutline(items, true) <= 0xFFFF;
}

static void AppendOutline(const vector<OutlineItem>& items, DjVmNav& nav)
{
	for (size_t i = 0; i < items.size(); ++i)
	{
		nav.append(DjVmNav::DjVuBookMark::create(static_cast<unsigned short>(items[i].children.size()),
				items[i].strTitle, items[i].strURL));
		AppendOutline(items[i].children, nav);
	}
}

GP<DjVmNav> BuildOutline(const vector<OutlineItem>& items)
{
	if (items.empty() || !IsValidOutline(items))
		return NULL;

	GP<DjVmNav> pNav = DjVmNav::create();
	AppendOutline(items, *pNav);
	return pNav;
}


// Writing

static void CopyChunk(const GP<IFFByteStream>& in, const GP<IFFByteStream>& out, const GUTF8String& chkid)
{
	out->put_chunk(chkid);
	if (chkid.search(':') >= 0)
	{
		GUTF8String child;
		while (in->get_chunk(child) != 0)
		{
			CopyChunk(in, out, child);
			in->close_chunk();
		}
	}
	else
	{
		out->copy(*in->get_bytestream());
	}
	out->close_chunk();
}

static string ReadStream(const GP<ByteStream>& stream)
{
	string data;
	char buffer[4096];
	for (size_t nRead; (nRead = stream->read(buffer, sizeof(buffer))) > 0;)
		data.append(buffer, nRead);
	return data;
}

static void WriteTextChunk(const GP<IFFByteStream>& out, const TextZone& root)
{
	GP<DjVuTXT> pText = BuildText(root);
	if (pText->textUTF8.length() == 0)
		return;

	out->put_chunk("TXTz");
	{
		GP<ByteStream> bzz = BSByteStream::create(out->get_bytestream(), 1024);
		pText->encode(bzz);
	}
	out->close_chunk();
}

static void WriteAnnoChunk(const GP<IFFByteStream>& out, const AnnoItems& items)
{
	string strText = JoinAnnotations(items);
	if (strText.empty())
		return;

	out->put_chunk("ANTz");
	{
		GP<ByteStream> bzz = BSByteStream::create(out->get_bytestream(), 50);
		bzz->writall(strText.data(), strText.length());
	}
	out->close_chunk();
}

static bool IsTextChunk(const GUTF8String& chkid)
{
	return chkid == "TXTa" || chkid == "TXTz";
}

bool IsAnnoChunk(const GUTF8String& chkid)
{
	return chkid == "ANTa" || chkid == "ANTz";
}

static bool ReadAnnoChunk(const GP<IFFByteStream>& in, const GUTF8String& chkid, AnnoItems& items)
{
	GP<ByteStream> data = in->get_bytestream();
	return ParseAnnotations(ReadStream(chkid == "ANTz" ? BSByteStream::create(data) : data), items);
}

bool ReadPageAnnotations(const GP<DataPool>& pPage, AnnoItems& items)
{
	items.clear();
	try
	{
		GP<IFFByteStream> in = IFFByteStream::create(pPage->get_stream());
		GUTF8String chkid;
		if (in->get_chunk(chkid) == 0 || chkid.substr(0, 5) != "FORM:")
			return false;
		while (in->get_chunk(chkid) != 0)
		{
			if (IsAnnoChunk(chkid) && !ReadAnnoChunk(in, chkid, items))
				return false;
			in->seek_close_chunk();
		}
		return true;
	}
	catch (GException&)
	{
		return false;
	}
}

// What is changed on one page, NULL if it is not changed
struct PageEdits
{
	PageEdits(const DocumentEdits& edits, int nPage)
	{
		map<int, TextZone>::const_iterator itText = edits.text.find(nPage);
		pText = (itText != edits.text.end() ? &itText->second : NULL);
		map<int, AnnoItems>::const_iterator itAnno = edits.anno.find(nPage);
		pAnno = (itAnno != edits.anno.end() ? &itAnno->second : NULL);
	}

	bool IsEmpty() const { return pText == NULL && pAnno == NULL; }

	const TextZone* pText;
	const AnnoItems* pAnno;
};

// All chunks of the page are copied as they are, except for the changed ones
static GP<DataPool> ReplaceChunks(const GP<DataPool>& pPage, const PageEdits& edits)
{
	GP<IFFByteStream> in = IFFByteStream::create(pPage->get_stream());
	GP<ByteStream> stream = ByteStream::create();
	GUTF8String chkid;
	if (in->get_chunk(chkid) == 0 || chkid.substr(0, 5) != "FORM:")
		G_THROW("Not a page");

	{
		GP<IFFByteStream> out = IFFByteStream::create(stream);
		out->put_chunk(chkid, 1);
		bool bText = (edits.pText != NULL), bAnno = (edits.pAnno != NULL);
		while (in->get_chunk(chkid) != 0)
		{
			if (edits.pText != NULL && IsTextChunk(chkid))
			{
				if (bText)
					WriteTextChunk(out, *edits.pText);
				bText = false;
			}
			else if (edits.pAnno != NULL && IsAnnoChunk(chkid))
			{
				if (bAnno)
					WriteAnnoChunk(out, *edits.pAnno);
				bAnno = false;
			}
			else
			{
				CopyChunk(in, out, chkid);
			}
			in->close_chunk();
		}
		if (bAnno)
			WriteAnnoChunk(out, *edits.pAnno);
		if (bText)
			WriteTextChunk(out, *edits.pText);
		out->close_chunk();
		out->flush();
	}

	stream->seek(0);
	return DataPool::create(stream);
}

struct ChunkInfo
{
	GUTF8String id;
	string data;
	bool operator==(const ChunkInfo& rhs) const { return id == rhs.id && data == rhs.data; }
};

static string ReadPool(const GP<DataPool>& pPool)
{
	string data = ReadStream(pPool->get_stream());
	return data.substr(0, 4) == "AT&T" ? data.substr(4) : data;
}

// Changed chunks are not in the list
static void ReadChunks(const GP<DataPool>& pPage, const PageEdits& edits, vector<ChunkInfo>& chunks, GP<DjVuTXT>& pText)
{
	GP<IFFByteStream> in = IFFByteStream::create(pPage->get_stream());
	GUTF8String chkid;
	in->get_chunk(chkid);
	chunks.push_back(ChunkInfo());
	chunks.back().id = chkid;
	while (in->get_chunk(chkid) != 0)
	{
		if (edits.pAnno != NULL && IsAnnoChunk(chkid))
		{
		}
		else if (edits.pText != NULL && IsTextChunk(chkid))
		{
			if (pText == NULL)
			{
				pText = DjVuTXT::create();
				GP<ByteStream> data = in->get_bytestream();
				pText->decode(chkid == "TXTz" ? BSByteStream::create(data) : data);
			}
		}
		else
		{
			chunks.push_back(ChunkInfo());
			chunks.back().id = chkid;
			chunks.back().data = ReadStream(in->get_bytestream());
		}
		in->seek_close_chunk();
	}
}

static bool IsSameZone(const DjVuTXT::Zone& a, const DjVuTXT::Zone& b)
{
	if (a.ztype != b.ztype || a.rect != b.rect || a.text_start != b.text_start
			|| a.text_length != b.text_length || a.children.size() != b.children.size())
		return false;
	for (GPosition i = a.children, j = b.children; i && j; ++i, ++j)
		if (!IsSameZone(a.children[i], b.children[j]))
			return false;
	return true;
}

static bool CheckPage(const GP<DataPool>& pOld, const GP<DataPool>& pNew, const PageEdits& edits)
{
	if (edits.IsEmpty())
		return ReadPool(pOld) == ReadPool(pNew);

	vector<ChunkInfo> oldChunks, newChunks;
	GP<DjVuTXT> pOldText, pNewText;
	ReadChunks(pOld, edits, oldChunks, pOldText);
	ReadChunks(pNew, edits, newChunks, pNewText);
	if (!(oldChunks == newChunks))
		return false;

	if (edits.pAnno != NULL)
	{
		AnnoItems items;
		if (!ReadPageAnnotations(pNew, items) || JoinAnnotations(items) != JoinAnnotations(*edits.pAnno))
			return false;
	}
	if (edits.pText == NULL)
		return true;

	GP<DjVuTXT> pExpected = BuildText(*edits.pText);
	if (pExpected->textUTF8.length() == 0)
		return pNewText == NULL;
	return pNewText != NULL && pNewText->textUTF8 == pExpected->textUTF8
			&& IsSameZone(pNewText->page_zone, pExpected->page_zone);
}

static const char s_szShowPosition[] = "bookmarks_showposition";

static void ListOutline(vector<OutlineItem>& items, vector<OutlineItem*>& result)
{
	for (size_t i = 0; i < items.size(); ++i)
	{
		result.push_back(&items[i]);
		ListOutline(items[i].children, result);
	}
}

bool AttachPositions(vector<OutlineItem>& items)
{
	if (items.empty() || items.back().strTitle != GUTF8String(s_szShowPosition) || items.back().children.empty())
		return true;

	vector<OutlineItem> positions = items.back().children;
	for (size_t i = 0; i < positions.size(); ++i)
		if (!positions[i].children.empty())
			return false;

	items.pop_back();
	vector<OutlineItem*> all;
	ListOutline(items, all);

	// Either "place" for the next item or "number*place"
	size_t nNext = 0;
	for (size_t i = 0; i < positions.size(); ++i)
	{
		const GUTF8String& strText = positions[i].strTitle;
		int nStar = strText.search('*');
		if (nStar >= 0)
		{
			int nItem = strText.substr(0, nStar).toInt();
			if (nItem >= 1 && nItem <= static_cast<int>(all.size()))
				all[nItem - 1]->regions.push_back(strText.substr(nStar + 1, strText.length() - nStar - 1));
		}
		else if (nNext < all.size())
		{
			all[nNext++]->strPosition = strText;
		}
	}
	return true;
}

void DetachPositions(vector<OutlineItem>& items)
{
	vector<OutlineItem*> all;
	ListOutline(items, all);

	OutlineItem positions;
	positions.strTitle = s_szShowPosition;
	OutlineItem position;
	size_t nCount = 0;
	bool bRegions = false;
	for (size_t i = 0; i < all.size(); ++i)
	{
		if (all[i]->strPosition.length() > 0)
			nCount = i + 1;
		if (!all[i]->regions.empty())
			bRegions = true;
	}
	if (nCount == 0 && !bRegions)
		return;

	for (size_t i = 0; i < nCount; ++i)
	{
		// Zero means that there is no exact place
		position.strTitle = (all[i]->strPosition.length() > 0 ? all[i]->strPosition : GUTF8String("0"));
		positions.children.push_back(position);
	}
	for (size_t i = 0; i < all.size(); ++i)
	{
		for (size_t j = 0; j < all[i]->regions.size(); ++j)
		{
			position.strTitle = GUTF8String(static_cast<int>(i + 1)) + "*" + all[i]->regions[j];
			positions.children.push_back(position);
		}
	}
	items.push_back(positions);
}

// The list which has the item with the given path
static vector<OutlineItem>* FindSiblings(vector<OutlineItem>& items, const TextPath& path)
{
	vector<OutlineItem>* pItems = &items;
	for (size_t i = 0; i < path.size(); ++i)
	{
		if (path[i] < 0 || path[i] >= static_cast<int>(pItems->size()))
			return NULL;
		if (i + 1 < path.size())
			pItems = &(*pItems)[path[i]].children;
	}
	return path.empty() ? NULL : pItems;
}

void SetOutlineItemURL(OutlineItem& item, const GUTF8String& strURL)
{
	item.strURL = strURL;
	item.strPosition = GUTF8String();
	item.regions.clear();
}

OutlineItem* FindOutlineItem(vector<OutlineItem>& items, const TextPath& path)
{
	vector<OutlineItem>* pSiblings = FindSiblings(items, path);
	return pSiblings != NULL ? &(*pSiblings)[path.back()] : NULL;
}

bool MoveOutlineItem(vector<OutlineItem>& items, TextPath& path, OutlineMove move)
{
	vector<OutlineItem>* pSiblings = FindSiblings(items, path);
	if (pSiblings == NULL)
		return false;

	int nIndex = path.back();
	if (move == MoveUp || move == MoveDown)
	{
		int nOther = nIndex + (move == MoveUp ? -1 : 1);
		if (nOther < 0 || nOther >= static_cast<int>(pSiblings->size()))
			return false;
		swap((*pSiblings)[nIndex], (*pSiblings)[nOther]);
		path.back() = nOther;
		return true;
	}

	if (move == MoveIn ? nIndex == 0 : path.size() < 2)
		return false;

	OutlineItem item = (*pSiblings)[nIndex];
	pSiblings->erase(pSiblings->begin() + nIndex);
	if (move == MoveIn)
	{
		vector<OutlineItem>& children = (*pSiblings)[nIndex - 1].children;
		children.push_back(item);
		path.back() = nIndex - 1;
		path.push_back(static_cast<int>(children.size()) - 1);
		return true;
	}

	path.pop_back();
	return InsertOutlineItem(items, path, item);
}

bool DeleteOutlineItem(vector<OutlineItem>& items, TextPath& path)
{
	vector<OutlineItem>* pSiblings = FindSiblings(items, path);
	if (pSiblings == NULL)
		return false;

	pSiblings->erase(pSiblings->begin() + path.back());
	if (pSiblings->empty())
		path.pop_back();
	else
		path.back() = min(path.back(), static_cast<int>(pSiblings->size()) - 1);
	return true;
}

bool InsertOutlineItem(vector<OutlineItem>& items, TextPath& path, const OutlineItem& item)
{
	if (path.empty())
	{
		items.insert(items.begin(), item);
		path.push_back(0);
		return true;
	}

	vector<OutlineItem>* pSiblings = FindSiblings(items, path);
	if (pSiblings == NULL)
		return false;
	++path.back();
	pSiblings->insert(pSiblings->begin() + path.back(), item);
	return true;
}

static bool IsSameOutline(const vector<OutlineItem>& a, const vector<OutlineItem>& b)
{
	if (a.size() != b.size())
		return false;
	for (size_t i = 0; i < a.size(); ++i)
		if (a[i].strTitle != b[i].strTitle || a[i].strURL != b[i].strURL
				|| !IsSameOutline(a[i].children, b[i].children))
			return false;
	return true;
}

struct DocumentFile
{
	GP<DjVmDoc> pDoc;  // NULL for a single page
	GP<DataPool> pPool;
	GP<DjVmNav> pNav;

	void Read(const CString& strFileName)
	{
		pPool = DataPool::create(GURL::Filename::UTF8(MakeUTF8String(strFileName)));
		GP<IFFByteStream> in = IFFByteStream::create(pPool->get_stream());
		GUTF8String chkid;
		in->get_chunk(chkid);
		if (chkid == "FORM:DJVU" || chkid == "FORM:PM44" || chkid == "FORM:BM44")
			return;

		// Throws an exception if the pages are in separate files
		pDoc = DjVmDoc::create();
		pDoc->read(pPool);
		while (in->get_chunk(chkid) != 0)
		{
			if (chkid == "NAVM")
			{
				pNav = DjVmNav::create();
				pNav->decode(in->get_bytestream());
				break;
			}
			if (chkid.substr(0, 5) == "FORM:")
				break;
			in->seek_close_chunk();
		}
	}
};

static bool CheckDocument(const CString& strSource, const CString& strTarget, const DocumentEdits& edits)
{
	DocumentFile before, after;
	before.Read(strSource);
	after.Read(strTarget);

	vector<OutlineItem> outline, expected = edits.outline;
	LoadOutline(after.pNav, outline);
	if (!edits.bOutline)
		LoadOutline(before.pNav, expected);
	if (!IsSameOutline(outline, expected))
		return false;

	if (before.pDoc == NULL)
	{
		GP<DataPool> pAfter = after.pPool;
		if (after.pDoc != NULL)
		{
			if (after.pDoc->get_djvm_dir()->get_files_num() != 1)
				return false;
			pAfter = after.pDoc->get_data(after.pDoc->get_djvm_dir()->page_to_file(0)->get_load_name());
		}
		return CheckPage(before.pPool, pAfter, PageEdits(edits, 0));
	}
	if (after.pDoc == NULL)
		return false;

	GPList<DjVmDir::File> oldFiles = before.pDoc->get_djvm_dir()->get_files_list();
	GPList<DjVmDir::File> newFiles = after.pDoc->get_djvm_dir()->get_files_list();
	if (oldFiles.size() != newFiles.size())
		return false;

	for (GPosition i = oldFiles, j = newFiles; i && j; ++i, ++j)
	{
		const GP<DjVmDir::File> pOld = oldFiles[i], pNew = newFiles[j];
		if (pOld->get_load_name() != pNew->get_load_name() || pOld->get_title() != pNew->get_title()
				|| pOld->get_page_num() != pNew->get_page_num() || pOld->is_page() != pNew->is_page()
				|| pOld->is_include() != pNew->is_include() || pOld->is_thumbnails() != pNew->is_thumbnails()
				|| pOld->is_shared_anno() != pNew->is_shared_anno())
			return false;

		GP<DataPool> pOldData = before.pDoc->get_data(pOld->get_load_name());
		GP<DataPool> pNewData = after.pDoc->get_data(pNew->get_load_name());
		// Page -1 has no changes
		if (!CheckPage(pOldData, pNewData, PageEdits(edits, pOld->is_page() ? pOld->get_page_num() : -1)))
			return false;
	}
	return true;
}

bool WriteEditedDocument(const CString& strSource, const CString& strTarget, const DocumentEdits& edits)
{
	if (edits.bOutline && !IsValidOutline(edits.outline))
		return false;

	try
	{
		{
			DocumentFile doc;
			doc.Read(strSource);

			set<int> pages;
			for (map<int, TextZone>::const_iterator it = edits.text.begin(); it != edits.text.end(); ++it)
				pages.insert(it->first);
			for (map<int, AnnoItems>::const_iterator it = edits.anno.begin(); it != edits.anno.end(); ++it)
				pages.insert(it->first);
			int nPageCount = (doc.pDoc == NULL ? 1 : doc.pDoc->get_djvm_dir()->get_pages_num());
			if (!pages.empty() && (*pages.begin() < 0 || *pages.rbegin() >= nPageCount))
				return false;

			GP<DataPool> pSingle;
			if (doc.pDoc == NULL)
			{
				pSingle = doc.pPool;
				if (!pages.empty())
					pSingle = ReplaceChunks(pSingle, PageEdits(edits, 0));
				if (edits.bOutline && !edits.outline.empty())
				{
					// Only a document with a directory can have an outline
					doc.pDoc = DjVmDoc::create();
					doc.pDoc->insert_file(pSingle, DjVmDir::File::PAGE, "p0001.djvu", "p0001.djvu");
					pSingle = NULL;
				}
			}
			else
			{
				GP<DjVmDir> pDir = doc.pDoc->get_djvm_dir();
				for (set<int>::const_iterator it = pages.begin(); it != pages.end(); ++it)
				{
					GP<DjVmDir::File> pFile = pDir->page_to_file(*it);
					GUTF8String id = pFile->get_load_name();
					GP<DataPool> pPage = ReplaceChunks(doc.pDoc->get_data(id), PageEdits(edits, *it));
					int nPos = pDir->get_file_pos(pFile);
					doc.pDoc->delete_file(id);
					doc.pDoc->insert_file(pFile, pPage, nPos);
				}
			}

			// The library may still have the old contents of this file
			GURL urlTarget = GURL::Filename::UTF8(MakeUTF8String(strTarget));
			DataPool::load_file(urlTarget);
			GP<ByteStream> out = ByteStream::create(urlTarget, "wb");
			if (pSingle != NULL)
			{
				out->writall("AT&T", 4);
				string data = ReadPool(pSingle);
				out->writall(data.data(), data.length());
			}
			else
			{
				doc.pDoc->set_djvm_nav(edits.bOutline ? BuildOutline(edits.outline) : doc.pNav);
				doc.pDoc->write(out);
			}
			out->flush();
		}

		return CheckDocument(strSource, strTarget, edits);
	}
	catch (GException&)
	{
		return false;
	}
	catch (std::exception&)
	{
		return false;
	}
}
