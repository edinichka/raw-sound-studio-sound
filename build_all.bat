@echo off
rem Builds RSR Strip, RSR Bus and RSR Hub (Release) one after another; stops on the first failure.
rem Close Studio One and the hub first. The hub is not started. Next step: build_installer.bat
setlocal
cd /d "%~dp0"

call plugins\OwnStrip\build_ownstrip.bat auto
if errorlevel 1 goto failed
call plugins\OwnBus\build_ownbus.bat auto
if errorlevel 1 goto failed
call hub\build_hub.bat auto
if errorlevel 1 goto failed

echo.
echo ALL BUILDS OK
exit /b 0

:failed
echo.
echo STOPPED - see the message above and the .log file it names.
exit /b 1
