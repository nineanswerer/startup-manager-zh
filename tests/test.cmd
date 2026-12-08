@echo off
setlocal
cd /d "%~dp0.."
if /I not "%VSCMD_ARG_TGT_ARCH%"=="x64" (echo Use the x64 Native Tools Command Prompt. & exit /b 1)
if not exist out mkdir out
cl /nologo /W3 /O1 /EHsc /MD /utf-8 /std:c++17 tests\test.cpp /Fo:out\test.obj /Fe:out\test.exe user32.lib gdi32.lib comctl32.lib ole32.lib shell32.lib advapi32.lib uuid.lib /link /subsystem:console /Brepro
if errorlevel 1 exit /b 1
out\test.exe
exit /b %errorlevel%
