@echo off
setlocal
cd /d "%~dp0"
if not exist "build\Release\Metro.exe" (
    call build.cmd quiet
    if errorlevel 1 (
        pause
        exit /b 1
    )
)
"build\Release\Metro.exe" --demo
