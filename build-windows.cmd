@echo off
setlocal
cd /d "%~dp0"
where cl >nul 2>nul
if not errorlevel 1 goto compile
set "VSROOT="
for /f "usebackq delims=" %%I in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%I"
if not defined VSROOT (echo Microsoft C++ x64 build tools not found. 1>&2 & exit /b 2)
call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat"
if errorlevel 1 exit /b %errorlevel%
:compile
if not exist build mkdir build
cl /nologo /W4 /utf-8 /O2 /MT /std:c17 /D_CRT_SECURE_NO_WARNINGS /DWM_NO_CLI /TC /c whalemind.c /Fo:build\wm_core.obj
if errorlevel 1 exit /b %errorlevel%
set "WV_ARGS="
set "WV_LINK="
if not defined WM_WEBVIEW2_SDK goto gui
if not exist "%WM_WEBVIEW2_SDK%\build\native\include\WebView2.h" (echo WebView2 SDK headers missing. 1>&2 & exit /b 7)
set WV_ARGS=/DWM_WEBVIEW /I"%WM_WEBVIEW2_SDK%\build\native\include"
set WV_LINK="%WM_WEBVIEW2_SDK%\build\native\x64\WebView2LoaderStatic.lib"
:gui
cl /nologo /W4 /utf-8 /O2 /MT /std:c++17 /EHsc /D_CRT_SECURE_NO_WARNINGS %WV_ARGS% src\gui.cpp src\online.cpp build\wm_core.obj /Fo:build\ /Fe:build\WhaleMind.exe /link /SUBSYSTEM:WINDOWS user32.lib gdi32.lib comdlg32.lib shell32.lib ole32.lib oleaut32.lib version.lib uuid.lib %WV_LINK% advapi32.lib
exit /b %errorlevel%
