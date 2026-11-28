@echo off
setlocal
cd /d "%~dp0"
where py >nul 2>nul
if not errorlevel 1 (
  py -3 scripts\asus_bridge.py
  goto end
)
where python >nul 2>nul
if not errorlevel 1 (
  python scripts\asus_bridge.py
  goto end
)
echo Python is not on PATH. Checking existing Espressif environments only...
for %%D in ("C:\Espressif\python_env" "F:\Espressif\python_env" "F:\APK-Build\Espressif\python_env" "F:\APK-Build\ESP32-Build\python_env") do (
  if exist "%%~D" for /d %%P in ("%%~D\idf*") do (
    if exist "%%~P\Scripts\python.exe" (
      "%%~P\Scripts\python.exe" scripts\asus_bridge.py
      goto end
    )
  )
)
echo No existing Python found. Nothing installed or changed.
:end
pause
endlocal
