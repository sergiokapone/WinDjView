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

struct CDisplaySettings
{
	CDisplaySettings() :
			bAdjustDisplay(false), nBrightness(0), nContrast(0),
			fGamma(1.0), bScaleColorPnm(false), bScaleSubpix(false),
			bInvertColors(false), bWarmPaper(false), nWarmPaperLevel(100),
			bChangePagesColor(false), bCropPages(false),
			nPagesColor(43733), fPagesColorTransparency(0.93){}

	int GetBrightness() const { return bAdjustDisplay ? nBrightness : 0; }
	int GetContrast() const { return bAdjustDisplay ? nContrast : 0; }
	double GetGamma() const { return bAdjustDisplay ? fGamma : 1.0; }
	bool IsInverted() const { return bInvertColors && !bWarmPaper; }
	int GetWarmGreen() const { return 255 - ((255 - 241) * nWarmPaperLevel + 50) / 100; }
	int GetWarmBlue() const { return 255 - ((255 - 214) * nWarmPaperLevel + 50) / 100; }
	COLORREF GetWarmColor() const { return RGB(255, GetWarmGreen(), GetWarmBlue()); }

	void BuildSelectionTables(BYTE* tableRed, BYTE* tableGreen, BYTE* tableBlue) const
	{
		if (IsInverted())
		{
			// Dark mode (inverted): Screen blend with deep sky blue #2a5686 (hue 211 deg).
			// Black background -> #2a5686, white text stays pure #ffffff (7.7:1 WCAG AAA contrast).
			const int nSelR = 42;
			const int nSelG = 86;
			const int nSelB = 134;
			for (int i = 0; i < 256; ++i)
			{
				tableRed[i] = static_cast<BYTE>(255 - ((255 - i) * (255 - nSelR) + 127) / 255);
				tableGreen[i] = static_cast<BYTE>(255 - ((255 - i) * (255 - nSelG) + 127) / 255);
				tableBlue[i] = static_cast<BYTE>(255 - ((255 - i) * (255 - nSelB) + 127) / 255);
			}
		}
		else
		{
			// Light mode: Multiply blend with #b4cfec (RGB 180, 207, 236).
			// White paper -> #b4cfec, black text stays crisp #000000 (13.2:1 WCAG AAA contrast).
			// On warm paper, compensate channel multipliers to keep the same 211 deg sky-blue hue.
			int nMulR = 180;
			int nMulG = 207;
			int nMulB = 236;
			if (bWarmPaper && nWarmPaperLevel > 0)
			{
				int nWarmG = GetWarmGreen();
				int nWarmB = GetWarmBlue();
				if (nWarmG > 0 && nWarmB > 0)
				{
					int nOutB = min(nMulB, nWarmB);
					int nOutR = (nMulR * nOutB + nMulB / 2) / nMulB;
					int nOutG = (nMulG * nOutB + nMulB / 2) / nMulB;
					nMulR = min(255, nOutR);
					nMulG = min(255, (nOutG * 255 + nWarmG / 2) / nWarmG);
					nMulB = min(255, (nOutB * 255 + nWarmB / 2) / nWarmB);
				}
			}
			for (int i = 0; i < 256; ++i)
			{
				tableRed[i] = static_cast<BYTE>((i * nMulR + 127) / 255);
				tableGreen[i] = static_cast<BYTE>((i * nMulG + 127) / 255);
				tableBlue[i] = static_cast<BYTE>((i * nMulB + 127) / 255);
			}
		}
	}

	void Fix()
	{
		nBrightness = (nBrightness < -100 || nBrightness > 100 ? 0 : nBrightness);
		nContrast = (nContrast < -100 || nContrast > 100 ? 0 : nContrast);
		fGamma = (fGamma < 0.1 || fGamma > 5.0 ? 1.0 : fGamma);
		nWarmPaperLevel = (nWarmPaperLevel < 0 || nWarmPaperLevel > 100 ? 100 : nWarmPaperLevel);
	}

	bool operator!=(const CDisplaySettings& rhs) const { return !(*this == rhs); }
	bool operator==(const CDisplaySettings& rhs) const
	{
		return GetBrightness() == rhs.GetBrightness() && GetContrast() == rhs.GetContrast()
				&& GetGamma() == rhs.GetGamma() && bScaleColorPnm == rhs.bScaleColorPnm
				&& bScaleSubpix == rhs.bScaleSubpix && IsInverted() == rhs.IsInverted()
				&& bWarmPaper == rhs.bWarmPaper && (!bWarmPaper || nWarmPaperLevel == rhs.nWarmPaperLevel)
				&& bChangePagesColor == rhs.bChangePagesColor && nPagesColor == rhs.nPagesColor
				&& fPagesColorTransparency == rhs.fPagesColorTransparency && bCropPages == rhs.bCropPages;
	}

