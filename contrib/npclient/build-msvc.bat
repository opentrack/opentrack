@echo off
rem Builds NPClient64.dll with MSVC and puts it into bin\, from where the
rem opentrack install step copies it into the modules directory.
rem
rem Run from "x64 Native Tools Command Prompt for VS".
rem
rem Only the 64-bit DLL is built here: with MSVC, 32-bit __stdcall exports get
rem decorated names, which would need a .def file. Use COMPILE.TXT (MinGW)
rem for NPClient.dll.

setlocal
cd /d "%~dp0"

if /i not "%VSCMD_ARG_TGT_ARCH%"=="x64" (
    echo Run this from "x64 Native Tools Command Prompt for VS".
    exit /b 1
)

cl /nologo /O1 /W3 /LD /D_CRT_SECURE_NO_WARNINGS npclient.c /Fe:NPClient64.dll /link /NOLOGO
if errorlevel 1 exit /b 1

copy /y NPClient64.dll ..\..\bin\NPClient64.dll >nul
if errorlevel 1 exit /b 1

del /q npclient.obj NPClient64.lib NPClient64.exp 2>nul
echo NPClient64.dll built and copied to bin\
