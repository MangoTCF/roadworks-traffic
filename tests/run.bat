@echo off
setlocal
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq tokens=*" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VCVARS=%%I\VC\Auxiliary\Build\vcvars64.bat"
if not defined VCVARS exit /b 1
call "%VCVARS%" >nul
if errorlevel 1 exit /b 1
cd /d "%~dp0.."
if not exist build mkdir build
if not "%~1"=="" python tests\make_fixture.py "%~1"
if errorlevel 1 exit /b 1
ml64 /nologo /c /Fobuild\predicate.obj tests\predicate.asm
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /O2 /MT /W4 /EHsc tests\test.cpp build\predicate.obj /Fo:build\test.obj /Fe:build\test.exe
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /O2 /MT /W4 /EHsc tests\dll_harness.cpp /Fo:build\dll_harness.obj /Fe:build\dll_harness.exe
if errorlevel 1 exit /b 1
if not exist build\RoadworksTraffic.dll (
  echo Build the release DLL first: build.bat
  exit /b 1
)
set RAN=0
if exist analysis\image-6a3eb6ad.bin (
  echo === WRSR 1.1.1.9 fixture
  build\test.exe analysis\image-6a3eb6ad.bin 1.1.1.9
  if errorlevel 1 exit /b 1
  build\dll_harness.exe build\RoadworksTraffic.dll analysis\image-6a3eb6ad.bin 1.1.1.9
  if errorlevel 1 exit /b 1
  set RAN=1
)
if exist analysis\image-6a8d4087.bin (
  echo === WRSR 1.1.1.10 fixture
  build\test.exe analysis\image-6a8d4087.bin 1.1.1.10
  if errorlevel 1 exit /b 1
  build\dll_harness.exe build\RoadworksTraffic.dll analysis\image-6a8d4087.bin 1.1.1.10
  if errorlevel 1 exit /b 1
  if exist versions\0.2.0\RoadworksTraffic.dll (
    echo === previous 0.2.0 DLL must refuse 1.1.1.10
    build\dll_harness.exe versions\0.2.0\RoadworksTraffic.dll analysis\image-6a8d4087.bin refuse
    if errorlevel 1 exit /b 1
  )
  set RAN=1
)
if exist analysis\image-6a8d4223.bin (
  echo === WRSR 1.1.1.10 SOVIET.exe fixture
  build\test.exe analysis\image-6a8d4223.bin "1.1.1.10 SOVIET.exe"
  if errorlevel 1 exit /b 1
  build\dll_harness.exe build\RoadworksTraffic.dll analysis\image-6a8d4223.bin "1.1.1.10 SOVIET.exe"
  if errorlevel 1 exit /b 1
  if exist versions\0.2.1\RoadworksTraffic.dll (
    echo === previous 0.2.1 DLL must refuse SOVIET.exe
    build\dll_harness.exe versions\0.2.1\RoadworksTraffic.dll analysis\image-6a8d4223.bin refuse
    if errorlevel 1 exit /b 1
  )
  set RAN=1
)
if exist analysis\image-6b05a574.bin (
  echo === WRSR 1.2.0.9 fixture
  build\test.exe analysis\image-6b05a574.bin "1.2.0.9"
  if errorlevel 1 exit /b 1
  build\dll_harness.exe build\RoadworksTraffic.dll analysis\image-6b05a574.bin "1.2.0.9"
  if errorlevel 1 exit /b 1
  if exist versions\0.2.2\RoadworksTraffic.dll (
    echo === previous 0.2.2 DLL must refuse 1.2.0.9
    build\dll_harness.exe versions\0.2.2\RoadworksTraffic.dll analysis\image-6b05a574.bin refuse
    if errorlevel 1 exit /b 1
  )
  set RAN=1
)
if exist analysis\image-6b05aa52.bin (
  echo === WRSR 1.2.0.9 SOVIET.exe fixture
  build\test.exe analysis\image-6b05aa52.bin "1.2.0.9 SOVIET.exe"
  if errorlevel 1 exit /b 1
  build\dll_harness.exe build\RoadworksTraffic.dll analysis\image-6b05aa52.bin "1.2.0.9 SOVIET.exe"
  if errorlevel 1 exit /b 1
  if exist versions\0.2.2\RoadworksTraffic.dll (
    echo === previous 0.2.2 DLL must refuse 1.2.0.9 SOVIET.exe
    build\dll_harness.exe versions\0.2.2\RoadworksTraffic.dll analysis\image-6b05aa52.bin refuse
    if errorlevel 1 exit /b 1
  )
  set RAN=1
)
if "%RAN%"=="0" (
  echo No fixture image. Run: tests\run.bat "path\to\SOVIET64.exe"
  exit /b 1
)
