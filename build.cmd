@echo off
setlocal
cd /d "%~dp0"
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" (
  for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSHOME=%%i"
)
if exist "%VSHOME%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" set "PATH=%VSHOME%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%PATH%"
cmake -S . -B build -A x64 || goto fail
cmake --build build --config Release --parallel 1 -- /nr:false || goto fail
ctest --test-dir build -C Release --output-on-failure || goto fail
echo Ready: build\Release\Metro.exe
if /i not "%~1"=="quiet" pause
exit /b 0
:fail
echo Check Visual Studio C++ Desktop and CMake components.
if /i not "%~1"=="quiet" pause
exit /b 1
