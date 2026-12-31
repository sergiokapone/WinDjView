//	WinDjView
//	New versions of the program: search, download and installation.
//
//	This program is free software; you can redistribute it and/or modify
//	it under the terms of the GNU General Public License as published by
//	the Free Software Foundation; either version 2 of the License, or
//	(at your option) any later version.


#include "stdafx.h"
#include "Global.h"
#include "Update.h"
#include <wincrypt.h>

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

#ifndef CALG_SHA_256
#define CALG_SHA_256 0x0000800c
#endif

static const TCHAR* s_pszReleasesURL = _T("https://github.com/sergiokapone/WinDjView/releases/");
static const int s_nServerLength = 19;  // https://github.com/
static const TCHAR* s_pszTagFolder = _T("/releases/tag/");
static const size_t s_nMaxArchive = 100*1024*1024;


// ReleaseInfo

static bool IsSafeName(const CString& strName)
{
	for (int i = 0; i < strName.GetLength(); ++i)
	{
		TCHAR c = strName[i];
		if (!(c >= 'a' && c <= 'z' || c >= 'A' && c <= 'Z' || c >= '0' && c <= '9' || c == '.' || c == '-' || c == '_'))
			return false;
	}
	return !strName.IsEmpty() && strName.GetLength() < 100 && strName.Find(_T("..")) == -1;
}

static bool IsHash(const CString& strHash)
{
	return strHash.GetLength() == 64 && strHash.SpanIncluding(_T("0123456789abcdef")) == strHash;
}

CString ReleaseInfo::GetVersion() const
{
	int nPos = strTag.FindOneOf(_T("0123456789"));
	return nPos != -1 ? strTag.Mid(nPos) : CString();
}

CString ReleaseInfo::Save() const
{
	return IsEmpty() ? CString() : strTag + _T("|") + strFile + _T("|") + strHash;
}

void ReleaseInfo::Load(const CString& strText)
{
	*this = ReleaseInfo();

	ReleaseInfo release;
	if (AfxExtractSubString(release.strTag, strText, 0, '|')
			&& AfxExtractSubString(release.strFile, strText, 1, '|')
			&& AfxExtractSubString(release.strHash, strText, 2, '|')
			&& IsSafeName(release.strTag) && IsSafeName(release.strFile) && IsHash(release.strHash)
			&& !release.GetVersion().IsEmpty())
		*this = release;
}

bool GetReleaseTag(const CString& strURL, CString& strTag)
{
	int nPos = strURL.Find(s_pszTagFolder);
	if (nPos == -1)
		return false;

	CString strName = strURL.Mid(nPos + static_cast<int>(_tcslen(s_pszTagFolder)));
	if (!IsSafeName(strName) || strName.FindOneOf(_T("0123456789")) == -1)
		return false;

	strTag = strName;
	return true;
}

bool FindReleaseArchive(const string& strSums, bool b64Bit, ReleaseInfo& release)
{
	// Lines look like "<hash>  <file>" or "<hash> *<file>"
	const CString strEnd = b64Bit ? _T("-x64.zip") : _T("-x86.zip");
	stringstream lines(strSums);
	string line;
	while (getline(lines, line))
	{
		CString strLine(line.c_str());
		strLine.Trim();
		CString strHash = strLine.Left(64).MakeLower();
		CString strFile = strLine.Mid(strHash.GetLength());
		strFile.TrimLeft(_T(" \t*"));
		if (IsHash(strHash) && IsSafeName(strFile) && strFile.Right(strEnd.GetLength()).CompareNoCase(strEnd) == 0)
		{
			release.strFile = strFile;
			release.strHash = strHash;
			return true;
		}
	}
	return false;
}

CString GetSHA256(const string& strData)
{
	CString strResult;
	HCRYPTPROV hProvider = NULL;
	HCRYPTHASH hHash = NULL;
	if (strData.size() <= MAXDWORD
			&& ::CryptAcquireContext(&hProvider, NULL, NULL, PROV_RSA_AES, CRYPT_VERIFYCONTEXT | CRYPT_SILENT)
			&& ::CryptCreateHash(hProvider, CALG_SHA_256, 0, 0, &hHash)
			&& ::CryptHashData(hHash, reinterpret_cast<const BYTE*>(strData.data()), static_cast<DWORD>(strData.size()), 0))
	{
		BYTE hash[32];
		DWORD nLength = sizeof(hash);
		if (::CryptGetHashParam(hHash, HP_HASHVAL, hash, &nLength, 0) && nLength == sizeof(hash))
		{
			for (int i = 0; i < 32; ++i)
				strResult += FormatString(_T("%02x"), hash[i]);
		}
	}

	if (hHash != NULL)
		::CryptDestroyHash(hHash);
	if (hProvider != NULL)
		::CryptReleaseContext(hProvider, 0);
	return strResult;
}


