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
#include "WinDjView.h"
#include "UpdateDlg.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif


// CUpdateDlg dialog

IMPLEMENT_DYNAMIC(CUpdateDlg, CMyDialog)

CUpdateDlg::CUpdateDlg(UpdateJob* pJob, const CString& strText, CWnd* pParent)
	: CMyDialog(CUpdateDlg::IDD, pParent), m_pJob(pJob), m_strText(strText)
{
}

CUpdateDlg::~CUpdateDlg()
{
}

void CUpdateDlg::DoDataExchange(CDataExchange* pDX)
{
	CMyDialog::DoDataExchange(pDX);
	DDX_Text(pDX, IDC_UPDATE_TEXT, m_strText);
}


BEGIN_MESSAGE_MAP(CUpdateDlg, CMyDialog)
	ON_WM_TIMER()
END_MESSAGE_MAP()


// CUpdateDlg message handlers

BOOL CUpdateDlg::OnInitDialog()
{
	CMyDialog::OnInitDialog();

	SetTimer(1, 100, NULL);
	return true;
}

void CUpdateDlg::OnTimer(UINT_PTR nIDEvent)
{
	if (m_pJob->Wait(0))
	{
		KillTimer(nIDEvent);
		EndDialog(IDOK);
	}
}

void CUpdateDlg::OnOK()
{
}

void CUpdateDlg::OnCancel()
{
	m_pJob->Cancel();
	EndDialog(IDCANCEL);
}


// CUpdater

const UINT s_nFirstDelay = 15*1000;  // The start of the program is not a good time
const UINT s_nIdleDelay = 60*1000;
const UINT s_nJobDelay = 1000;
// After an error, in seconds
const __int64 s_nRetryCheck = 60*60;
const __int64 s_nRetryDownload = 6*60*60;

CUpdater::CUpdater()
	: m_pJob(NULL), m_bDownload(false), m_bCommand(false), m_bInstalled(false), m_nRetryTime(0), m_nTimer(0)
{
}

void CUpdater::Start()
{
	::GetModuleFileName(NULL, m_strProgram.GetBuffer(MAX_PATH), MAX_PATH);
	m_strProgram.ReleaseBuffer();

	DeleteOldProgram(m_strProgram);
	SetTimer(s_nFirstDelay);
}

void CUpdater::Exit()
{
	if (m_nTimer != 0)
		::KillTimer(NULL, m_nTimer);
	m_nTimer = 0;

	if (m_pJob != NULL && m_pJob->Wait(0))
		FinishJob();
	CancelJob();

	if (!m_strHash.IsEmpty() && !m_bInstalled)
	{
		if (!theApp.GetAppSettings()->bAutoUpdate || !HasUpdate() || !InstallProgram(m_strProgram, m_strHash))
			::DeleteFile(GetNewProgramPath(m_strProgram));
	}
}

void CALLBACK CUpdater::TimerProc(HWND, UINT, UINT_PTR, DWORD)
{
	theApp.GetUpdater().OnTimer();
}

void CUpdater::SetTimer(UINT nDelay)
{
	if (m_nTimer != 0)
		::KillTimer(NULL, m_nTimer);
	m_nTimer = ::SetTimer(NULL, 0, nDelay, TimerProc);
}

void CUpdater::OnTimer()
{
	if (m_pJob != NULL && m_pJob->Wait(0))
		FinishJob();

	const CAppSettings& settings = *theApp.GetAppSettings();
	__int64 nNow = time(NULL);
	if (m_pJob == NULL && !m_bCommand && !m_bInstalled && nNow >= m_nRetryTime)
	{
		if ((settings.bCheckUpdates || settings.bAutoUpdate) && IsUpdateCheckDue(settings.nLastUpdateTime, nNow))
			StartJob(false);
		else if (settings.bAutoUpdate && HasUpdate() && m_strHash.IsEmpty())
			StartJob(true);
	}
	SetTimer(m_pJob != NULL ? s_nJobDelay : s_nIdleDelay);
}

void CUpdater::StartJob(bool bDownload)
{
	m_bDownload = bDownload;
	m_pJob = bDownload ? new UpdateJob(CURRENT_VERSION, GetRelease(), m_strProgram) : new UpdateJob(CURRENT_VERSION);
	m_pJob->Start();
}

void CUpdater::FinishJob()
{
	if (m_pJob->GetResult() != UpdateJob::Success)
		m_nRetryTime = time(NULL) + (m_bDownload ? s_nRetryDownload : s_nRetryCheck);
	else if (m_bDownload)
		m_strHash = m_pJob->GetProgramHash();
	else
		SetRelease(m_pJob->GetRelease());

	m_pJob->Release();
	m_pJob = NULL;
}

