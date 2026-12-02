@echo off
rem Builds and runs the standalone tests with Visual Studio's compiler. No engine needed.
rem   1. the stream parser, the orientation maths and the control message format
rem   2. the connection code, against Tools\xreal-simulator.py (needs Python on the PATH)
setlocal
set "HERE=%~dp0"
set "OUT=%TEMP%\polyphase-xreal-tests"
if not exist "%OUT%" mkdir "%OUT%"

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
rem Visual Studio's own setup script looks for vswhere on the PATH.
set "PATH=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer;%PATH%"
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -property installationPath`) do set "VSROOT=%%i"
if not defined VSROOT (
    echo Visual Studio was not found.
    exit /b 1
)
call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" >nul

cl /nologo /std:c++17 /EHsc /W3 /I "%HERE%..\Source" ^
   "%HERE%TrackingTest.cpp" ^
   "%HERE%..\Source\Tracking\XrealProtocol.cpp" ^
   "%HERE%..\Source\Tracking\XrealFusion.cpp" ^
   "%HERE%..\Source\Control\XrealControlProtocol.cpp" ^
   "%HERE%..\Source\Camera\XrealCameraProtocol.cpp" ^
   /Fo"%OUT%\\" /Fe"%OUT%\TrackingTest.exe"
if errorlevel 1 exit /b 1

"%OUT%\TrackingTest.exe"
if errorlevel 1 exit /b 1

cl /nologo /std:c++17 /EHsc /W3 /DPLATFORM_WINDOWS=1 /I "%HERE%Stubs" /I "%HERE%..\Source" ^
   "%HERE%LinkTest.cpp" ^
   "%HERE%..\Source\Tracking\XrealLink.cpp" ^
   "%HERE%..\Source\Tracking\XrealNet.cpp" ^
   "%HERE%..\Source\Control\XrealControl.cpp" ^
   "%HERE%..\Source\Camera\XrealCamera.cpp" ^
   "%HERE%..\Source\Camera\XrealCameraProtocol.cpp" ^
   "%HERE%..\Source\Control\XrealControlProtocol.cpp" ^
   "%HERE%..\Source\Tracking\XrealProtocol.cpp" ^
   "%HERE%..\Source\Tracking\XrealFusion.cpp" ^
   /Fo"%OUT%\\" /Fe"%OUT%\LinkTest.exe" /link Ws2_32.lib
if errorlevel 1 exit /b 1

where python >nul 2>&1
if errorlevel 1 (
    echo Python was not found, so the connection test was skipped.
    exit /b 0
)

start "xreal-simulator" /min python "%HERE%..\Tools\xreal-simulator.py"
rem Give the simulator a moment to start listening.
ping -n 2 127.0.0.1 >nul
"%OUT%\LinkTest.exe"
set "RESULT=%ERRORLEVEL%"
taskkill /fi "WINDOWTITLE eq xreal-simulator*" /f >nul 2>&1
exit /b %RESULT%