// Zip archives

namespace
{
	// Decompression of data in the "deflate" format, RFC 1951
	class Inflater
	{
	public:
		Inflater(const BYTE* pData, size_t nLength, string& result, size_t nMaxLength)
			: m_pData(pData), m_pEnd(pData + nLength), m_nBits(0), m_nBitCount(0), m_result(result), m_nMaxLength(nMaxLength) {}

		bool Run()
		{
			bool bLast = false;
			while (!bLast)
			{
				unsigned int nLast, nType;
				if (!GetBits(1, nLast) || !GetBits(2, nType))
					return false;
				bLast = nLast != 0;
				if (!(nType == 0 ? CopyBlock() : nType == 1 ? FixedBlock() : nType == 2 && DynamicBlock()))
					return false;
			}
			return true;
		}

	private:
		struct Codes
		{
			WORD count[16];  // Number of codes with each length
			WORD symbols[288];

			bool Init(const BYTE* pLengths, int nCount)
			{
				ZeroMemory(count, sizeof(count));
				for (int i = 0; i < nCount; ++i)
					++count[pLengths[i]];

				int nLeft = 1;
				WORD offsets[16] = { 0 };
				for (int i = 1; i < 16; ++i)
				{
					nLeft = 2*nLeft - count[i];
					if (nLeft < 0)
						return false;  // Too many codes
					if (i < 15)
						offsets[i + 1] = offsets[i] + count[i];
				}

				for (int i = 0; i < nCount; ++i)
					if (pLengths[i] != 0)
						symbols[offsets[pLengths[i]]++] = static_cast<WORD>(i);
				count[0] = 0;
				return true;
			}
		};

		bool GetBits(int nCount, unsigned int& nResult)
		{
			while (m_nBitCount < nCount)
			{
				if (m_pData == m_pEnd)
					return false;
				m_nBits |= static_cast<unsigned int>(*m_pData++) << m_nBitCount;
				m_nBitCount += 8;
			}
			nResult = m_nBits & ((1u << nCount) - 1);
			m_nBits >>= nCount;
			m_nBitCount -= nCount;
			return true;
		}

		bool GetSymbol(const Codes& codes, int& nSymbol)
		{
			int nCode = 0, nFirst = 0, nIndex = 0;
			for (int i = 1; i < 16; ++i)
			{
				unsigned int nBit;
				if (!GetBits(1, nBit))
					return false;
				nCode |= nBit;
				int nCount = codes.count[i];
				if (nCode - nFirst < nCount)
				{
					nSymbol = codes.symbols[nIndex + (nCode - nFirst)];
					return true;
				}
				nIndex += nCount;
				nFirst = (nFirst + nCount) << 1;
				nCode <<= 1;
			}
			return false;
		}

		bool CopyBlock()
		{
			// Starts at a whole byte
			m_nBits = 0;
			m_nBitCount = 0;
			if (m_pEnd - m_pData < 4)
				return false;
			size_t nLength = m_pData[0] | m_pData[1] << 8;
			size_t nCheck = m_pData[2] | m_pData[3] << 8;
			m_pData += 4;
			if (nLength != (nCheck ^ 0xFFFF) || static_cast<size_t>(m_pEnd - m_pData) < nLength
					|| m_result.size() + nLength > m_nMaxLength)
				return false;
			m_result.append(reinterpret_cast<const char*>(m_pData), nLength);
			m_pData += nLength;
			return true;
		}

		bool FixedBlock()
		{
			BYTE lengths[288 + 30];
			for (int i = 0; i < 288; ++i)
				lengths[i] = (i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8);
			for (int i = 288; i < 288 + 30; ++i)
				lengths[i] = 5;
			Codes literals, distances;
			return literals.Init(lengths, 288) && distances.Init(lengths + 288, 30) && ReadBlock(literals, distances);
		}