void CUpdater::CancelJob()
{
	if (m_pJob == NULL)
		return;

	// The thread keeps its own data, so it does not matter if it is late
	m_pJob->Cancel();
	m_pJob->Wait(3000);
	m_pJob->Release();
	m_pJob = NULL;
}

ReleaseInfo CUpdater::GetRelease() const
{
	ReleaseInfo release;
	release.Load(theApp.GetAppSettings()->strNewRelease);
	return release;
}

void CUpdater::SetRelease(const ReleaseInfo& release)
{
	CAppSettings* pSettings = theApp.GetAppSettings();
	if (pSettings->strNewRelease != release.Save())
		m_strHash.Empty();
	pSettings->strNewRelease = release.Save();
	pSettings->nLastUpdateTime = time(NULL);
}

bool CUpdater::HasUpdate() const
{
	ReleaseInfo release = GetRelease();
	return !m_bInstalled && CompareVersions(release.GetVersion(), CURRENT_VERSION) > 0
			&& release.strTag != theApp.GetAppSettings()->strSkippedRelease;
}

CString CUpdater::GetVersion() const
{
	return GetRelease().GetVersion();
}

void CUpdater::Skip()
{
	theApp.GetAppSettings()->strSkippedRelease = GetRelease().strTag;
}

void CUpdater::OfferDownloadPage(UINT nMessage)
{
	if (AfxMessageBox(nMessage, MB_ICONEXCLAMATION | MB_YESNO) == IDYES)
		::ShellExecute(NULL, _T("open"), LoadString(IDS_WEBSITE_URL) + _T("/releases/latest"), NULL, NULL, SW_SHOW);
}

void CUpdater::Check()
{
	if (m_bCommand)
		return;
	if (m_bInstalled)
	{
		AfxMessageBox(IDS_UPDATE_INSTALLED, MB_ICONINFORMATION | MB_OK);
		return;
	}

	m_bCommand = true;
	CancelJob();

	UpdateJob* pJob = new UpdateJob(CURRENT_VERSION);
	pJob->Start();
	bool bFinished = CUpdateDlg(pJob, LoadString(IDS_UPDATE_SEARCH)).DoModal() == IDOK;
	bool bSuccess = bFinished && pJob->GetResult() == UpdateJob::Success;
	if (bSuccess)
	{
		SetRelease(pJob->GetRelease());
		// The user asked for new versions, so a skipped one is offered again
		theApp.GetAppSettings()->strSkippedRelease.Empty();
	}
	pJob->Release();
	m_bCommand = false;

	if (!bFinished)
		return;
	if (!bSuccess)
		AfxMessageBox(IDS_CONNECT_ERROR, MB_ICONEXCLAMATION | MB_OK);
	else if (!HasUpdate())
		AfxMessageBox(IDS_NO_UPDATES_AVAILABLE, MB_ICONINFORMATION | MB_OK);
	else
		Install();
}

void CUpdater::Install()
{
	if (m_bCommand || !HasUpdate())
		return;

	if (AfxMessageBox(FormatString(IDS_NEW_VERSION_AVAILABLE, GetVersion(), CURRENT_VERSION),
			MB_ICONQUESTION | MB_YESNO) != IDYES)
		return;

	m_bCommand = true;
	if (m_strHash.IsEmpty())
	{
		// Go on with the download which was started in background
		if (m_pJob != NULL && !m_bDownload)
			CancelJob();
		if (m_pJob == NULL)
			StartJob(true);

		if (CUpdateDlg(m_pJob, FormatString(IDS_UPDATE_DOWNLOAD, GetVersion())).DoModal() != IDOK)
		{
			CancelJob();
			m_bCommand = false;
			return;
		}

		UpdateJob::Result result = m_pJob->GetResult();
		FinishJob();
		if (result != UpdateJob::Success)
		{
			if (result == UpdateJob::NoConnection)
				AfxMessageBox(IDS_CONNECT_ERROR, MB_ICONEXCLAMATION | MB_OK);
			else
				OfferDownloadPage(result == UpdateJob::NoAccess ? IDS_UPDATE_NO_ACCESS : IDS_UPDATE_BAD_FILE);
			m_bCommand = false;
			return;
		}
	}

	m_bInstalled = InstallProgram(m_strProgram, m_strHash);
	m_bCommand = false;
	if (m_bInstalled)
	{
		theApp.RestartProgram();
		return;
	}
	m_strHash.Empty();
	OfferDownloadPage(IDS_UPDATE_NO_ACCESS);
}
