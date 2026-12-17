@echo off
setlocal DisableDelayedExpansion
if not defined LOCALAPPDATA goto failed
if not defined APPDATA goto failed
set "ROOT=%LOCALAPPDATA%\pid"
echo Quit pid from the tray first. This removes pid hooks, login, history and settings.
choice /M "Remove pid from this account"
if errorlevel 2 exit /b 0
if not errorlevel 1 exit /b 0
if not exist "%ROOT%\bin\pid.exe" goto failed
start "" /wait "%ROOT%\bin\pid.exe" unconfigure
if errorlevel 1 goto failed
del /q "%ROOT%\bin\pid.exe"
if exist "%ROOT%\bin\pid.exe" goto failed
if exist "%ROOT%\bin\Notices.txt" del /q "%ROOT%\bin\Notices.txt"
del /q "%APPDATA%\Microsoft\Windows\Start Menu\Programs\pid - Night Shift.cmd"
for %%f in (settings.json history.json diagnostics.txt) do if exist "%ROOT%\%%f" del /q "%ROOT%\%%f"
cd /d "%TEMP%"
(del /q "%ROOT%\bin\Uninstall.cmd" & rd "%ROOT%\bin" & rd "%ROOT%" & exit /b 0)
:failed
echo Removal stopped. Check pid has quit and that provider files are still valid.
pause
exit /b 1
