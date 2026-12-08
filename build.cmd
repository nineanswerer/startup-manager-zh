@echo off
setlocal
cd /d "%~dp0"
if /I not "%VSCMD_ARG_TGT_ARCH%"=="x64" (echo Use the x64 Native Tools Command Prompt. & exit /b 1)
if not exist out mkdir out
rc /nologo /fo out\app.res src\app.rc
if errorlevel 1 exit /b 1
cl /nologo /W3 /O1 /EHsc /MD /utf-8 /std:c++17 src\daily.cpp /Fo:out\daily.obj /Fe:out\StartupManager.exe user32.lib gdi32.lib comctl32.lib ole32.lib shell32.lib advapi32.lib uuid.lib out\app.res /link /subsystem:windows /Brepro
exit /b %errorlevel%
