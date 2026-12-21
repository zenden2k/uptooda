@echo off
setlocal

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto not_found

set "VS_PATH="
for /f "usebackq delims=" %%I in (`call "%VSWHERE%" -latest -products * -version "[17.0,18.0)" -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS_PATH=%%I"
if not defined VS_PATH goto not_found

set "VSCMD_START_DIR=%~dp0"
call "%VS_PATH%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64
if errorlevel 1 goto failed

cd /d "%~dp0"
%ComSpec% /k
exit /b

:not_found
echo Visual Studio 2022 with C++ tools was not found.
pause
exit /b 1

:failed
echo Failed to initialize the Visual Studio 2022 command prompt.
pause
exit /b 1
