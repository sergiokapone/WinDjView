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

#include "MyDialog.h"
#include "Update.h"


// CUpdateDlg dialog
//
// Waits for the end of a job, returns IDCANCEL if the user did not want to wait

class CUpdateDlg : public CMyDialog
{
	DECLARE_DYNAMIC(CUpdateDlg)

public:
	CUpdateDlg(UpdateJob* pJob, const CString& strText, CWnd* pParent = NULL);
	virtual ~CUpdateDlg();

// Dialog Data
	enum { IDD = IDD_UPDATE };

protected:
	UpdateJob* m_pJob;
	CString m_strText;

	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV support
	virtual BOOL OnInitDialog();
	virtual void OnOK();
	virtual void OnCancel();

	afx_msg void OnTimer(UINT_PTR nIDEvent);
	DECLARE_MESSAGE_MAP()
};


// Looks for new versions once a day without any windows. A version that was found is
// offered in the menu and in the status bar. If automatic updates are on, it is also
// downloaded and takes the place of the program when the program is closed.

class CUpdater
{
public:
	CUpdater();

	void Start();
	void Exit();

	bool HasUpdate() const;
	CString GetVersion() const;

	// Commands
	void Check();
	void Install();
	void Skip();

private:
	UpdateJob* m_pJob;  // Running in background
	bool m_bDownload;  // Type of that job
	bool m_bCommand;  // A command is in progress
	bool m_bInstalled;  // This program is replaced already
	CString m_strProgram;
	CString m_strHash;  // Of the new program, if it is downloaded
	__int64 m_nRetryTime;
	UINT_PTR m_nTimer;

	static void CALLBACK TimerProc(HWND hWnd, UINT uMsg, UINT_PTR idEvent, DWORD dwTime);
	void SetTimer(UINT nDelay);
	void OnTimer();
	void StartJob(bool bDownload);
	void FinishJob();
	void CancelJob();
	ReleaseInfo GetRelease() const;
	void SetRelease(const ReleaseInfo& release);
	void OfferDownloadPage(UINT nMessage);
};
