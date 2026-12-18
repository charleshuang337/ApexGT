@echo off
setlocal
pushd "%~dp0..\ThirdParty"
for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -version 17.0 -property installationPath`) do set VSROOT=%%i
if not defined VSROOT exit /b 1
if exist "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" (
    call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" || exit /b 1
    goto compile
)
set /p VCVER=<"%VSROOT%\VC\Auxiliary\Build\Microsoft.VCToolsVersion.v143.default.txt"
set "VC=%VSROOT%\VC\Tools\MSVC\%VCVER%"
set "WIN=%ProgramFiles(x86)%\Windows Kits\10"
set "SDK=10.0.22621.0"
set "PATH=%VC%\bin\Hostx64\x64;%WIN%\bin\%SDK%\x64;%PATH%"
set "INCLUDE=%VC%\include;%WIN%\Include\%SDK%\ucrt;%WIN%\Include\%SDK%\um;%WIN%\Include\%SDK%\shared"
set "LIB=%VC%\lib\x64;%WIN%\Lib\%SDK%\ucrt\x64;%WIN%\Lib\%SDK%\um\x64"
:compile
if not exist quickjs-0.11.0\quickjs.h tar -xzf qjs.tar.gz || exit /b 1
if not exist obj mkdir obj
pushd obj
set Q=..\quickjs-0.11.0
cl /nologo /TC /std:c11 /experimental:c11atomics /MD /O2 /D_GNU_SOURCE /DWIN32_LEAN_AND_MEAN /D_WIN32_WINNT=0x0A00 /D_CRT_SECURE_NO_WARNINGS /DNDEBUG /utf-8 /I%Q% /c %Q%\cutils.c %Q%\dtoa.c %Q%\libregexp.c %Q%\libunicode.c %Q%\quickjs.c ..\DriveJS.c || exit /b 1
lib /nologo /OUT:..\DriveJS.lib cutils.obj dtoa.obj libregexp.obj libunicode.obj quickjs.obj DriveJS.obj || exit /b 1
cl /nologo /utf-8 /MD /O2 /D_CRT_SECURE_NO_WARNINGS /I.. ..\..\Tools\probe.c /Fe:..\..\Tools\probe.exe /link ..\DriveJS.lib /STACK:4194304 || exit /b 1
popd
popd
