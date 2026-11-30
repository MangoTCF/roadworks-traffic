@echo off
setlocal
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq tokens=*" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VCVARS=%%I\VC\Auxiliary\Build\vcvars64.bat"
if not defined VCVARS exit /b 1
call "%VCVARS%" >nul
if errorlevel 1 exit /b 1
cd /d "%~dp0"
if not exist build mkdir build
cl /nologo /std:c++17 /O2 /MT /W4 /EHsc /LD src\RoadworksTraffic.cpp /Fo:build\RoadworksTraffic.obj /Fe:build\RoadworksTraffic.dll /link /INCREMENTAL:NO
if errorlevel 1 exit /b 1
copy /y RoadworksTraffic.ini build\RoadworksTraffic.ini >nul
