@echo off
rem Makes installer\Output\RSR-Setup-<version>.exe from the finished builds (run build_all.bat first).
rem Needs Inno Setup 6: https://jrsoftware.org/isdl.php (or: winget install JRSoftware.InnoSetup)
setlocal
cd /d "%~dp0"

set "MISSING="
if not exist "build\OwnStrip_artefacts\Release\VST3\RSR Strip.vst3\Contents\x86_64-win\RSR Strip.vst3" set "MISSING=RSR Strip.vst3"
if not exist "build\OwnBus_artefacts\Release\VST3\RSR Bus.vst3\Contents\x86_64-win\RSR Bus.vst3" set "MISSING=RSR Bus.vst3"
if not exist "build\Our360Hub_artefacts\Release\RSR Hub.exe" set "MISSING=RSR Hub.exe"
if defined MISSING goto nobuild

set "ISCC=%LOCALAPPDATA%\Programs\Inno Setup 6\ISCC.exe"
if not exist "%ISCC%" set "ISCC=%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe"
if not exist "%ISCC%" set "ISCC=%ProgramFiles%\Inno Setup 6\ISCC.exe"
if not exist "%ISCC%" goto noiscc

"%ISCC%" installer\rsr.iss
if errorlevel 1 goto failed
echo INSTALLER OK: %CD%\installer\Output
exit /b 0

:nobuild
echo %MISSING% is not built - run build_all.bat first.
exit /b 1

:noiscc
echo Inno Setup 6 (ISCC.exe) not found - install it from https://jrsoftware.org/isdl.php
exit /b 1

:failed
echo INSTALLER FAILED - see the message above.
exit /b 1