		bool DynamicBlock()
		{
			static const BYTE order[19] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };
			unsigned int nLiterals, nDistances, nLengths;
			if (!GetBits(5, nLiterals) || !GetBits(5, nDistances) || !GetBits(4, nLengths))
				return false;
			nLiterals += 257;
			nDistances += 1;
			nLengths += 4;
			if (nLiterals > 286 || nDistances > 30)
				return false;

			BYTE lengths[286 + 30] = { 0 };
			for (unsigned int i = 0; i < nLengths; ++i)
			{
				unsigned int n;
				if (!GetBits(3, n))
					return false;
				lengths[order[i]] = static_cast<BYTE>(n);
			}
			Codes codes;
			if (!codes.Init(lengths, 19))
				return false;

			ZeroMemory(lengths, sizeof(lengths));
			for (unsigned int i = 0; i < nLiterals + nDistances; )
			{
				int nSymbol;
				if (!GetSymbol(codes, nSymbol))
					return false;
				if (nSymbol < 16)
				{
					lengths[i++] = static_cast<BYTE>(nSymbol);
					continue;
				}

				if (nSymbol == 16 && i == 0)
					return false;
				BYTE nValue = nSymbol == 16 ? lengths[i - 1] : 0;
				unsigned int nRepeat;
				if (!GetBits(nSymbol == 16 ? 2 : nSymbol == 17 ? 3 : 7, nRepeat))
					return false;
				nRepeat += (nSymbol == 18 ? 11 : 3);
				if (i + nRepeat > nLiterals + nDistances)
					return false;
				for (; nRepeat > 0; --nRepeat)
					lengths[i++] = nValue;
			}

			Codes literals, distances;
			return literals.Init(lengths, nLiterals) && distances.Init(lengths + nLiterals, nDistances)
					&& ReadBlock(literals, distances);
		}

		bool ReadBlock(const Codes& literals, const Codes& distances)
		{
			static const WORD lengthBase[29] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
					35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
			static const BYTE lengthBits[29] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
					3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
			static const WORD distanceBase[30] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193,
					257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577 };
			static const BYTE distanceBits[30] = { 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
					7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13 };

			while (true)
			{
				int nSymbol;
				if (!GetSymbol(literals, nSymbol))
					return false;
				if (nSymbol == 256)
					return true;
				if (nSymbol < 256)
				{
					if (m_result.size() >= m_nMaxLength)
						return false;
					m_result += static_cast<char>(nSymbol);
					continue;
				}

				unsigned int nLength, nDistance;
				int nCode;
				nSymbol -= 257;
				if (nSymbol >= 29 || !GetBits(lengthBits[nSymbol], nLength)
						|| !GetSymbol(distances, nCode) || nCode >= 30 || !GetBits(distanceBits[nCode], nDistance))
					return false;
				nLength += lengthBase[nSymbol];
				nDistance += distanceBase[nCode];
				if (nDistance > m_result.size() || m_result.size() + nLength > m_nMaxLength)
					return false;
				for (; nLength > 0; --nLength)
					m_result += m_result[m_result.size() - nDistance];
			}
		}

		const BYTE* m_pData;
		const BYTE* m_pEnd;
		unsigned int m_nBits;
		int m_nBitCount;
		string& m_result;
		size_t m_nMaxLength;
	};

	inline DWORD GetNumber(const string& strData, size_t nPos, int nBytes)
	{
		DWORD nResult = 0;
		for (int i = 0; i < nBytes; ++i)
			nResult |= static_cast<DWORD>(static_cast<BYTE>(strData[nPos + i])) << 8*i;
		return nResult;
	}
}

static DWORD GetCRC32(const string& strData)
{
	DWORD table[256];
	for (DWORD i = 0; i < 256; ++i)
	{
		DWORD c = i;
		for (int k = 0; k < 8; ++k)
			c = (c & 1) != 0 ? 0xEDB88320 ^ (c >> 1) : c >> 1;
		table[i] = c;
	}

	DWORD nResult = 0xFFFFFFFF;
	for (size_t i = 0; i < strData.size(); ++i)
		nResult = table[(nResult ^ static_cast<BYTE>(strData[i])) & 0xFF] ^ (nResult >> 8);
	return ~nResult;
}

