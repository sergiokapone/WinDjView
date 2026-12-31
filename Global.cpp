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
//
//-----------------------------------------------------------------------------
//	MD5 digest implementation is based on libmd5-rfc
//  http://sourceforge.net/projects/libmd5-rfc/
//	Begin copyright notice for libmd5-rfc
//	***************************************************************************
//	Copyright (C) 1999, 2000, 2002 Aladdin Enterprises.  All rights reserved.
//
//	This software is provided 'as-is', without any express or implied
//	warranty.  In no event will the authors be held liable for any damages
//	arising from the use of this software.
//
//	Permission is granted to anyone to use this software for any purpose,
//	including commercial applications, and to alter it and redistribute it
//	freely, subject to the following restrictions:
//
//	1. The origin of this software must not be misrepresented; you must not
//	   claim that you wrote the original software. If you use this software
//	   in a product, an acknowledgment in the product documentation would be
//	   appreciated but is not required.
//	2. Altered source versions must be plainly marked as such, and must not be
//	   misrepresented as being the original software.
//	3. This notice may not be removed or altered from any source distribution.
//
//	L. Peter Deutsch
//	ghost@aladdin.com
//	***************************************************************************
//	End copyright notice for libmd5-rfc
//
//-----------------------------------------------------------------------------
//	Base64 encoder/decoder implementation is based on stringencoders
//	Begin copyright notice for stringencoders
//	***************************************************************************
//	MODP_B64 - High performance base64 encoder/decoder
//	http://code.google.com/p/stringencoders/
//
//	Copyright &copy; 2005, 2006, 2007  Nick Galbreath -- nickg [at] modp [dot] com
//	All rights reserved.
//
//	Redistribution and use in source and binary forms, with or without
//	modification, are permitted provided that the following conditions are
//	met:
//
//	  Redistributions of source code must retain the above copyright
//	  notice, this list of conditions and the following disclaimer.
//
//	  Redistributions in binary form must reproduce the above copyright
//	  notice, this list of conditions and the following disclaimer in the
//	  documentation and/or other materials provided with the distribution.
//
//	  Neither the name of the modp.com nor the names of its
//	  contributors may be used to endorse or promote products derived from
//	  this software without specific prior written permission.
//
//	THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
//	"AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
//	LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
//	A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
//	OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
//	SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
//	LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
//	DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
//	THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
//	(INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
//	OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
//
//	This is the standard "new" BSD license:
//	http://www.opensource.org/licenses/bsd-license.php
//	***************************************************************************
//	End copyright notice for stringencoders

#include "stdafx.h"
#include "Global.h"

#include "MyTheme.h"


// RefCount

RefCount::~RefCount()
{
}


// Observable

void Observable::AddObserver(Observer* observer)
{
	m_observers.insert(observer);
}

void Observable::RemoveObserver(Observer* observer)
{
	m_observers.erase(observer);
}

void Observable::UpdateObservers(const Message& message)
{
	for (std::set<Observer*>::iterator it = m_observers.begin(); it != m_observers.end(); )
	{
		Observer* observer = *it++;
		observer->OnUpdate(this, &message);
	}
}


// Version

struct VersionInfo
{
	VersionInfo();

	bool bNT, b2kPlus, bXPPlus, bVistaPlus;
};
static VersionInfo theVersionInfo;

VersionInfo::VersionInfo()
	: bNT(false), b2kPlus(false), bXPPlus(false), bVistaPlus(false)
{
	OSVERSIONINFO vi;
	vi.dwOSVersionInfoSize = sizeof(OSVERSIONINFO);
	if (::GetVersionEx(&vi))
	{
		bNT = (vi.dwPlatformId == VER_PLATFORM_WIN32_NT);
		if (bNT)
		{
			b2kPlus = (vi.dwMajorVersion >= 5);
			bXPPlus = (vi.dwMajorVersion > 5 || vi.dwMajorVersion == 5 && vi.dwMinorVersion >= 1);
			bVistaPlus = (vi.dwMajorVersion >= 6);
		}
	}
}

bool IsWinNT()
{
	return theVersionInfo.bNT;
}

bool IsWin2kOrLater()
{
	return theVersionInfo.b2kPlus;
}

bool IsWinXPOrLater()
{
	return theVersionInfo.bXPPlus;
}

bool IsWinVistaOrLater()
{
	return theVersionInfo.bVistaPlus;
}


// File functions

bool MoveToTrash(LPCTSTR lpszFileName)
{
	size_t nLength = _tcslen(lpszFileName);
	if (nLength >= _MAX_PATH)
		return false;

	// SHFileOperation needs an extra NULL character at the end
	TCHAR pszFileToDelete[_MAX_PATH + 1];
	_tcscpy(pszFileToDelete, lpszFileName);
	pszFileToDelete[nLength + 1] = 0;

	// Move to recycle bin
	SHFILEOPSTRUCT fo;
	ZeroMemory(&fo, sizeof(fo));
	fo.wFunc = FO_DELETE;
	fo.pFrom = pszFileToDelete;
	fo.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_NOERRORUI | FOF_SILENT;

	return (SHFileOperation(&fo) == 0);
}

bool GetTempNameNear(const CString& strPathName, CString& strTemp)
{
	int nSep = max(strPathName.ReverseFind('\\'), strPathName.ReverseFind('/'));
	CString strFolder = (nSep >= 0 ? strPathName.Left(nSep + 1) : CString(_T(".")));
	UINT nResult = ::GetTempFileName(strFolder, _T("wdv"), 0, strTemp.GetBuffer(MAX_PATH));
	strTemp.ReleaseBuffer();
	return nResult != 0;
}

