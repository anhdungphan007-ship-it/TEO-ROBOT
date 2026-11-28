@echo off
setlocal
cd /d "%~dp0"
set "TEO_FOUND_PY="
where py.exe >nul 2>nul
if not errorlevel 1 (
  py -3 -c "import sys;sys.exit(0 if sys.version_info >= (3,9) else 1)" >nul 2>nul
  if not errorlevel 1 (
    py -3 scripts\asus_bridge.py
    goto end
  )
)
for /f "delims=" %%P in ('where python.exe 2^>nul') do call :try_python "%%P"
for %%P in (
  "%USERPROFILE%\.platformio\penv\Scripts\python.exe"
  "%LOCALAPPDATA%\Programs\Python\Python39\python.exe"
  "C:\Python39\python.exe"
  "C:\Python310\python.exe"
  "C:\Python311\python.exe"
  "C:\Python312\python.exe"
  "C:\Python313\python.exe"
) do call :try_python "%%~P"
for %%R in ("%LOCALAPPDATA%\Programs\Python" "%LOCALAPPDATA%\Python" "%ProgramFiles%" "%ProgramFiles(x86)%") do (
  if exist "%%~R" for /d %%P in ("%%~R\Python*" "%%~R\pythoncore-*") do call :try_python "%%~P\python.exe"
)
for %%R in (
  "%USERPROFILE%\.espressif\python_env"
  "%LOCALAPPDATA%\Espressif\python_env"
  "C:\Espressif\python_env"
  "D:\Espressif\python_env"
  "F:\Espressif\python_env"
  "D:\APK-Build\Espressif\python_env"
  "D:\APK-Build\ESP32-Build\python_env"
  "F:\APK-Build\Espressif\python_env"
  "F:\APK-Build\ESP32-Build\python_env"
) do (
  if exist "%%~R" for /d %%P in ("%%~R\*") do call :try_python "%%~P\Scripts\python.exe"
)
if defined TEO_FOUND_PY (
  echo Found an existing Python. Starting the local ASUS helper...
  "%TEO_FOUND_PY%" scripts\asus_bridge.py
  goto end
)
echo.
echo No working Python 3.9+ found in PATH or the usual Python/Espressif locations.
echo No installer was run. ESP32 Flash has not been changed.
echo If Python or ESP-IDF is installed elsewhere, provide its installation folder.
goto end

:try_python
if defined TEO_FOUND_PY exit /b
if not exist "%~1" exit /b
rem Skip Microsoft Store execution aliases; do not launch Store.
if /I "%~dp1"=="%LOCALAPPDATA%\Microsoft\WindowsApps\" exit /b
"%~1" -c "import sys;sys.exit(0 if sys.version_info >= (3,9) else 1)" >nul 2>nul
if errorlevel 1 exit /b
set "TEO_FOUND_PY=%~1"
exit /b

:end
pause
endlocal