bool ReadZipFile(const string& strZip, const char* pszName, string& strData)
{
	strData.clear();

	// The list of files is at the end, with its own header after it
	const size_t nEndSize = 22, nItemSize = 46, nLocalSize = 30;
	size_t nEnd = strZip.rfind("PK\x05\x06");
	if (nEnd == string::npos || nEnd + nEndSize > strZip.size())
		return false;

	size_t nPos = GetNumber(strZip, nEnd + 16, 4);
	for (DWORD nCount = GetNumber(strZip, nEnd + 10, 2); nCount > 0; --nCount)
	{
		if (nPos > nEnd || nEnd - nPos < nItemSize || strZip.compare(nPos, 4, "PK\x01\x02") != 0)
			return false;
		size_t nName = GetNumber(strZip, nPos + 28, 2);
		if (nEnd - nPos - nItemSize < nName)
			return false;
		string strName = strZip.substr(nPos + nItemSize, nName);
		size_t nSlash = strName.find_last_of("/\\");
		if (nSlash != string::npos)
			strName = strName.substr(nSlash + 1);

		if (_stricmp(strName.c_str(), pszName) != 0)
		{
			nPos += nItemSize + nName + GetNumber(strZip, nPos + 30, 2) + GetNumber(strZip, nPos + 32, 2);
			continue;
		}

		DWORD nFlags = GetNumber(strZip, nPos + 8, 2), nMethod = GetNumber(strZip, nPos + 10, 2);
		DWORD nCRC = GetNumber(strZip, nPos + 16, 4);
		size_t nPacked = GetNumber(strZip, nPos + 20, 4), nSize = GetNumber(strZip, nPos + 24, 4);
		size_t nLocal = GetNumber(strZip, nPos + 42, 4);
		if ((nFlags & 1) != 0 || nSize > s_nMaxArchive || nLocal > strZip.size() || strZip.size() - nLocal < nLocalSize
				|| strZip.compare(nLocal, 4, "PK\x03\x04") != 0)
			return false;
		size_t nStart = nLocal + nLocalSize + GetNumber(strZip, nLocal + 26, 2) + GetNumber(strZip, nLocal + 28, 2);
		if (nStart > strZip.size() || strZip.size() - nStart < nPacked)
			return false;

		bool bResult = false;
		if (nMethod == 0)
		{
			strData = strZip.substr(nStart, nPacked);
			bResult = true;
		}
		else if (nMethod == 8)
		{
			strData.reserve(nSize);
			bResult = Inflater(reinterpret_cast<const BYTE*>(strZip.data()) + nStart, nPacked, strData, nSize).Run();
		}
		if (bResult && strData.size() == nSize && GetCRC32(strData) == nCRC)
			return true;
		strData.clear();
		return false;
	}
	return false;
}


// Files of the program

bool GetProgramVersion(const CString& strPathName, CString& strVersion, bool& b64Bit)
{
	CFile file;
	if (!file.Open(strPathName, CFile::modeRead | CFile::shareDenyNone))
		return false;
	IMAGE_DOS_HEADER dos;
	struct { DWORD nSignature; IMAGE_FILE_HEADER file; } headers;
	try
	{
		if (file.Read(&dos, sizeof(dos)) != sizeof(dos) || dos.e_magic != IMAGE_DOS_SIGNATURE || dos.e_lfanew < 0)
			return false;
		file.Seek(dos.e_lfanew, CFile::begin);
		if (file.Read(&headers, sizeof(headers)) != sizeof(headers) || headers.nSignature != IMAGE_NT_SIGNATURE)
			return false;
	}
	catch (CFileException* e)
	{
		e->Delete();
		return false;
	}
	file.Close();
	b64Bit = headers.file.Machine == IMAGE_FILE_MACHINE_AMD64;
	if (!b64Bit && headers.file.Machine != IMAGE_FILE_MACHINE_I386)
		return false;

	DWORD nHandle;
	DWORD nSize = ::GetFileVersionInfoSize(strPathName, &nHandle);
	if (nSize == 0)
		return false;
	vector<BYTE> data(nSize);
	VS_FIXEDFILEINFO* pInfo = NULL;
	UINT nLength = 0;
	if (!::GetFileVersionInfo(strPathName, 0, nSize, &data[0])
			|| !::VerQueryValue(&data[0], _T("\\"), reinterpret_cast<void**>(&pInfo), &nLength)
			|| pInfo == NULL || nLength < sizeof(VS_FIXEDFILEINFO))
		return false;

	strVersion.Format(_T("%d.%d.%d.%d"), HIWORD(pInfo->dwFileVersionMS), LOWORD(pInfo->dwFileVersionMS),
			HIWORD(pInfo->dwFileVersionLS), LOWORD(pInfo->dwFileVersionLS));
	return true;
}

