@echo off
setlocal
set "EXPORT_CAPTURE=%~dp0export.txt"
if not "%~1"=="" set "EXPORT_CAPTURE=%~f1"
where py >nul 2>nul
if errorlevel 1 goto TryPython
py -3 "%~dp0convert_export.py" "%EXPORT_CAPTURE%"
goto Done
:TryPython
python "%~dp0convert_export.py" "%EXPORT_CAPTURE%"
:Done
set "EXPORT_RESULT=%errorlevel%"
echo.
pause
exit /b %EXPORT_RESULT%
