@echo off
setlocal DisableDelayedExpansion
title pid - Night Shift
if not defined LOCALAPPDATA goto failed
if not defined APPDATA goto failed
set "ROOT=%LOCALAPPDATA%\pid"
set "MENU=%APPDATA%\Microsoft\Windows\Start Menu\Programs"
rem A clone keeps the payload in windows. The standalone ZIP is flat.
set "FILES=%~dp0."
if exist "%~dp0windows\" set "FILES=%~dp0windows"
if not exist "%FILES%\pid.exe" goto incomplete
if not exist "%FILES%\Uninstall.cmd" goto incomplete
if not exist "%FILES%\Notices.txt" goto incomplete
echo Installing pid for your Windows account...
if not exist "%ROOT%\bin" mkdir "%ROOT%\bin"
if not exist "%ROOT%\bin\" goto failed
if not exist "%MENU%" mkdir "%MENU%"
if not exist "%MENU%\" goto failed
copy /y "%FILES%\pid.exe" "%ROOT%\bin\pid.exe" >nul || goto failed
copy /y "%FILES%\Uninstall.cmd" "%ROOT%\bin\Uninstall.cmd" >nul || goto failed
copy /y "%FILES%\Notices.txt" "%ROOT%\bin\Notices.txt" >nul || goto failed
> "%MENU%\pid - Night Shift.cmd" echo @start "" "%%LOCALAPPDATA%%\pid\bin\pid.exe" || goto failed
echo Look for the green terminal icon near the clock.
start "" "%ROOT%\bin\pid.exe" || goto failed
exit /b 0
:incomplete
echo The pid download is incomplete. Extract the whole ZIP or clone the repository again.
pause
exit /b 1
:failed
echo Could not install pid. Quit pid from the tray, then run Install.cmd again.
pause
exit /b 1