int GetSelfTestCode(const CString& strVersion)
{
	// Not 0, 1 or the code of a crash
	vector<int> parts;
	ParseVersion(strVersion, parts);
	parts.resize(4);
	int nCode = 0x57;
	for (int i = 0; i < 3; ++i)
		nCode = nCode << 7 | (parts[i] & 0x7F);
	return nCode;
}

CString GetNewProgramPath(const CString& strProgram)
{
	return strProgram + _T(".new");
}

static CString GetOldProgramPath(const CString& strProgram)
{
	return strProgram + _T(".old");
}

static bool ReadWholeFile(const CString& strPathName, size_t nMaxLength, string& strData)
{
	strData.clear();
	CFile file;
	if (!file.Open(strPathName, CFile::modeRead | CFile::shareDenyWrite))
		return false;
	try
	{
		ULONGLONG nLength = file.GetLength();
		if (nLength == 0 || nLength > nMaxLength)
			return false;
		strData.resize(static_cast<size_t>(nLength));
		return file.Read(&strData[0], static_cast<UINT>(nLength)) == nLength;
	}
	catch (CFileException* e)
	{
		e->Delete();
		return false;
	}
}

bool InstallProgram(const CString& strProgram, const CString& strHash)
{
	CString strNew = GetNewProgramPath(strProgram), strOld = GetOldProgramPath(strProgram);
	string strData;
	if (strHash.IsEmpty() || !ReadWholeFile(strNew, s_nMaxArchive, strData) || GetSHA256(strData) != strHash)
		return false;

	// Another copy of the program could install it already
	CString strVersion, strNewVersion;
	bool b64Bit;
	if (GetProgramVersion(strProgram, strVersion, b64Bit) && GetProgramVersion(strNew, strNewVersion, b64Bit)
			&& CompareVersions(strNewVersion, strVersion) <= 0)
	{
		::DeleteFile(strNew);
		return true;
	}

	if (!::MoveFileEx(strProgram, strOld, MOVEFILE_REPLACE_EXISTING))
		return false;
	if (::MoveFileEx(strNew, strProgram, MOVEFILE_WRITE_THROUGH))
		return true;

	::MoveFileEx(strOld, strProgram, 0);
	return false;
}

void DeleteOldProgram(const CString& strProgram)
{
	// Does nothing while the old program is running
	CString strOld = GetOldProgramPath(strProgram);
	if (PathFileExists(strOld) && PathFileExists(strProgram))
		::DeleteFile(strOld);

	// Left by a download which was not finished. Another copy of the program may be
	// downloading it now.
	WIN32_FILE_ATTRIBUTE_DATA data;
	CString strNew = GetNewProgramPath(strProgram);
	if (::GetFileAttributesEx(strNew, GetFileExInfoStandard, &data))
	{
		FILETIME now;
		::GetSystemTimeAsFileTime(&now);
		ULONGLONG nNow = static_cast<ULONGLONG>(now.dwHighDateTime) << 32 | now.dwLowDateTime;
		ULONGLONG nWritten = static_cast<ULONGLONG>(data.ftLastWriteTime.dwHighDateTime) << 32 | data.ftLastWriteTime.dwLowDateTime;
		if (nNow > nWritten && nNow - nWritten > 24ull*60*60*10000000)
			::DeleteFile(strNew);
	}
}


bool IsUpdateCheckDue(__int64 nLastTime, __int64 nNow)
{
	// The clock could be wrong earlier
	const __int64 nDay = 24*60*60;
	return nNow - nLastTime >= nDay || nLastTime > nNow;
}


// UpdateJob

UpdateJob::UpdateJob(const CString& strCurrent)
	: m_strCurrent(strCurrent), m_bDownload(false), m_result(Running), m_hThread(NULL), m_hSession(NULL)
{
	m_hCancel = ::CreateEvent(NULL, true, false, NULL);
}

