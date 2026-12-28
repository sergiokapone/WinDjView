@echo off
rem Build WinDjView with the portable MSVC (D:\Programs\Programming\MSVC).
rem Usage: build.cmd [x64] [rebuild]     Result: Release\ or Release_x64\
setlocal
set "VCVARS=vcvars32.cmd"
set "ARCH="
set "OUT=Release"
set "MACHINE=X86"
set "TARGET=all"
for %%A in (%*) do (
	if /i "%%A"=="x64" set "VCVARS=vcvars64.cmd" & set "ARCH=X64=1" & set "OUT=Release_x64" & set "MACHINE=X64"
	if /i "%%A"=="rebuild" set "TARGET=rebuild"
)
call "D:\Programs\Programming\MSVC\%VCVARS%" || exit /b 1
pushd "%~dp0libdjvu"
nmake /nologo %TARGET% %ARCH% || (popd & exit /b 1)
popd
pushd "%~dp0"
nmake /nologo %TARGET% %ARCH% || (popd & exit /b 1)
popd

rem Russian resources are embedded in WinDjView.exe; remove any stale WinDjViewRU.dll
if exist "%~dp0%OUT%\WinDjViewRU.dll" del /q /f "%~dp0%OUT%\WinDjViewRU.dll"
if exist "%~dp0%OUT%\WinDjViewRU.res" del /q /f "%~dp0%OUT%\WinDjViewRU.res"
