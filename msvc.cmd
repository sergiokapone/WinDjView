@echo off
rem Prepares the compiler: msvc.cmd x86 or msvc.cmd x64. Called by build.cmd and tests\test.cmd.
rem The first one that is found is taken:
rem   1. an environment which is already prepared (a "Native Tools" command prompt),
rem   2. a portable MSVC: the folder in MSVC_DIR, by default D:\Programs\Programming\MSVC,
rem   3. an installed Visual Studio 2022 or later (or Build Tools) with C++ and MFC.
if /i not "%VSCMD_ARG_TGT_ARCH%"=="%~1" goto portable
where cl >nul 2>nul && exit /b 0

:portable
if not defined MSVC_DIR set "MSVC_DIR=D:\Programs\Programming\MSVC"
set "MSVC_SCRIPT=vcvars32.cmd"
if /i "%~1"=="x64" set "MSVC_SCRIPT=vcvars64.cmd"
if not exist "%MSVC_DIR%\%MSVC_SCRIPT%" goto installed
call "%MSVC_DIR%\%MSVC_SCRIPT%"
exit /b

:installed
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VSDIR="
if exist "%VSWHERE%" for /f "usebackq delims=" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.ATLMFC -property installationPath`) do set "VSDIR=%%I"
if not defined VSDIR echo No Visual C++ with MFC was found. See "Building" in README.md. & exit /b 1
call "%VSDIR%\VC\Auxiliary\Build\vcvarsall.bat" %~1
exit /b