static bool WriteWholeFile(const CString& strPathName, const void* pData, size_t nLength)
{
	HANDLE hFile = ::CreateFile(strPathName, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	if (hFile == INVALID_HANDLE_VALUE)
		return false;

	DWORD nWritten = 0;
	bool bResult = nLength <= MAXDWORD
			&& ::WriteFile(hFile, pData, static_cast<DWORD>(nLength), &nWritten, NULL)
			&& nWritten == nLength && ::FlushFileBuffers(hFile);
	return ::CloseHandle(hFile) && bResult;
}

bool WriteFileSafely(const CString& strPathName, const void* pData, size_t nLength)
{
	// A symbolic link should stay a link. The folder can be also closed for new files.
	DWORD dwAttrs = ::GetFileAttributes(strPathName);
	bool bLink = (dwAttrs != INVALID_FILE_ATTRIBUTES && (dwAttrs & FILE_ATTRIBUTE_REPARSE_POINT) != 0);
	CString strTemp;
	if (bLink || !GetTempNameNear(strPathName, strTemp))
		return WriteWholeFile(strPathName, pData, nLength);

	bool bResult = WriteWholeFile(strTemp, pData, nLength)
			&& ::MoveFileEx(strTemp, strPathName, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
	if (!bResult)
		::DeleteFile(strTemp);
	return bResult;
}


// String conversion

static bool ReadPageNumber(const CString& strText, int& i, int nPageCount, int& nPage)
{
	nPage = 0;
	int nStart = i;
	for (; i < strText.GetLength() && strText[i] >= '0' && strText[i] <= '9'; ++i)
	{
		nPage = 10*nPage + (strText[i] - '0');
		if (nPage > nPageCount)
			return false;
	}
	return i > nStart && nPage > 0;
}

static void SkipSpaces(const CString& strText, int& i)
{
	while (i < strText.GetLength() && (strText[i] <= ' ' || strText[i] == 0xA0))
		++i;
}

CString AddFileType(const CString& strFilter, const CString& strOther)
{
	int nEnd = strOther.Find('|');
	nEnd = (nEnd == -1 ? -1 : strOther.Find('|', nEnd + 1));
	if (nEnd == -1)
		return strFilter;

	CString strResult = strFilter;
	strResult.TrimRight('|');
	return strResult + _T("|") + strOther.Left(nEnd) + _T("||");
}

CString FillFileTemplate(const CString& strPathName, const CString& strText)
{
	int nName = max(strPathName.ReverseFind('\\'), strPathName.ReverseFind('/')) + 1;
	CString strPath = strPathName.Left(nName), strName = strPathName.Mid(nName);

	CString strExt;
	int nDot = strName.ReverseFind('.');
	if (nDot != -1)
		strExt = strName.Mid(nDot + 1).MakeLower();
	static const TCHAR* pszImages[] = { _T("bmp"), _T("png"), _T("gif"), _T("tif"), _T("tiff"), _T("jpg"), _T("jpeg") };
	for (int i = 0; i < sizeof(pszImages)/sizeof(pszImages[0]); ++i)
	{
		if (strExt == pszImages[i])
		{
			strName = strName.Left(nDot);
			strExt.Empty();
			break;
		}
	}

	int nEnd = strName.ReverseFind('#') + 1;
	if (nEnd > 0)
	{
		int nStart = nEnd;
		while (nStart > 0 && strName[nStart - 1] == '#')
			--nStart;
		strName = strName.Left(nStart) + strText + strName.Mid(nEnd);
	}

	if (strExt != _T("djvu") && strExt != _T("djv"))
		strName += _T(".djvu");
	return strPath + strName;
}

bool ParsePageNumber(const CString& strText, int nPageCount, int& nPage)
{
	CString strNumber = strText;
	strNumber.Trim();
	for (int i = 0; i < strNumber.GetLength(); ++i)
		if (strNumber[i] < '0' || strNumber[i] > '9')
			return false;

	set<int> pages;
	if (!ParsePageNumbers(strNumber, nPageCount, pages) || pages.size() != 1)
		return false;
	nPage = *pages.begin();
	return true;
}

vector<CString> GetFilterNames(const CString& strFilter)
{
	vector<CString> names;
	int nStart = 0;
	while (nStart < strFilter.GetLength() && strFilter[nStart] != '|')
	{
		int nEnd = strFilter.Find('|', nStart);
		if (nEnd == -1)
			break;
		names.push_back(strFilter.Mid(nStart, nEnd - nStart));

		// Skip the mask
		nStart = strFilter.Find('|', nEnd + 1);
		if (nStart == -1)
			break;
		++nStart;
	}
	return names;
}

bool ParsePageNumbers(const CString& strText, int nPageCount, set<int>& pages)
{
	pages.clear();
	set<int> result;

	int i = 0;
	SkipSpaces(strText, i);
	while (i < strText.GetLength())
	{
		int nFirst, nLast;
		if (!ReadPageNumber(strText, i, nPageCount, nFirst))
			return false;
		nLast = nFirst;
		SkipSpaces(strText, i);

		// Hyphen, en dash or em dash
		if (i < strText.GetLength() && (strText[i] == '-' || strText[i] == 0x2013 || strText[i] == 0x2014))
		{
			++i;
			SkipSpaces(strText, i);
			if (i == strText.GetLength() || strText[i] == ',' || strText[i] == ';')
				nLast = nPageCount;
			else if (!ReadPageNumber(strText, i, nPageCount, nLast))
				return false;
			SkipSpaces(strText, i);
		}

		if (nFirst > nLast)
			swap(nFirst, nLast);
		for (int nPage = nFirst; nPage <= nLast; ++nPage)
			result.insert(nPage - 1);

		// Numbers can be separated with spaces only
		if (i < strText.GetLength() && (strText[i] == ',' || strText[i] == ';'))
		{
			++i;
			SkipSpaces(strText, i);
		}
	}

	pages.swap(result);
	return !pages.empty();
}

void MakeUTF8File(const wstring& text, string& result)
{
	result = "\xEF\xBB\xBF";
	int nLength = static_cast<int>(text.length());
	int nSize = (nLength == 0 ? 0 : ::WideCharToMultiByte(CP_UTF8, 0, text.c_str(), nLength, NULL, 0, NULL, NULL));
	if (nSize <= 0)
		return;

	size_t nMark = result.length();
	result.resize(nMark + nSize);
	::WideCharToMultiByte(CP_UTF8, 0, text.c_str(), nLength, &result[nMark], nSize, NULL, NULL);
}

GUTF8String MakeUTF8String(const CString& strText)
{
	LPCWSTR pszUnicodeText = strText;
	int nSize = ::WideCharToMultiByte(CP_UTF8, 0, pszUnicodeText, -1, NULL, 0, NULL, NULL);
	if (nSize == 0)
		return "";

	LPSTR pszTextUTF8 = new CHAR[nSize];
	::WideCharToMultiByte(CP_UTF8, 0, pszUnicodeText, -1, pszTextUTF8, nSize, NULL, NULL);

	GUTF8String utf8String(pszTextUTF8);
	delete[] pszTextUTF8;

	return utf8String;
}

GUTF8String MakeUTF8String(const wstring& strText)
{
	LPCWSTR pszUnicodeText = (LPCWSTR)strText.c_str();
	int nSize = ::WideCharToMultiByte(CP_UTF8, 0, pszUnicodeText, -1, NULL, 0, NULL, NULL);
	if (nSize == 0)
		return "";

	LPSTR pszTextUTF8 = new CHAR[nSize];
	::WideCharToMultiByte(CP_UTF8, 0, pszUnicodeText, -1, pszTextUTF8, nSize, NULL, NULL);

	GUTF8String utf8String(pszTextUTF8);
	delete[] pszTextUTF8;

	return utf8String;
}

bool ParseNumber(const CString& strText, double& fValue)
{
	static _locale_t locale = _create_locale(LC_ALL, "C");

	CString strNumber = strText;
	strNumber.Replace(',', '.');
	TCHAR* pEnd = NULL;
	double fResult = _tcstod_l(strNumber, &pEnd, locale);
	if (pEnd == (LPCTSTR) strNumber || !_finite(fResult))
		return false;

	fValue = fResult;
	return true;
}

void ParsePosition(const GUTF8String& strText, double& fX, double& fY)
{
	CString strX, strY = MakeCString(strText);
	int nDelim = max(strY.Find(','), strY.Find(';'));
	if (nDelim != -1)
	{
		strX = strY.Left(nDelim);
		strY = strY.Mid(nDelim + 1);
	}

	const double fLimit = 1e9;  // Will be converted to int
	fX = fY = 0.0;
	ParseNumber(strX, fX);
	ParseNumber(strY, fY);
	fX = max(-fLimit, min(fLimit, fX));
	fY = max(-fLimit, min(fLimit, fY));
}

CString MakePageFileName(const CString& strTitle, int nPage, bool bSelection)
{
	return strTitle + FormatString(_T("_%04d%s"), nPage + 1, bSelection ? _T("-sel") : _T(""));
}

bool IsWebLink(const CString& strURL)
{
	static const TCHAR* pszSafe[] = { _T("http://"), _T("https://"), _T("mailto:") };
	for (int i = 0; i < sizeof(pszSafe)/sizeof(pszSafe[0]); ++i)
	{
		int nLength = static_cast<int>(_tcslen(pszSafe[i]));
		if (strURL.GetLength() > nLength && _tcsnicmp(strURL, pszSafe[i], nLength) == 0)
			return true;
	}
	return false;
}

CString NormalizeLink(const CString& strURL)
{
	CString strResult;
	for (int i = 0; i < strURL.GetLength(); ++i)
	{
		// The address becomes a part of a command line
		if (strURL[i] == '\"')
			strResult += _T("%22");
		else if (strURL[i] >= 0x20 && strURL[i] != 0x7F)
			strResult += strURL[i];
	}
	strResult.Trim();
	if (_tcsnicmp(strResult, _T("www."), 4) == 0)
		strResult = _T("http://") + strResult;
	return strResult;
}

int ReadUTF8Character(const char* str, int& nBytes)
{
	const unsigned char* s = reinterpret_cast<const unsigned char*>(str);
	unsigned char c = s[0];

	if (c < 0x80)
	{
		nBytes = 1;
		return c;
	}
	else if (c < 0xC2)
	{
		return -1;
	}
	else if (c < 0xE0)
	{
		if (s[1] == 0 || (s[1] ^ 0x80) >= 0x40)
			return -1;
		nBytes = 2;
		return ((s[0] & 0x1F) << 6) + (s[1] ^ 0x80);
	}
	else if (c < 0xF0)
	{
		if (s[1] == 0 || s[2] == 0 || (s[1] ^ 0x80) >= 0x40
				|| (s[2] ^ 0x80) >= 0x40 || (c == 0xE0 && s[1] < 0xA0))
			return -1;
		nBytes = 3;
		return ((s[0] & 0xF) << 12) + ((s[1] ^ 0x80) << 6) + (s[2] ^ 0x80);
	}
	else if (c < 0xF5)
	{
		if (s[1] == 0 || s[2] == 0 || s[3] == 0 || (s[1] ^ 0x80) >= 0x40
				|| (s[2] ^ 0x80) >= 0x40 || (s[3] ^ 0x80) >= 0x40
				|| (c == 0xF0 && s[1] < 0x90) || (c == 0xF4 && s[1] > 0x8F))
			return -1;
		nBytes = 4;
		return ((s[0] & 0x07) << 18) + ((s[1] ^ 0x80) << 12) + ((s[2] ^ 0x80) << 6)
				+ (s[3] ^ 0x80);
	}
	else
		return -1;
}

bool IsValidUTF8(const char* pszText)
{
	const char* s = pszText;
	while (*s != 0)
	{
		int nBytes = 0;
		if (ReadUTF8Character(s, nBytes) < 0)
			return false;
		s += nBytes;
	}

	return true;
}

CString MakeCString(const GUTF8String& text)
{
	CString strResult;
	if (text.length() == 0)
		return strResult;

	// Prepare Unicode text
	LPWSTR pszUnicodeText = NULL;
	int nResult = 0;

	// Bookmarks or annotations may not be encoded in UTF-8
	// (when file was created by old software)
	// Treat input string as non-UTF8 if it is not well-formed
	DWORD dwFlags = 0;

	// Only Windows XP supports checking for invalid characters in UTF8 encoding
	// inside MultiByteToWideChar function
	if (IsWinXPOrLater())
		dwFlags |= MB_ERR_INVALID_CHARS;

	// Make our own check anyway
	if (!IsValidUTF8(text))
	{
		strResult = (LPCSTR)text;
		return strResult;
	}

	int nSize = ::MultiByteToWideChar(CP_UTF8, dwFlags, (LPCSTR)text, -1, NULL, 0);
	if (nSize != 0)
	{
		pszUnicodeText = new WCHAR[nSize];
		nResult = ::MultiByteToWideChar(CP_UTF8, dwFlags, (LPCSTR)text, -1, pszUnicodeText, nSize);
	}

	if (nResult != 0)
		strResult = pszUnicodeText;
	else
		strResult = (LPCSTR)text;

	delete[] pszUnicodeText;
	return strResult;
}

CString MakeCString(const wstring& text)
{
	return CString((LPCWSTR)text.c_str());
}

void MakeWString(const CString& strText, wstring& result)
{
	LPCTSTR pszText = (LPCTSTR)strText;
	result = (const wchar_t*)pszText;
}

bool MakeWString(const GUTF8String& text, wstring& result)
{
	if (text.length() == 0)
	{
		result.resize(0);
		return true;
	}

	// Prepare Unicode text
	LPWSTR pszUnicodeText = NULL;
	int nResult = 0;

	DWORD dwFlags = 0;

	// Only Windows XP supports checking for invalid characters in UTF8 encoding
	// inside MultiByteToWideChar function
	if (IsWinXPOrLater())
		dwFlags |= MB_ERR_INVALID_CHARS;

	// Make our own check anyway
	int nSize;
	if (IsValidUTF8(text) && (nSize = ::MultiByteToWideChar(CP_UTF8, dwFlags,
			(LPCSTR)text, -1, NULL, 0)) > 1)
	{
		result.resize(nSize - 1);
		nResult = ::MultiByteToWideChar(CP_UTF8, dwFlags, (LPCSTR)text, -1,
			(LPWSTR)result.data(), nSize);
		return (nResult != 0);
	}
	else
	{
		int nSize = ::MultiByteToWideChar(CP_ACP, 0, (LPCSTR) text, -1, NULL, 0);
		if (nSize <= 1)
		{
			result.clear();
			return (nSize == 1);
		}
		vector<wchar_t> buf(nSize);
		int nConv = ::MultiByteToWideChar(CP_ACP, 0, (LPCSTR) text, -1, &buf[0], nSize);
		if (nConv <= 1)
		{
			result.clear();
			return (nConv == 1);
		}
		result.assign(&buf[0], nConv - 1);
		return true;
	}
}

void MakeANSIString(const wstring& text, string& result)
{
	if (text.empty())
	{
		result.clear();
		return;
	}
	DWORD dwFlags = (::GetACP() == CP_UTF8 ? 0 : WC_COMPOSITECHECK | WC_DISCARDNS);
	int nSize = ::WideCharToMultiByte(CP_ACP, dwFlags,
		text.c_str(), -1, NULL, 0, NULL, NULL);
	if (nSize <= 0 && dwFlags != 0)
	{
		dwFlags = 0;
		nSize = ::WideCharToMultiByte(CP_ACP, 0,
			text.c_str(), -1, NULL, 0, NULL, NULL);
	}
	if (nSize <= 1)
	{
		result.clear();
		return;
	}
	vector<char> buf(nSize);
	int nConv = ::WideCharToMultiByte(CP_ACP, dwFlags,
		text.c_str(), -1, &buf[0], nSize, NULL, NULL);
	if (nConv > 1)
		result.assign(&buf[0], nConv - 1);
	else
		result.clear();
}

void MakeANSIString(const CString& strText, string& result)
{
	if (strText.IsEmpty())
	{
		result.clear();
		return;
	}
	DWORD dwFlags = (::GetACP() == CP_UTF8 ? 0 : WC_COMPOSITECHECK | WC_DISCARDNS);
	int nSize = ::WideCharToMultiByte(CP_ACP, dwFlags,
		(LPCWSTR)strText, -1, NULL, 0, NULL, NULL);
	if (nSize <= 0 && dwFlags != 0)
	{
		dwFlags = 0;
		nSize = ::WideCharToMultiByte(CP_ACP, 0,
			(LPCWSTR)strText, -1, NULL, 0, NULL, NULL);
	}
	if (nSize <= 1)
	{
		result.clear();
		return;
	}
	vector<char> buf(nSize);
	int nConv = ::WideCharToMultiByte(CP_ACP, dwFlags,
		(LPCWSTR)strText, -1, &buf[0], nSize, NULL, NULL);
	if (nConv > 1)
		result.assign(&buf[0], nConv - 1);
	else
		result.clear();
}


// System fonts

void CreateSystemDialogFont(CFont& font)
{
	if (font.m_hObject != NULL)
		font.DeleteObject();

	LOGFONT lf;

	HGDIOBJ hFont = (HFONT)::GetStockObject(DEFAULT_GUI_FONT);
	::GetObject(hFont, sizeof(LOGFONT), &lf);

	if (IsWin2kOrLater())
		_tcscpy(lf.lfFaceName, _T("MS Shell Dlg 2"));

	// The stock font may stay small on a scaled display. Dialogs use 8 points.
	if (GetScreenDPI() != c_nDefaultDPI)
		lf.lfHeight = -::MulDiv(8, GetScreenDPI(), 72);

	font.CreateFontIndirect(&lf);
}

void CreateSystemIconFont(CFont& font)
{
	if (font.m_hObject != NULL)
		font.DeleteObject();

	LOGFONT lf;

	if (IsThemed())
	{
		LOGFONTW lfw;
		HRESULT hr = XPGetThemeSysFont(NULL, TMT_ICONTITLEFONT, &lfw);
		if (SUCCEEDED(hr))
		{
			memcpy(&lf, &lfw, sizeof(LOGFONT));
			font.CreateFontIndirect(&lf);
			return;
		}
	}

	if (!SystemParametersInfo(SPI_GETICONTITLELOGFONT, sizeof(LOGFONT), &lf, 0))
	{
		CreateSystemDialogFont(font);
		return;
	}

	font.CreateFontIndirect(&lf);
}

void CreateSystemMenuFont(CFont& font)
{
	if (font.m_hObject != NULL)
		font.DeleteObject();

	LOGFONT lf;

	if (IsThemed())
	{
		LOGFONTW lfw;
		HRESULT hr = XPGetThemeSysFont(NULL, TMT_MENUFONT, &lfw);
		if (SUCCEEDED(hr))
		{
			memcpy(&lf, &lfw, sizeof(LOGFONT));
			font.CreateFontIndirect(&lf);
			return;
		}
	}

	NONCLIENTMETRICS ncm;
	ncm.cbSize = sizeof(NONCLIENTMETRICS);
	if (!SystemParametersInfo(SPI_GETNONCLIENTMETRICS, sizeof(NONCLIENTMETRICS), &ncm, 0))
	{
		CreateSystemDialogFont(font);
		return;
	}

	font.CreateFontIndirect(&ncm.lfMenuFont);
}


// MonitorAPI

struct MonitorAPI
{
	MonitorAPI();
	~MonitorAPI();

	struct MonitorInfo
	{
		MonitorInfo() : cbSize(sizeof(MonitorInfo)) {}

		DWORD cbSize;
		RECT rcMonitor;
		RECT rcWork;
		DWORD dwFlags;
	};

	enum
	{
		DefaultToNull = 0,
		DefaultToPrimary = 1,
		DefaultToNearest = 2
	};

	typedef HANDLE (WINAPI* pfnMonitorFromPoint)(POINT pt, DWORD dwFlags);
	typedef BOOL (WINAPI* pfnGetMonitorInfo)(HANDLE hMonitor, MonitorInfo* pmi);
	typedef HANDLE (WINAPI* pfnMonitorFromWindow)(HWND hWnd, DWORD dwFlags);

	pfnMonitorFromPoint pMonitorFromPoint;
	pfnMonitorFromWindow pMonitorFromWindow;
	pfnGetMonitorInfo pGetMonitorInfo;

	bool IsLoaded() const { return hUser32 != NULL; }

	HINSTANCE hUser32;
};

static MonitorAPI theMonitorAPI;

MonitorAPI::MonitorAPI()
	: pMonitorFromPoint(NULL),
	  pMonitorFromWindow(NULL),
	  pGetMonitorInfo(NULL)
{
	hUser32 = ::LoadLibrary(_T("user32.dll"));
	if (hUser32 != NULL)
	{
		pMonitorFromPoint = (pfnMonitorFromPoint) ::GetProcAddress(hUser32, "MonitorFromPoint");
		pMonitorFromWindow = (pfnMonitorFromWindow) ::GetProcAddress(hUser32, "MonitorFromWindow");
		pGetMonitorInfo = (pfnGetMonitorInfo) ::GetProcAddress(hUser32, "GetMonitorInfoA");

		if (pMonitorFromPoint == NULL
				|| pMonitorFromWindow == NULL
				|| pGetMonitorInfo == NULL)
		{
			::FreeLibrary(hUser32);
			hUser32 = NULL;
		}
	}
}

MonitorAPI::~MonitorAPI()
{
	if (hUser32 != NULL)
		::FreeLibrary(hUser32);
}

CRect GetMonitorWorkArea(const CPoint& point)
{
	CRect rcWorkArea;

	if (!::SystemParametersInfo(SPI_GETWORKAREA, 0, (PVOID)&rcWorkArea, false))
	{
		CSize szScreen(::GetSystemMetrics(SM_CXSCREEN), ::GetSystemMetrics(SM_CYSCREEN));
		rcWorkArea = CRect(CPoint(0, 0), szScreen);
	}

	if (theMonitorAPI.IsLoaded())
	{
		MonitorAPI::MonitorInfo mi;
		HANDLE hMonitor = theMonitorAPI.pMonitorFromPoint(point, MonitorAPI::DefaultToNearest);
		if (hMonitor != NULL && theMonitorAPI.pGetMonitorInfo(hMonitor, &mi))
			rcWorkArea = mi.rcWork;
	}

	return rcWorkArea;
}

CRect GetMonitorWorkArea(CWnd* pWnd)
{
	CRect rcWorkArea;

	if (!::SystemParametersInfo(SPI_GETWORKAREA, 0, (PVOID)&rcWorkArea, false))
	{
		CSize szScreen(::GetSystemMetrics(SM_CXSCREEN), ::GetSystemMetrics(SM_CYSCREEN));
		rcWorkArea = CRect(CPoint(0, 0), szScreen);
	}

	if (theMonitorAPI.IsLoaded())
	{
		MonitorAPI::MonitorInfo mi;
		HANDLE hMonitor = theMonitorAPI.pMonitorFromWindow(pWnd->GetSafeHwnd(), MonitorAPI::DefaultToNearest);
		if (hMonitor != NULL && theMonitorAPI.pGetMonitorInfo(hMonitor, &mi))
			rcWorkArea = mi.rcWork;
	}

	return rcWorkArea;
}

CRect GetMonitorRect(CWnd* pWnd)
{
	CSize szScreen(::GetSystemMetrics(SM_CXSCREEN), ::GetSystemMetrics(SM_CYSCREEN));
	CRect rcMonitor(CPoint(0, 0), szScreen);

	if (theMonitorAPI.IsLoaded())
	{
		MonitorAPI::MonitorInfo mi;
		HANDLE hMonitor = theMonitorAPI.pMonitorFromWindow(pWnd->GetSafeHwnd(), MonitorAPI::DefaultToNearest);
		if (hMonitor != NULL && theMonitorAPI.pGetMonitorInfo(hMonitor, &mi))
			rcMonitor = mi.rcMonitor;
	}

	return rcMonitor;
}

UINT GetMouseScrollLines()
{
	static UINT uCachedScrollLines = 0;
	if (uCachedScrollLines == 0)
	{
		::SystemParametersInfo(SPI_GETWHEELSCROLLLINES, 0, &uCachedScrollLines, false);
		if (uCachedScrollLines == 0)
			uCachedScrollLines = 3;  // reasonable default
	}

	return uCachedScrollLines;
}

bool IsFromCurrentProcess(CWnd* pWnd)
{
	DWORD dwProcessId = 0;
	::GetWindowThreadProcessId(pWnd->GetSafeHwnd(), &dwProcessId);
	return (dwProcessId == ::GetCurrentProcessId());
}

void ParseVersion(const CString& strVersion, vector<int>& result)
{
	result.clear();
	int num = 0;
	for (int i = 0; i < strVersion.GetLength(); ++i)
	{
		TCHAR c = strVersion[i];
		if (c >= '0' && c <= '9')
		{
			num = num*10 + (c - '0');
		}
		else if (c == '.')
		{
			result.push_back(num);
			num = 0;
		}
		else
			break;
	}
	if (num != 0)
		result.push_back(num);
	while (!result.empty() && result.back() == 0)
		result.pop_back();
}

int CompareVersions(const CString& strFirst, const CString& strSecond)
{
	vector<int> v1, v2;
	ParseVersion(strFirst, v1);
	ParseVersion(strSecond, v2);
	for (size_t i = 0; i < v1.size() || i < v2.size(); ++i)
	{
		if (i >= v1.size())
			return -1;
		else if (i >= v2.size())
			return 1;
		else if (v1[i] < v2[i])
			return -1;
		else if (v1[i] > v2[i])
			return 1;
	}
	return 0;
}

CString FormatDouble(double fValue)
{
	char nDecimalPoint = localeconv()->decimal_point[0];

	CString strResult = FormatString(_T("%.6f"), fValue);
	while (!strResult.IsEmpty() && strResult[strResult.GetLength() - 1] == '0')
		strResult = strResult.Left(strResult.GetLength() - 1);

	if (!strResult.IsEmpty() && strResult[strResult.GetLength() - 1] == nDecimalPoint)
		strResult = strResult.Left(strResult.GetLength() - 1);

	if (strResult.IsEmpty())
		strResult = _T("0");

	return strResult;
}

void AFXAPI DDX_MyText(CDataExchange* pDX, int nIDC, double& value, double def, LPCTSTR pszSuffix)
{
	CString strText = FormatDouble(value) + pszSuffix;
	DDX_Text(pDX, nIDC, strText);

	if (pDX->m_bSaveAndValidate)
	{
		if (_stscanf(strText, _T("%lf"), &value) != 1)
			value = def;
	}
}

void AFXAPI DDX_MyText(CDataExchange* pDX, int nIDC, DWORD& value, DWORD def, LPCTSTR pszSuffix)
{
	CString strText = FormatString(_T("%u%s"), value, CString(pszSuffix));
	DDX_Text(pDX, nIDC, strText);

	if (pDX->m_bSaveAndValidate)
	{
		if (_stscanf(strText, _T("%u"), &value) != 1)
			value = def;
	}
}

void SendMessageToVisibleDescendants(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
	for (HWND hWndChild = ::GetTopWindow(hWnd); hWndChild != NULL;
		 hWndChild = ::GetNextWindow(hWndChild, GW_HWNDNEXT))
	{
		LONG lStyle = ::GetWindowLong(hWndChild, GWL_STYLE);
		if ((lStyle & WS_VISIBLE) == 0)
			continue;

		::SendMessage(hWndChild, message, wParam, lParam);

		// send to child windows after parent
		if (::GetTopWindow(hWndChild) != NULL)
			SendMessageToVisibleDescendants(hWndChild, message, wParam, lParam);
	}
}


// MD5 digest implementation

struct MD5::State
{
	DWORD abcd[4];
	DWORD count[2];
	BYTE buf[64];

	State()
	{
		abcd[0] = 0x67452301UL;
		abcd[1] = 0xefcdab89UL;
		abcd[2] = 0x98badcfeUL;
		abcd[3] = 0x10325476UL;
		count[0] = 0;
		count[1] = 0;
	}
};

static const unsigned char pad[64] =
{
	0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};

#define	F(b, c, d) ((((c) ^ (d)) & (b)) ^ (d))
#define	G(b, c, d) ((((b) ^ (c)) & (d)) ^ (c))
#define	H(b, c, d) ((b) ^ (c) ^ (d))
#define	I(b, c, d) (((~(d)) | (b)) ^ (c))

#define ROTATE(a, n) _lrotl(a, n)

#define STEP(f, a, b, c, d, k, s, t) \
	{\
		a += ((k) + (t) + f((b), (c), (d)));\
		a = ROTATE(a, s) + b;\
	};


MD5::MD5(const MD5& md5)
	: state(NULL)
{
	memmove(md, md5.md, sizeof(md));
}

MD5::~MD5()
{
	delete state;
}

MD5& MD5::operator=(const MD5& md5)
{
	if (this != &md5)
	{
		delete state;
		state = NULL;
		memmove(md, md5.md, sizeof(md));
	}
	return *this;
}

CString MD5::ToString() const
{
	CString result;
	LPTSTR psz = result.GetBuffer(2*sizeof(md));
	for (size_t i = 0; i < sizeof(md); ++i)
	{
		unsigned char lo = md[i] & 0x0F;
		unsigned char hi = md[i] >> 4;
		psz[2*i] = (hi <= 9 ? '0' + hi : 'A' + hi - 10);
		psz[2*i + 1] = (lo <= 9 ? '0' + lo : 'A' + lo - 10);
	}
	result.ReleaseBuffer(2*sizeof(md));
	return result;
}

MD5::MD5()
{
	ZeroMemory(md, sizeof(md));
	state = new State();
}

MD5::MD5(const void* data, size_t len)
{
	ZeroMemory(md, sizeof(md));
	state = new State();
	Append(data, len);
	Finish();
}

void MD5::Block(const void* data)
{
	const DWORD* x = (const DWORD*) data;
	DWORD a, b, c, d;

	DWORD xbuf[16];
	if ((reinterpret_cast<size_t>(data) & 3) != 0)
	{
		// Not properly aligned, need to copy the data first
		memcpy(xbuf, data, 64);
		x = xbuf;
	}

	a = state->abcd[0];
	b = state->abcd[1];
	c = state->abcd[2];
	d = state->abcd[3];

	STEP(F, a, b, c, d, x[ 0],  7, 0xd76aa478L);
	STEP(F, d, a, b, c, x[ 1], 12, 0xe8c7b756L);
	STEP(F, c, d, a, b, x[ 2], 17, 0x242070dbL);
	STEP(F, b, c, d, a, x[ 3], 22, 0xc1bdceeeL);
	STEP(F, a, b, c, d, x[ 4],  7, 0xf57c0fafL);
	STEP(F, d, a, b, c, x[ 5], 12, 0x4787c62aL);
	STEP(F, c, d, a, b, x[ 6], 17, 0xa8304613L);
	STEP(F, b, c, d, a, x[ 7], 22, 0xfd469501L);
	STEP(F, a, b, c, d, x[ 8],  7, 0x698098d8L);
	STEP(F, d, a, b, c, x[ 9], 12, 0x8b44f7afL);
	STEP(F, c, d, a, b, x[10], 17, 0xffff5bb1L);
	STEP(F, b, c, d, a, x[11], 22, 0x895cd7beL);
	STEP(F, a, b, c, d, x[12],  7, 0x6b901122L);
	STEP(F, d, a, b, c, x[13], 12, 0xfd987193L);
	STEP(F, c, d, a, b, x[14], 17, 0xa679438eL);
	STEP(F, b, c, d, a, x[15], 22, 0x49b40821L);
	STEP(G, a, b, c, d, x[ 1],  5, 0xf61e2562L);
	STEP(G, d, a, b, c, x[ 6],  9, 0xc040b340L);
	STEP(G, c, d, a, b, x[11], 14, 0x265e5a51L);
	STEP(G, b, c, d, a, x[ 0], 20, 0xe9b6c7aaL);
	STEP(G, a, b, c, d, x[ 5],  5, 0xd62f105dL);
	STEP(G, d, a, b, c, x[10],  9, 0x02441453L);
	STEP(G, c, d, a, b, x[15], 14, 0xd8a1e681L);
	STEP(G, b, c, d, a, x[ 4], 20, 0xe7d3fbc8L);
	STEP(G, a, b, c, d, x[ 9],  5, 0x21e1cde6L);
	STEP(G, d, a, b, c, x[14],  9, 0xc33707d6L);
	STEP(G, c, d, a, b, x[ 3], 14, 0xf4d50d87L);
	STEP(G, b, c, d, a, x[ 8], 20, 0x455a14edL);
	STEP(G, a, b, c, d, x[13],  5, 0xa9e3e905L);
	STEP(G, d, a, b, c, x[ 2],  9, 0xfcefa3f8L);
	STEP(G, c, d, a, b, x[ 7], 14, 0x676f02d9L);
	STEP(G, b, c, d, a, x[12], 20, 0x8d2a4c8aL);
	STEP(H, a, b, c, d, x[ 5],  4, 0xfffa3942L);
	STEP(H, d, a, b, c, x[ 8], 11, 0x8771f681L);
	STEP(H, c, d, a, b, x[11], 16, 0x6d9d6122L);
	STEP(H, b, c, d, a, x[14], 23, 0xfde5380cL);
	STEP(H, a, b, c, d, x[ 1],  4, 0xa4beea44L);
	STEP(H, d, a, b, c, x[ 4], 11, 0x4bdecfa9L);
	STEP(H, c, d, a, b, x[ 7], 16, 0xf6bb4b60L);
	STEP(H, b, c, d, a, x[10], 23, 0xbebfbc70L);
	STEP(H, a, b, c, d, x[13],  4, 0x289b7ec6L);
	STEP(H, d, a, b, c, x[ 0], 11, 0xeaa127faL);
	STEP(H, c, d, a, b, x[ 3], 16, 0xd4ef3085L);
	STEP(H, b, c, d, a, x[ 6], 23, 0x04881d05L);
	STEP(H, a, b, c, d, x[ 9],  4, 0xd9d4d039L);
	STEP(H, d, a, b, c, x[12], 11, 0xe6db99e5L);
	STEP(H, c, d, a, b, x[15], 16, 0x1fa27cf8L);
	STEP(H, b, c, d, a, x[ 2], 23, 0xc4ac5665L);
	STEP(I, a, b, c, d, x[ 0],  6, 0xf4292244L);
	STEP(I, d, a, b, c, x[ 7], 10, 0x432aff97L);
	STEP(I, c, d, a, b, x[14], 15, 0xab9423a7L);
	STEP(I, b, c, d, a, x[ 5], 21, 0xfc93a039L);
	STEP(I, a, b, c, d, x[12],  6, 0x655b59c3L);
	STEP(I, d, a, b, c, x[ 3], 10, 0x8f0ccc92L);
	STEP(I, c, d, a, b, x[10], 15, 0xffeff47dL);
	STEP(I, b, c, d, a, x[ 1], 21, 0x85845dd1L);
	STEP(I, a, b, c, d, x[ 8],  6, 0x6fa87e4fL);
	STEP(I, d, a, b, c, x[15], 10, 0xfe2ce6e0L);
	STEP(I, c, d, a, b, x[ 6], 15, 0xa3014314L);
	STEP(I, b, c, d, a, x[13], 21, 0x4e0811a1L);
	STEP(I, a, b, c, d, x[ 4],  6, 0xf7537e82L);
	STEP(I, d, a, b, c, x[11], 10, 0xbd3af235L);
	STEP(I, c, d, a, b, x[ 2], 15, 0x2ad7d2bbL);
	STEP(I, b, c, d, a, x[ 9], 21, 0xeb86d391L);

	state->abcd[0] += a;
	state->abcd[1] += b;
	state->abcd[2] += c;
	state->abcd[3] += d;
}

void MD5::Append(const void *data, size_t len)
{
	ASSERT(state != NULL);
	if (len == 0)
		return;

	const unsigned char* p = (unsigned char*) data;
	size_t left = len;
	size_t offset = (state->count[0] >> 3) & 63;
	DWORD nbits = len << 3;

	// Update the message length
	state->count[1] += len >> 29;
	state->count[0] += nbits;
	if (state->count[0] < nbits)
		state->count[1]++;

	// Process an initial partial block
	if (offset)
	{
		size_t ncopy = min(64 - offset, len);

		memcpy(state->buf + offset, p, ncopy);
		if (offset + ncopy < 64)
			return;

		p += ncopy;
		left -= ncopy;
		Block(state->buf);
	}

	// Process full blocks
	for (; left >= 64; left -= 64, p += 64)
		Block(p);

	// Process a final partial block
	if (left)
		memcpy(state->buf, p, left);
}

void MD5::Finish()
{
	ASSERT(state != NULL);

	unsigned char data[8];
	int i;

	// Save the length before padding
	for (i = 0; i < 8; ++i)
		data[i] = static_cast<unsigned char>(state->count[i >> 2] >> ((i & 3) << 3));

	// Pad to 56 bytes mod 64
	Append(pad, ((55 - (state->count[0] >> 3)) & 63) + 1);

	// Append the length
	Append(data, 8);

	for (i = 0; i < 16; ++i)
		md[i] = static_cast<unsigned char>(state->abcd[i >> 2] >> ((i & 3) << 3));

	delete state;
	state = NULL;
}


// Base64 encoder/decoder

#define CHARPAD '='

static const char e0[] =
	"AAAABBBBCCCCDDDDEEEEFFFFGGGGHHHHIIIIJJJJKKKKLLLLMMMMNNNNOOOOPPPP"
	"QQQQRRRRSSSSTTTTUUUUVVVVWWWWXXXXYYYYZZZZaaaabbbbccccddddeeeeffff"
	"gggghhhhiiiijjjjkkkkllllmmmmnnnnooooppppqqqqrrrrssssttttuuuuvvvv"
	"wwwwxxxxyyyyzzzz0000111122223333444455556666777788889999++++////";

static const char e1[] =
	"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"
	"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"
	"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"
	"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static const UINT d0[] =
{
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x000000f8, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x000000fc,
	0x000000d0, 0x000000d4, 0x000000d8, 0x000000dc, 0x000000e0, 0x000000e4,
	0x000000e8, 0x000000ec, 0x000000f0, 0x000000f4, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x00000000,
	0x00000004, 0x00000008, 0x0000000c, 0x00000010, 0x00000014, 0x00000018,
	0x0000001c, 0x00000020, 0x00000024, 0x00000028, 0x0000002c, 0x00000030,
	0x00000034, 0x00000038, 0x0000003c, 0x00000040, 0x00000044, 0x00000048,
	0x0000004c, 0x00000050, 0x00000054, 0x00000058, 0x0000005c, 0x00000060,
	0x00000064, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x00000068, 0x0000006c, 0x00000070, 0x00000074, 0x00000078,
	0x0000007c, 0x00000080, 0x00000084, 0x00000088, 0x0000008c, 0x00000090,
	0x00000094, 0x00000098, 0x0000009c, 0x000000a0, 0x000000a4, 0x000000a8,
	0x000000ac, 0x000000b0, 0x000000b4, 0x000000b8, 0x000000bc, 0x000000c0,
	0x000000c4, 0x000000c8, 0x000000cc, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff
};

static const UINT d1[256] =
{
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x0000e003, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x0000f003,
	0x00004003, 0x00005003, 0x00006003, 0x00007003, 0x00008003, 0x00009003,
	0x0000a003, 0x0000b003, 0x0000c003, 0x0000d003, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x00000000,
	0x00001000, 0x00002000, 0x00003000, 0x00004000, 0x00005000, 0x00006000,
	0x00007000, 0x00008000, 0x00009000, 0x0000a000, 0x0000b000, 0x0000c000,
	0x0000d000, 0x0000e000, 0x0000f000, 0x00000001, 0x00001001, 0x00002001,
	0x00003001, 0x00004001, 0x00005001, 0x00006001, 0x00007001, 0x00008001,
	0x00009001, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x0000a001, 0x0000b001, 0x0000c001, 0x0000d001, 0x0000e001,
	0x0000f001, 0x00000002, 0x00001002, 0x00002002, 0x00003002, 0x00004002,
	0x00005002, 0x00006002, 0x00007002, 0x00008002, 0x00009002, 0x0000a002,
	0x0000b002, 0x0000c002, 0x0000d002, 0x0000e002, 0x0000f002, 0x00000003,
	0x00001003, 0x00002003, 0x00003003, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff
};

static const UINT d2[256] =
{
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x00800f00, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x00c00f00,
	0x00000d00, 0x00400d00, 0x00800d00, 0x00c00d00, 0x00000e00, 0x00400e00,
	0x00800e00, 0x00c00e00, 0x00000f00, 0x00400f00, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x00000000,
	0x00400000, 0x00800000, 0x00c00000, 0x00000100, 0x00400100, 0x00800100,
	0x00c00100, 0x00000200, 0x00400200, 0x00800200, 0x00c00200, 0x00000300,
	0x00400300, 0x00800300, 0x00c00300, 0x00000400, 0x00400400, 0x00800400,
	0x00c00400, 0x00000500, 0x00400500, 0x00800500, 0x00c00500, 0x00000600,
	0x00400600, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x00800600, 0x00c00600, 0x00000700, 0x00400700, 0x00800700,
	0x00c00700, 0x00000800, 0x00400800, 0x00800800, 0x00c00800, 0x00000900,
	0x00400900, 0x00800900, 0x00c00900, 0x00000a00, 0x00400a00, 0x00800a00,
	0x00c00a00, 0x00000b00, 0x00400b00, 0x00800b00, 0x00c00b00, 0x00000c00,
	0x00400c00, 0x00800c00, 0x00c00c00, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff
};

static const UINT d3[256] =
{
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x003e0000, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x003f0000,
	0x00340000, 0x00350000, 0x00360000, 0x00370000, 0x00380000, 0x00390000,
	0x003a0000, 0x003b0000, 0x003c0000, 0x003d0000, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x00000000,
	0x00010000, 0x00020000, 0x00030000, 0x00040000, 0x00050000, 0x00060000,
	0x00070000, 0x00080000, 0x00090000, 0x000a0000, 0x000b0000, 0x000c0000,
	0x000d0000, 0x000e0000, 0x000f0000, 0x00100000, 0x00110000, 0x00120000,
	0x00130000, 0x00140000, 0x00150000, 0x00160000, 0x00170000, 0x00180000,
	0x00190000, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x001a0000, 0x001b0000, 0x001c0000, 0x001d0000, 0x001e0000,
	0x001f0000, 0x00200000, 0x00210000, 0x00220000, 0x00230000, 0x00240000,
	0x00250000, 0x00260000, 0x00270000, 0x00280000, 0x00290000, 0x002a0000,
	0x002b0000, 0x002c0000, 0x002d0000, 0x002e0000, 0x002f0000, 0x00300000,
	0x00310000, 0x00320000, 0x00330000, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff,
	0x01ffffff, 0x01ffffff, 0x01ffffff, 0x01ffffff
};

#define BADCHAR 0x01FFFFFF

#define DOPAD 1
#ifndef DOPAD
#undef CHARPAD
#define CHARPAD '\0'
#endif

int modp_b64_encode(char* dest, const char* str, int len)
{
	int i;
	const BYTE* s = (BYTE*) str;
	BYTE* p = (BYTE*) dest;

	/* unsigned here is important! */
	DWORD t1, t2, t3;

	for (i = 0; i < len - 2; i += 3)
	{
		t1 = s[i]; t2 = s[i + 1]; t3 = s[i + 2];
		*p++ = e0[t1];
		*p++ = e1[((t1 & 0x03) << 4) | ((t2 >> 4) & 0x0F)];
		*p++ = e1[((t2 & 0x0F) << 2) | ((t3 >> 6) & 0x03)];
		*p++ = e1[t3];
	}

	switch (len - i)
	{
	case 0:
		break;
	case 1:
		t1 = s[i];
		*p++ = e0[t1];
		*p++ = e1[(t1 & 0x03) << 4];
		*p++ = CHARPAD;
		*p++ = CHARPAD;
		break;
	default: // case 2
		t1 = s[i]; t2 = s[i+1];
		*p++ = e0[t1];
		*p++ = e1[((t1 & 0x03) << 4) | ((t2 >> 4) & 0x0F)];
		*p++ = e1[(t2 & 0x0F) << 2];
		*p++ = CHARPAD;
	}

	*p = '\0';
	return (int)(p - (BYTE*) dest);
}

int modp_b64_decode(char* dest, const char* src, int len)
{
	if (len == 0)
		return 0;

#ifdef DOPAD
	// if padding is used, then the message must be at least
	// 4 chars and be a multiple of 4
	if (len < 4 || len % 4 != 0)
		return -1; // error
	// there can be at most 2 pad chars at the end
	if (src[len - 1] == CHARPAD)
	{
		len--;
		if (src[len - 1] == CHARPAD)
			len--;
	}
#endif

	int i;
	int leftover = len % 4;
	int chunks = (leftover == 0) ? len / 4 - 1 : len / 4;

	BYTE* p = (BYTE*) dest;
	UINT x = 0;
	UINT* destInt = (UINT*) p;
	UINT* srcInt = (UINT*) src;
	UINT y = *srcInt++;
	for (i = 0; i < chunks; ++i)
	{
		x = d0[y & 0xff] |
			d1[(y >> 8) & 0xff] |
			d2[(y >> 16) & 0xff] |
			d3[(y >> 24) & 0xff];

		if (x >= BADCHAR)
			return -1;
		*destInt = x;
		p += 3;
		destInt = (UINT*) p;
		y = *srcInt++;
	}

	switch (leftover)
	{
	case 0:
		x = d0[y & 0xff] |
			d1[(y >> 8) & 0xff] |
			d2[(y >> 16) & 0xff] |
			d3[(y >> 24) & 0xff];

		if (x >= BADCHAR)
			return -1;
		*p++ = ((BYTE*) &x)[0];
		*p++ = ((BYTE*) &x)[1];
		*p = ((BYTE*) &x)[2];
		return (chunks + 1)*3;
		break;
#ifndef DOPAD
	case 1: // with padding this is an impossible case
		x = d0[y & 0xff];
		*p = *((BYTE*) &x); // i.e. first char/byte in int
		break;
#endif
	case 2: // case 2, 1 output byte
		x = d0[y & 0xff] | d1[(y >> 8) & 0xff];
		*p = *((BYTE*) &x); // i.e. first char
		break;
	default: // case 3, 2 output bytes
		x = d0[y & 0xff] |
			d1[(y >> 8) & 0xff] |
			d2[(y >> 16) & 0xff];  // 0x3c
		*p++ = ((BYTE*) &x)[0];
		*p = ((BYTE*) &x)[1];
		break;
	}

	if (x >= BADCHAR)
		return -1;

	return 3*chunks + (6*leftover)/8;
}

#define modp_b64_encode_len(A) (((A) + 2)/3*4 + 1)
#define modp_b64_decode_len(A) ((A)/4*3 + 2)

string& Base64Encode(string& s)
{
	string x(modp_b64_encode_len(s.size()), '\0');
	int d = modp_b64_encode(const_cast<char*>(x.data()), s.data(), (int)s.size());
	x.erase(d, std::string::npos);
	s.swap(x);
	return s;
}

string& Base64Decode(string& s)
{
	string x(modp_b64_decode_len(s.size()), '\0');
	int d = modp_b64_decode(const_cast<char*>(x.data()), s.data(), (int)s.size());
	if (d < 0)
		x.erase();
	else
		x.erase(d, string::npos);
	s.swap(x);
	return s;
}

static bool SkipDialogSzOrOrd(const BYTE*& p, const BYTE* pEnd)
{
	if (p + 2 > pEnd)
		return false;
	WORD first = *reinterpret_cast<const WORD*>(p);
	if (first == 0x0000)
	{
		p += 2;
		return true;
	}
	if (first == 0xFFFF)
	{
		if (p + 4 > pEnd)
			return false;
		p += 4;
		return true;
	}
	while (p + 2 <= pEnd)
	{
		WORD ch = *reinterpret_cast<const WORD*>(p);
		p += 2;
		if (ch == 0)
			return true;
	}
	return false;
}

static bool SkipDialogWString(const BYTE*& p, const BYTE* pEnd)
{
	while (p + 2 <= pEnd)
	{
		WORD ch = *reinterpret_cast<const WORD*>(p);
		p += 2;
		if (ch == 0)
			return true;
	}
	return false;
}

static bool CollectDialogControlIDs(HINSTANCE hInst, UINT nDialogID, set<UINT>& ids)
{
	HRSRC hRes = ::FindResource(hInst, MAKEINTRESOURCE(nDialogID), RT_DIALOG);
	if (hRes == NULL)
		return false;

	DWORD cbSize = ::SizeofResource(hInst, hRes);
	HGLOBAL hData = ::LoadResource(hInst, hRes);
	if (hData == NULL || cbSize < 18)
		return false;

	const BYTE* pBase = reinterpret_cast<const BYTE*>(::LockResource(hData));
	if (pBase == NULL)
		return false;
	const BYTE* pEnd = pBase + cbSize;
	const BYTE* p = pBase;

	WORD w0 = *reinterpret_cast<const WORD*>(p);
	WORD w1 = *reinterpret_cast<const WORD*>(p + 2);
	bool bExtended = (w0 == 1 && w1 == 0xFFFF);

	DWORD style = 0;
	WORD cItems = 0;
	if (bExtended)
	{
		if (p + 26 > pEnd)
			return false;
		style = *reinterpret_cast<const DWORD*>(p + 12);
		cItems = *reinterpret_cast<const WORD*>(p + 16);
		p += 26;
	}
	else
	{
		style = *reinterpret_cast<const DWORD*>(p);
		cItems = *reinterpret_cast<const WORD*>(p + 8);
		p += 18;
	}

	if (!SkipDialogSzOrOrd(p, pEnd) || !SkipDialogSzOrOrd(p, pEnd) || !SkipDialogWString(p, pEnd))
		return false;

	if (bExtended)
	{
		if (style & (DS_SETFONT | DS_SHELLFONT))
		{
			if (p + 6 > pEnd)
				return false;
			p += 6;
			if (!SkipDialogWString(p, pEnd))
				return false;
		}
	}
	else
	{
		if (style & DS_SETFONT)
		{
			if (p + 2 > pEnd)
				return false;
			p += 2;
			if (!SkipDialogWString(p, pEnd))
				return false;
		}
	}

	for (WORD i = 0; i < cItems; ++i)
	{
		size_t off = static_cast<size_t>(p - pBase);
		off = (off + 3) & ~size_t(3);
		p = pBase + off;

		UINT nID = 0;
		if (bExtended)
		{
			if (p + 24 > pEnd)
				return false;
			nID = *reinterpret_cast<const DWORD*>(p + 20);
			p += 24;
		}
		else
		{
			if (p + 18 > pEnd)
				return false;
			nID = *reinterpret_cast<const WORD*>(p + 16);
			p += 18;
		}

		if (nID != 0 && nID != 0xFFFF && nID != 0xFFFFFFFF)
			ids.insert(nID);

		if (!SkipDialogSzOrOrd(p, pEnd) || !SkipDialogSzOrOrd(p, pEnd))
			return false;

		if (p + 2 > pEnd)
			return false;
		WORD cbExtra = *reinterpret_cast<const WORD*>(p);
		p += 2;
		if (p + cbExtra > pEnd)
			return false;
		p += cbExtra;
	}

	return true;
}

bool HasAllDialogControls(HINSTANCE hBase, HINSTANCE hLibrary)
{
	const UINT nMaxID = 1000;
	for (UINT nID = 1; nID <= nMaxID; ++nID)
	{
		if (::FindResource(hBase, MAKEINTRESOURCE(nID), RT_DIALOG) == NULL)
			continue;

		set<UINT> baseIDs, libIDs;
		if (!CollectDialogControlIDs(hBase, nID, baseIDs))
			continue;
		if (!CollectDialogControlIDs(hLibrary, nID, libIDs))
			return false;

		for (set<UINT>::const_iterator it = baseIDs.begin(); it != baseIDs.end(); ++it)
		{
			if (libIDs.find(*it) == libIDs.end())
				return false;
		}
	}
	return true;
}
