@echo off
setlocal enabledelayedexpansion

rem ---------------------------------------------------------------------------
rem  CtrlDeploy build script (relative paths only)
rem
rem  Requirements:
rem    - Visual Studio 2022 (or Build Tools) with the x86 C++ toolchain
rem    - YRpp headers (from the Phobos repository)
rem
rem  Usage:
rem    build\build.bat
rem
rem  YRpp headers are searched in this order:
rem    1) %YRPP_DIR% (environment variable; may be relative or absolute)
rem    2) <project>\YRpp
rem    3) <project>\deps\YRpp
rem    4) <project>\..\_tmp\gh\Phobos-YRpp  (workspace reference headers)
rem  The script changes into the project root, so relative paths work
rem  regardless of the caller's current directory.
rem ---------------------------------------------------------------------------

set "SCRIPT_DIR=%~dp0"
for %%I in ("%SCRIPT_DIR%..") do set "ROOT=%%~fI"
pushd "%ROOT%" || (echo ROOT_NOT_FOUND & exit /b 1)

if not "%YRPP_DIR%"=="" goto :have_yrpp
set "YRPP_DIR=YRpp"
if exist "%YRPP_DIR%\YRpp.h" goto :have_yrpp
set "YRPP_DIR=deps\YRpp"
if exist "%YRPP_DIR%\YRpp.h" goto :have_yrpp
set "YRPP_DIR=..\_tmp\gh\Phobos-YRpp"
if exist "%YRPP_DIR%\YRpp.h" goto :have_yrpp
echo YRPP_NOT_FOUND: set YRPP_DIR to the YRpp folder and try again.
popd
exit /b 1

:have_yrpp
if not exist "%YRPP_DIR%\YRpp.h" (
  echo YRPP_NOT_FOUND: "%YRPP_DIR%\YRpp.h"
  popd
  exit /b 1
)

if "%VCVARS%"=="" (
  set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
  if exist "!VSWHERE!" (
    for /f "usebackq tokens=*" %%i in (`"!VSWHERE!" -latest -products * -property installationPath`) do (
      if exist "%%i\VC\Auxiliary\Build\vcvarsall.bat" set "VCVARS=%%i\VC\Auxiliary\Build\vcvarsall.bat"
    )
  )
)
if "%VCVARS%"=="" (
  echo VCVARS_NOT_FOUND: install Visual Studio 2022 Build Tools with the C++ x86 workload,
  echo or set VCVARS to the full path of vcvarsall.bat
  popd
  exit /b 1
)

call "%VCVARS%" x86 >nul
if errorlevel 1 (echo VCVARS_FAILED & popd & exit /b 1)

set "OBJ=build\obj"
if not exist "%OBJ%" mkdir "%OBJ%"

set "SOURCES=src\Core\Log.cpp src\Core\Frame.cpp src\Core\Plugin.cpp src\Config\DeployKey.cpp src\Config\SwitchConfig.cpp src\Game\GameApi.cpp src\Game\GameWindow.cpp src\Features\Deploy\DeployIntent.cpp src\Features\Deploy\UndeployWatch.cpp src\Features\Deploy\AutoDeploy.cpp src\Features\Deploy\DeployTarget.cpp src\Features\Preview\DeployPreview.cpp src\Hooks\ConfigHooks.cpp src\Hooks\RuntimeHooks.cpp"

for %%S in (%SOURCES%) do (
  cl /c /nologo /W3 /O2 /MT /GR- /GS- /Oy- /EHs-c- /std:c++20 /utf-8 ^
     /D SYR_VER=2 /D HAS_EXCEPTIONS=0 /D NOMINMAX /D _CRT_SECURE_NO_WARNINGS ^
     /D _WIN32_WINNT=0x0601 ^
     /I "src" /I "%YRPP_DIR%" ^
     /Fo"%OBJ%\%%~nS.obj" ^
     "%%S"
  if errorlevel 1 (echo COMPILE_FAILED: %%S & popd & exit /b 1)
)

link /DLL /NOLOGO /MACHINE:X86 /SUBSYSTEM:WINDOWS ^
     /OUT:"build\CtrlDeploy.dll" ^
     "%OBJ%\*.obj" ^
     kernel32.lib user32.lib
if errorlevel 1 (echo LINK_FAILED & popd & exit /b 1)

echo BUILD_OK
popd
exit /b 0