UpdateJob::UpdateJob(const CString& strCurrent, const ReleaseInfo& release, const CString& strProgram)
	: m_strCurrent(strCurrent), m_strProgram(strProgram), m_release(release), m_bDownload(true), m_result(Running),
	  m_hThread(NULL), m_hSession(NULL)
{
	m_hCancel = ::CreateEvent(NULL, true, false, NULL);
}

UpdateJob::~UpdateJob()
{
	if (m_hSession != NULL)
		::InternetCloseHandle(m_hSession);
	if (m_hThread != NULL)
		::CloseHandle(m_hThread);
	if (m_hCancel != NULL)
		::CloseHandle(m_hCancel);
}

bool UpdateJob::Start()
{
	// The thread has its own reference, so it is safe to forget this object at exit
	AddRef();
	m_hThread = reinterpret_cast<HANDLE>(_beginthreadex(NULL, 0, ThreadProc, this, 0, NULL));
	if (m_hThread != NULL)
		return true;

	m_result = NoConnection;
	Release();
	return false;
}

void UpdateJob::Cancel()
{
	::SetEvent(m_hCancel);

	// Calls which wait for the server return at once
	m_lock.Lock();
	HINTERNET hSession = m_hSession;
	m_hSession = NULL;
	m_lock.Unlock();
	if (hSession != NULL)
		::InternetCloseHandle(hSession);
}

bool UpdateJob::Wait(DWORD nTimeout)
{
	return m_hThread == NULL || ::WaitForSingleObject(m_hThread, nTimeout) == WAIT_OBJECT_0;
}

unsigned int __stdcall UpdateJob::ThreadProc(void* pvData)
{
	UpdateJob* pJob = static_cast<UpdateJob*>(pvData);
	Result result = pJob->m_bDownload ? pJob->Download() : pJob->Check();
	pJob->m_result = pJob->IsCancelled() ? Cancelled : result;
	pJob->Release();
	return 0;
}

HINTERNET UpdateJob::GetSession()
{
	CSingleLock lock(&m_lock, true);
	if (m_hSession == NULL && !IsCancelled())
	{
		m_hSession = ::InternetOpen(_T("WinDjView"), INTERNET_OPEN_TYPE_PRECONFIG, NULL, NULL, 0);
		DWORD nTimeout = 20000;
		::InternetSetOption(m_hSession, INTERNET_OPTION_CONNECT_TIMEOUT, &nTimeout, sizeof(nTimeout));
		::InternetSetOption(m_hSession, INTERNET_OPTION_RECEIVE_TIMEOUT, &nTimeout, sizeof(nTimeout));
		::InternetSetOption(m_hSession, INTERNET_OPTION_SEND_TIMEOUT, &nTimeout, sizeof(nTimeout));
	}
	return m_hSession;
}

static const DWORD s_nRequestFlags = INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_CACHE_WRITE | INTERNET_FLAG_NO_COOKIES
		| INTERNET_FLAG_NO_UI | INTERNET_FLAG_NO_AUTH;

bool UpdateJob::GetLatestURL(CString& strURL)
{
	// "latest" leads to the page of the release, which itself is not needed. This way there
	// is no limit on the number of requests, unlike api.github.com.
	// If the repository was moved, there is one more redirect before that.
	strURL = CString(s_pszReleasesURL) + _T("latest");
	CString strTag;
	for (int i = 0; i < 5; ++i)
	{
		HINTERNET hSession = GetSession();
		if (hSession == NULL)
			return false;
		HINTERNET hRequest = ::InternetOpenUrl(hSession, strURL, NULL, 0,
				s_nRequestFlags | INTERNET_FLAG_NO_AUTO_REDIRECT, 0);
		if (hRequest == NULL)
			return false;

		TCHAR szLocation[2048];
		DWORD nLength = sizeof(szLocation), nIndex = 0;
		bool bResult = ::HttpQueryInfo(hRequest, HTTP_QUERY_LOCATION, szLocation, &nLength, &nIndex) != 0;
		::InternetCloseHandle(hRequest);
		if (!bResult)
			return false;

		strURL = szLocation;
		if (GetReleaseTag(strURL, strTag))
			return true;
		if (strURL.Left(s_nServerLength) != CString(s_pszReleasesURL).Left(s_nServerLength))
			return false;
	}
	return false;
}

