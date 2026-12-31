@echo off
rem Build and run the core tests.  Usage: test.cmd [x64] [asan] [build]
setlocal
set "TARGETARCH=x86"
set "ARCH="
set "SUF="
set "LIBNAME=libdjvu.lib"
set "OPTS=/O2 /DNDEBUG"
for %%A in (%*) do (
	if /i "%%A"=="x64" set "TARGETARCH=x64" & set "ARCH=X64=1" & set "SUF=64" & set "LIBNAME=libdjvu64.lib"
	if /i "%%A"=="asan" set "ASAN=1"
	if /i "%%A"=="build" set "NORUN=1"
)
call "%~dp0..\msvc.cmd" %TARGETARCH% || exit /b 1
cd /d "%~dp0"
if not exist out mkdir out
rem Menus and keys of the program for the tests
rc /nologo /l 0x409 /d NDEBUG /d WIN32 /i .. /fo out\ui_en%SUF%.res ..\WinDjView.rc || exit /b 1
link /nologo /dll /noentry /machine:x86 /out:out\ui_en.dll out\ui_en%SUF%.res || exit /b 1
rc /nologo /l 0x419 /d NDEBUG /d AFX_RESOURCE_DLL /d AFX_TARG_RUS /i ..\Languages\Russian /fo out\ui_ru%SUF%.res ..\Languages\Russian\WinDjViewRU.rc || exit /b 1
link /nologo /dll /noentry /machine:x86 /out:out\ui_ru.dll out\ui_ru%SUF%.res || exit /b 1
set "DEFS=/D_UNICODE /DUNICODE /DWIN32 /D_CONSOLE /D_WINDOWS"
set "SRC=tests.cpp ..\AppSettings.cpp ..\CommandList.cpp ..\DocEdit.cpp ..\AnnoEdit.cpp ..\DjVuSource.cpp ..\Global.cpp ..\XMLParser.cpp ..\Session.cpp ..\Scaling.cpp ..\MyGdiPlus.cpp ..\MyTheme.cpp ..\DarkMode.cpp ..\ScreenDPI.cpp ..\DarkDialogs.cpp ..\Update.cpp ..\stdafx.cpp"
set "LIBS=msimg32.lib version.lib shlwapi.lib wininet.lib"
set "LINKOPTS=/subsystem:console /entry:wmainCRTStartup /manifest:embed /nodefaultlib:msvcrt.lib"
set "EXE=out\tests%SUF%.exe"
if defined ASAN goto asan

pushd ..\libdjvu
nmake /nologo %ARCH% || (popd & exit /b 1)
popd
if not exist out\obj%SUF% mkdir out\obj%SUF%
cl /nologo /utf-8 /MP /MT /W3 /wd4244 /wd4828 /wd4996 /EHsc /GR- %OPTS% %DEFS% /I.. /Foout\obj%SUF%\ %SRC% /Fe%EXE% /link /ltcg ..\libdjvu\%LIBNAME% %LINKOPTS% %LIBS% || exit /b 1
if defined NORUN exit /b 0
%EXE%
exit /b %ERRORLEVEL%

:asan
rem Everything, including libdjvu, with AddressSanitizer
set "EXE=out\tests%SUF%_asan.exe"
if not exist out\asan%SUF%\lib mkdir out\asan%SUF%\lib
cl /nologo /c /MP /MT /w /EHsc /GR- /O1 /Zi /FS /fsanitize=address /fno-sanitize-address-vcasan-lib /Fdout\asan%SUF%\ /DNDEBUG /D_CRT_SECURE_NO_DEPRECATE /DHAS_WCTYPE=1 /DTHREADMODEL=0 /DDO_CHANGELOCALE=0 /DNEED_JPEG_DECODER /DWIN32_JPEG /DLIBDJVU_STATIC %DEFS% /Foout\asan%SUF%\lib\ ..\libdjvu\*.cpp || exit /b 1
cl /nologo /utf-8 /MP /MT /w /EHsc /GR- /O1 /Zi /FS /fsanitize=address /fno-sanitize-address-vcasan-lib /Fdout\asan%SUF%\ /DNDEBUG %DEFS% /I.. /Foout\asan%SUF%\ %SRC% /Fe%EXE% /link out\asan%SUF%\lib\*.obj %LINKOPTS% %LIBS% || exit /b 1
if defined NORUN exit /b 0
%EXE%
exit /b %ERRORLEVEL%
