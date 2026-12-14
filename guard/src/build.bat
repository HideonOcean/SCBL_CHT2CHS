@echo off
cd /d "%~dp0"
call "D:\Software\Microsoft Visual Studio\Common7\Tools\VsDevCmd.bat" -arch=x86 -no_logo >nul
cl /nologo /O2 /MT /EHsc /DUNICODE /D_UNICODE /utf-8 SCBLGuard.cpp /LD /Fe:SCBLGuard.asi /link /EXPORT:InitializeASI
if errorlevel 1 exit /b 1
cl /nologo /O2 /MT /EHsc /DUNICODE /D_UNICODE /utf-8 SCBLDump.cpp /Fe:SCBLDump.exe
if errorlevel 1 exit /b 1
cl /nologo /O2 /MT /EHsc /utf-8 host.cpp /Fe:host.exe
exit /b %errorlevel%
