@echo off
setlocal EnableExtensions

set "ROOT=%~dp0"
set "KANADE_PY="

if exist "%ROOT%.venv\Scripts\python.exe" (
    "%ROOT%.venv\Scripts\python.exe" --version >nul 2>&1
    if not errorlevel 1 set "KANADE_PY=%ROOT%.venv\Scripts\python.exe"
)

if not defined KANADE_PY if defined LOCALAPPDATA (
    if exist "%LOCALAPPDATA%\Python\bin\python.exe" (
        "%LOCALAPPDATA%\Python\bin\python.exe" --version >nul 2>&1
        if not errorlevel 1 set "KANADE_PY=%LOCALAPPDATA%\Python\bin\python.exe"
    )
)

if not defined KANADE_PY (
    for /f "delims=" %%P in ('where python 2^>nul') do (
        if not defined KANADE_PY (
            echo %%P | findstr /i "Microsoft\\WindowsApps" >nul
            if errorlevel 1 (
                "%%P" --version >nul 2>&1
                if not errorlevel 1 set "KANADE_PY=%%P"
            )
        )
    )
)

if not defined KANADE_PY goto :fallback

"%KANADE_PY%" "%ROOT%tools\check.py" %*
exit /b %ERRORLEVEL%

:fallback
echo [sandbox-fallback] Python is inaccessible in this sandbox ^(home directory blocked or WindowsApps stub^).
echo [sandbox-fallback] Running direct g++ fallback for 12 C++ Unity suites; re-run check.cmd unsandboxed for full CI checks.
powershell -NoProfile -ExecutionPolicy Bypass -File "%ROOT%tools\test_native_gpp.ps1"
exit /b %ERRORLEVEL%
