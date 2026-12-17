@echo off
setlocal
if not defined C8JH_VS_ROOT set "C8JH_VS_ROOT=G:\VisualStudio\VisualStudioCommunity2022"
if not defined C8JH_DEPS_ROOT set "C8JH_DEPS_ROOT=G:\IndustrialSoftware\C8JHVirtualLab"
if not defined C8JH_QT_ROOT set "C8JH_QT_ROOT=%C8JH_DEPS_ROOT%\qt"
if not defined C8JH_BUILD_ROOT set "C8JH_BUILD_ROOT=%C8JH_DEPS_ROOT%\build"
if not exist "%C8JH_DEPS_ROOT%\temp" mkdir "%C8JH_DEPS_ROOT%\temp"
set "TEMP=%C8JH_DEPS_ROOT%\temp"
set "TMP=%TEMP%"
rem Match the encoding Ninja reads for localized MSVC include diagnostics.
for /f "tokens=2 delims=:" %%P in ('chcp') do set "C8JH_PREVIOUS_CP=%%P"
chcp 65001 >nul
pushd "%~dp0.."
call :build %*
set "C8JH_BUILD_RESULT=%errorlevel%"
popd
if defined C8JH_PREVIOUS_CP chcp %C8JH_PREVIOUS_CP% >nul
exit /b %C8JH_BUILD_RESULT%

:build
call "%C8JH_VS_ROOT%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
set "C8JH_CMAKE_TOOLS=%C8JH_VS_ROOT%\Common7\IDE\CommonExtensions\Microsoft\CMake"
set "PATH=%C8JH_CMAKE_TOOLS%\CMake\bin;%C8JH_CMAKE_TOOLS%\Ninja;%C8JH_QT_ROOT%\bin;%PATH%"
cmake --preset windows-x64 %*
if errorlevel 1 exit /b 1
cmake --build --preset windows-x64
if errorlevel 1 exit /b 1
ctest --preset windows-x64
exit /b %errorlevel%

