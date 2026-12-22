@echo off
rem Builds the RSR Strip VST3 (target OwnStrip_VST3; Ninja + MSVC Build Tools 18, Release).
rem Output: build\OwnStrip_artefacts\Release\VST3\RSR Strip.vst3, log next to this file.
rem Close Studio One first: it keeps the plugin file open and the build cannot replace it.
rem Argument "auto" (used by build_all.bat): no pauses, the hub is not started.
setlocal
set "MODE=%~1"
cd /d "%~dp0..\.."
set "ROOT=%CD%"
set "LOG=%~dp0build_ownstrip.log"
set "VST3DIR=%ROOT%\build\OwnStrip_artefacts\Release\VST3"
set "EXE=%VST3DIR%\RSR Strip.vst3\Contents\x86_64-win\RSR Strip.vst3"
set "VSDEVCMD=C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\Common7\Tools\VsDevCmd.bat"
set "CMAKE=C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"

echo Building RSR Strip VST3 (first build takes several minutes)...
echo Log: %LOG%

if exist "%EXE%" del "%EXE%" 2>nul
if exist "%EXE%" goto inuse

rem The log is opened ONCE for the whole build (repeated >> can fail if
rem another program touches the file, and cmd then silently skips the command).
call :build > "%LOG%" 2>&1
set "RESULT=%ERRORLEVEL%"

if not "%RESULT%"=="0" goto failed
if not exist "%EXE%" goto failed
echo BUILD OK: %VST3DIR%
echo Studio One: add this folder to the VST plug-in locations once, then rescan.
if not "%MODE%"=="auto" timeout /t 5 >nul
exit /b 0

:inuse
echo The plug-in file is in use - close Studio One and run this again.
if not "%MODE%"=="auto" timeout /t 15 >nul
exit /b 1

:failed

echo BUILD FAILED - see %LOG%
if not "%MODE%"=="auto" timeout /t 15 >nul
exit /b 1

:build
echo === OwnStrip build %date% %time%
if not exist "%VSDEVCMD%" goto novsdev
rem VsDevCmd may change the current folder; keep the repo root.
set "VSCMD_START_DIR=%ROOT%"
rem 14.51: the default toolset (14.52) is installed only partially on this PC,
rem so the complete 14.51 one is selected here.
set "VSCMD_DEBUG=1"
call "%VSDEVCMD%" -arch=amd64 -host_arch=amd64 -vcvars_ver=14.51 -no_logo
set "VSCMD_DEBUG="
echo VCToolsInstallDir=%VCToolsInstallDir%
cd /d "%ROOT%"
where cl
if errorlevel 1 exit /b 1
echo --- configure
"%CMAKE%" -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
if errorlevel 1 exit /b 1
echo --- build
"%CMAKE%" --build build --target OwnStrip_VST3
if errorlevel 1 exit /b 1
echo --- done
exit /b 0

:novsdev
echo VsDevCmd.bat not found
exit /b 1
