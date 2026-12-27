@echo off
setlocal
cd /d "%~dp0"
if not exist build mkdir build
if not defined VSCMD_VER (
    for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "vsroot=%%i"
)
if not defined VSCMD_VER call "%vsroot%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 -no_logo
if errorlevel 1 exit /b 1
set "opts=/nologo /std:c++17 /W4 /WX /O1 /GL /Gy /Gw /utf-8 /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN /EHsc /MD /Fo:build\\"
set "linker=/link /LTCG /OPT:REF /OPT:ICF /INCREMENTAL:NO"
if /i "%1"=="probe" goto probe
if /i "%1"=="live" goto live
if /i "%1"=="modes" goto modes
if /i "%1"=="edge" goto edge
if /i "%1"=="test" goto test
pwsh.exe -NoProfile -File src\icon.ps1
if errorlevel 1 exit /b 1
rc /nologo /fo build\app.res src\app.rc
if errorlevel 1 exit /b 1
cl %opts% src\main.cpp build\app.res /Fe:build\LeftSplit.exe %linker% /SUBSYSTEM:WINDOWS
exit /b %errorlevel%
:edge
cl %opts% tests\edge.cpp /Fe:build\edge.exe %linker%
exit /b %errorlevel%
:modes
cl %opts% tests\modes.cpp /Fe:build\modes.exe %linker%
exit /b %errorlevel%
:live
cl %opts% tests\live.cpp /Fe:build\live.exe %linker%
exit /b %errorlevel%
:probe
cl %opts% tests\probe.cpp /Fe:build\probe.exe %linker%
exit /b %errorlevel%
:test
cl %opts% tests\observe_test.cpp /Fe:build\observe_test.exe %linker% && build\observe_test.exe
if errorlevel 1 exit /b 1
cl %opts% tests\layout_test.cpp /Fe:build\layout_test.exe %linker% && build\layout_test.exe
exit /b %errorlevel%