	bool IsAdjusted() const
	{
		return IsInverted() || bAdjustDisplay && (nBrightness != 0 || nContrast != 0 || fGamma != 1.0);
	}

	bool bAdjustDisplay;
	double fGamma;
	int nBrightness;
	int nContrast;

	bool bScaleColorPnm;
	bool bScaleSubpix;
	bool bChangePagesColor;
	bool bCropPages;
	bool bInvertColors;
	bool bWarmPaper;	// cream paper; overrides inversion
	int nWarmPaperLevel;	// 0 = white, 100 = RGB(255, 241, 214)
	int nPagesColor;
	double fPagesColorTransparency;
};

struct CPrintSettings
{
	CPrintSettings() :
		fMarginLeft(0.0), fMarginTop(0.0), fMarginRight(0.0), fMarginBottom(0.0),
		fPosLeft(0.0), fPosTop(0.0), bCenterImage(true), bClipContent(false),
		fScale(100.0), bShrinkOversized(true), bScaleToFit(false),
		bIgnorePrinterMargins(false), nCopies(1), bCollate(false),
		bAutoRotate(false), bLandscape(false), bTwoPages(false),
		bBooklet(false), nPaperCode(0), bAdjustPrinting(false) {}

	double fMarginLeft;
	double fMarginTop;
	double fMarginRight;
	double fMarginBottom;

	double fPosLeft;
	double fPosTop;
	BOOL bCenterImage;
	BOOL bAutoRotate;
	BOOL bClipContent;

	BOOL bScaleToFit;
	BOOL bShrinkOversized;
	BOOL bIgnorePrinterMargins;

	BOOL bAdjustPrinting;

	// The following settings are not stored in registry
	double fScale;

	DWORD nCopies;
	BOOL bCollate;

	BOOL bLandscape;
	bool bTwoPages;
	bool bBooklet;

	CString strPrinter;
	WORD nPaperCode;
};

struct CAppSettings
{
	CAppSettings();

	int nWindowPosX;
	int nWindowPosY;
	int nWindowWidth;
	int nWindowHeight;

	bool bWindowMaximized;

	bool bToolbar;
	bool bTabBar;
	bool bStatusBar;
	bool bDictBar;
	int nToolbarIconSize;

	int nDefaultZoomType;
	double fDefaultZoom;
	int nDefaultLayout;
	bool bFirstPageAlone;
	int nDefaultMode;

	bool bNavPaneHidden;
	bool bNavPaneCollapsed;
	int nNavPaneWidth;

	bool bNoRegistry;
	bool bWarnNotDefaultViewer;
	bool bTopLevelDocs;
	bool bWarnCloseMultiple;
	bool bHideSingleTab;
	bool bGenAllThumbnails;
	bool bInvertWheelZoom;
	bool bCloseOnEsc;
	bool bDarkMode;
	bool bDarkPages;  // Pages in dark mode are dark too, or white if it is false
	bool bWrapLongBookmarks;
	bool bProgramSettingsIntoRegistry;
	bool bDocsSettingsIntoRegistry;
	bool bRestoreView;
	bool bOpenLastDocuments;
	bool bFindBookmarkTitle;
	bool bDisablePositioning;
	bool bShowTextLayerTab;
	bool bCustomZoomLevels;
	CString strCustomZoomList;
	list<double> customZoomList;
	CString strDjVuEditor;
	bool bFullscreenClicks;
	bool bFullscreenHideScroll;
	bool bFullscreenContinuousScroll;

	bool bCheckUpdates;  // Once a day
	bool bAutoUpdate;  // Download and install without questions
	__int64 nLastUpdateTime;
	CString strNewRelease;  // See ReleaseInfo::Save()
	CString strSkippedRelease;  // Its tag

	DWORD nLanguage;

	CString strVersion;

	enum { HistorySize = 15 };
	list<CString> searchHistory;
	CString strFind;
	bool bMatchCase;
	bool bInContents;
	bool bIgnoreHyphens;
	bool bWholeWordsOnly;

	enum UnitType
	{
		Centimeters = 0,
		Millimeters = 1,
		Inches = 2,
		Pixels = 3
	};

	int nUnits;
	static double unitsPerInch[];

	int nThumbnailSize;
	enum { ThumbnailSizes = 5 };
	static int thumbnailWidth[];
	static int thumbnailHeight[];

	int nCurLang;
	int nCurDict;
	CString strDictLocation;
	int nDictChoice;

	int nActiveSettingsTab;
	int nImageFormat;
};

// "Dark mode" and "Dark pages" commands. The choice made for pages in dark mode
// is used each time dark mode is switched on.
void ToggleDarkMode(CAppSettings& app, CDisplaySettings& display);
void ToggleDarkPages(CAppSettings& app, CDisplaySettings& display);
