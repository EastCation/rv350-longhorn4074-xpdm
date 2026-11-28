@echo off
net session >nul 2>&1
if %errorlevel% neq 0 (
    echo Elevating...
    powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
    exit /b
)
powershell -NoProfile -ExecutionPolicy Bypass -File "F:\Temp\regmode.ps1"
echo.
echo Done. Press any key to close.
pause >nul
