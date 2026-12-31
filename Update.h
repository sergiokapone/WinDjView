//	WinDjView
//	New versions of the program: search, download and installation.
//
//	This program is free software; you can redistribute it and/or modify
//	it under the terms of the GNU General Public License as published by
//	the Free Software Foundation; either version 2 of the License, or
//	(at your option) any later version.


#pragma once

// A release on GitHub. It must have archives WinDjView-Extended-<version>-x64.zip
// and -x86.zip with WinDjView.exe, and the list of their checksums SHA256SUMS.txt.
struct ReleaseInfo
{
	CString strTag;   // v4.3
	CString strFile;  // Archive for this processor
	CString strHash;  // SHA-256 of the archive

	bool IsEmpty() const { return strTag.IsEmpty(); }
	CString GetVersion() const;

	// One line for the settings
	CString Save() const;
	void Load(const CString& strText);
};

#ifdef _WIN64
const bool s_b64Bit = true;
#else
const bool s_b64Bit = false;
#endif

// Takes the tag from an address like https://github.com/.../releases/tag/v4.3
bool GetReleaseTag(const CString& strURL, CString& strTag);

// Finds the archive in the text of SHA256SUMS.txt
bool FindReleaseArchive(const string& strSums, bool b64Bit, ReleaseInfo& release);

// SHA-256 as 64 small hexadecimal digits, or an empty string
CString GetSHA256(const string& strData);

// Unpacks a file, with any folder, from a zip archive and checks its CRC
bool ReadZipFile(const string& strZip, const char* pszName, string& strData);

bool GetProgramVersion(const CString& strPathName, CString& strVersion, bool& b64Bit);

// Exit code of a program started as "WinDjView.exe /SelfTest"
int GetSelfTestCode(const CString& strVersion);

// The running program can be renamed but not overwritten. New program is prepared
// in a file near it, and the old one is deleted at the next start.
CString GetNewProgramPath(const CString& strProgram);
bool InstallProgram(const CString& strProgram, const CString& strHash);
void DeleteOldProgram(const CString& strProgram);

// New versions are looked for once a day, times are in seconds
bool IsUpdateCheckDue(__int64 nLastTime, __int64 nNow);

// Search for a new version, or its download, in a separate thread
class UpdateJob : public RefCount
{
public:
	enum Result
	{
		Running,
		Success,  // release is empty if there is nothing new
		NoConnection,
		BadFile,
		NoAccess,  // Cannot write into the folder of the program
		Cancelled
	};

	// Looks for a release newer than the given version
	explicit UpdateJob(const CString& strCurrent);
	// Downloads this release to the file near the program and tests it
	UpdateJob(const CString& strCurrent, const ReleaseInfo& release, const CString& strProgram);

	bool Start();
	void Cancel();
	bool Wait(DWORD nTimeout);  // Returns true if the thread has finished

	// The following is valid when the thread has finished
	Result GetResult() const { return m_result; }
	const ReleaseInfo& GetRelease() const { return m_release; }
	const CString& GetProgramHash() const { return m_strProgramHash; }

protected:
	virtual ~UpdateJob();

private:
	CString m_strCurrent, m_strProgram, m_strProgramHash;
	ReleaseInfo m_release;
	bool m_bDownload;
	Result m_result;

	HANDLE m_hThread, m_hCancel;
	HINTERNET m_hSession;
	CCriticalSection m_lock;

	static unsigned int __stdcall ThreadProc(void* pvData);
	Result Check();
	Result Download();
	bool TestProgram(const CString& strPathName);
	bool IsCancelled() const { return ::WaitForSingleObject(m_hCancel, 0) == WAIT_OBJECT_0; }

	HINTERNET GetSession();
	bool GetLatestURL(CString& strURL);
	bool GetFile(const CString& strURL, size_t nMaxLength, string& strData);

	UpdateJob(const UpdateJob&);
	UpdateJob& operator=(const UpdateJob&);
};
