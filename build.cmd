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

rem Russian interface: resource-only DLL next to the exe
pushd "%~dp0Languages\Russian"
rc /nologo /l 0x419 /d NDEBUG /d AFX_RESOURCE_DLL /d AFX_TARG_RUS /fo"%~dp0%OUT%\WinDjViewRU.res" WinDjViewRU.rc || (popd & exit /b 1)
link /nologo /dll /noentry /machine:%MACHINE% /out:"%~dp0%OUT%\WinDjViewRU.dll" "%~dp0%OUT%\WinDjViewRU.res" || (popd & exit /b 1)
popd