bool UpdateJob::GetFile(const CString& strURL, size_t nMaxLength, string& strData)
{
	strData.clear();
	HINTERNET hSession = GetSession();
	if (hSession == NULL)
		return false;
	HINTERNET hRequest = ::InternetOpenUrl(hSession, strURL, NULL, 0, s_nRequestFlags, 0);
	if (hRequest == NULL)
		return false;

	DWORD nStatus = 0, nLength = sizeof(nStatus), nIndex = 0;
	bool bResult = ::HttpQueryInfo(hRequest, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, &nStatus, &nLength, &nIndex)
			&& nStatus == HTTP_STATUS_OK;
	vector<char> buffer(0x10000);
	while (bResult)
	{
		DWORD nRead = 0;
		bResult = !IsCancelled() && ::InternetReadFile(hRequest, &buffer[0], static_cast<DWORD>(buffer.size()), &nRead)
				&& strData.size() + nRead <= nMaxLength;
		if (!bResult || nRead == 0)
			break;
		strData.append(&buffer[0], nRead);
	}
	::InternetCloseHandle(hRequest);
	return bResult;
}

UpdateJob::Result UpdateJob::Check()
{
	CString strURL;
	ReleaseInfo release;
	if (!GetLatestURL(strURL) || !GetReleaseTag(strURL, release.strTag))
		return NoConnection;
	if (CompareVersions(release.GetVersion(), m_strCurrent) <= 0)
		return Success;

	string strSums;
	if (!GetFile(s_pszReleasesURL + (_T("download/") + release.strTag) + _T("/SHA256SUMS.txt"), 0x10000, strSums))
		return NoConnection;
	if (!FindReleaseArchive(strSums, s_b64Bit, release))
		return BadFile;
	m_release = release;
	return Success;
}

UpdateJob::Result UpdateJob::Download()
{
	// Find out about a closed folder before the download
	CString strNew = GetNewProgramPath(m_strProgram);
	if (!WriteFileSafely(strNew, "", 0))
		return NoAccess;
	::DeleteFile(strNew);

	string strZip, strProgram;
	if (!GetFile(s_pszReleasesURL + (_T("download/") + m_release.strTag) + _T("/") + m_release.strFile, s_nMaxArchive, strZip))
		return NoConnection;
	if (GetSHA256(strZip) != m_release.strHash || !ReadZipFile(strZip, "WinDjView.exe", strProgram))
		return BadFile;
	if (IsCancelled())
		return Cancelled;

	if (!WriteFileSafely(strNew, strProgram.data(), strProgram.size()))
		return NoAccess;
	if (!TestProgram(strNew))
	{
		::DeleteFile(strNew);
		return BadFile;
	}
	m_strProgramHash = GetSHA256(strProgram);
	return Success;
}

bool UpdateJob::TestProgram(const CString& strPathName)
{
	// A program which is not newer would be downloaded again and again
	CString strVersion;
	bool b64Bit;
	if (!GetProgramVersion(strPathName, strVersion, b64Bit) || b64Bit != s_b64Bit
			|| CompareVersions(strVersion, m_release.GetVersion()) != 0
			|| CompareVersions(strVersion, m_strCurrent) <= 0)
		return false;

	// It must start on this computer
	CString strCommand = _T("\"") + strPathName + _T("\" /SelfTest");
	STARTUPINFO si = { sizeof(si) };
	PROCESS_INFORMATION pi;
	if (!::CreateProcess(strPathName, strCommand.GetBuffer(), NULL, NULL, false, CREATE_NO_WINDOW, NULL, NULL, &si, &pi))
		return false;

	HANDLE handles[] = { pi.hProcess, m_hCancel };
	DWORD nExitCode = 0;
	bool bResult = ::WaitForMultipleObjects(2, handles, false, 30000) == WAIT_OBJECT_0
			&& ::GetExitCodeProcess(pi.hProcess, &nExitCode)
			&& nExitCode == static_cast<DWORD>(GetSelfTestCode(strVersion));
	if (!bResult && ::WaitForSingleObject(pi.hProcess, 0) != WAIT_OBJECT_0)
	{
		::TerminateProcess(pi.hProcess, 1);
		::WaitForSingleObject(pi.hProcess, 5000);
	}
	::CloseHandle(pi.hThread);
	::CloseHandle(pi.hProcess);
	return bResult;
}
