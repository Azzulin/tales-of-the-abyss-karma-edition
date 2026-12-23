@echo off
rem Builds Tales of the Abyss Karma Edition from your own disc image, in one step (tools\build_windows.ps1 has the options):
rem   build_windows.bat "D:\path\to\Tales of the Abyss (USA).iso"
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\build_windows.ps1" %*
set "RESULT=%ERRORLEVEL%"
echo %CMDCMDLINE% | findstr /i /c:"%~nx0" >nul && pause
exit /b %RESULT%
