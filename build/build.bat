@echo off
setlocal enabledelayedexpansion

rem ---------------------------------------------------------------------------
rem  CtrlDeploy build script
rem
rem  Requirements:
rem    - Visual Studio 2022 (or Build Tools) with the x86 C++ toolchain
rem    - YRpp headers (taken from the Phobos repo: https://github.com/Phobos-developers/Phobos)
rem
rem  Usage:
rem    set YRPP_DIR=D:\path\to\Phobos\YRpp
rem    build\build.bat
rem
rem  YRPP_DIR defaults to ..\YRpp relative to this script (i.e. a YRpp folder
rem  placed inside the project root, next to src\).
rem ---------------------------------------------------------------------------

set "OUT=%~dp0"
if "%YRPP_DIR%"=="" set "YRPP_DIR=%OUT%..\YRpp"

if not exist "%YRPP_DIR%\YRpp.h" (
  echo YRPP_NOT_FOUND: "%YRPP_DIR%\YRpp.h"
  echo Set YRPP_DIR to the YRpp folder from the Phobos repository and try again.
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
  exit /b 1
)

call "%VCVARS%" x86 >nul
if errorlevel 1 (echo VCVARS_FAILED & exit /b 1)

cl /c /nologo /W3 /O2 /MT /GR- /GS- /Oy- /EHs-c- /std:c++20 /utf-8 ^
   /D SYR_VER=2 /D HAS_EXCEPTIONS=0 /D NOMINMAX /D _CRT_SECURE_NO_WARNINGS ^
   /D _WIN32_WINNT=0x0601 ^
   /I "%YRPP_DIR%" ^
   /Fo"%OUT%CtrlDeploy.obj" ^
   "%OUT%..\src\CtrlDeploy.cpp"
if errorlevel 1 (echo COMPILE_FAILED & exit /b 1)

link /DLL /NOLOGO /MACHINE:X86 /SUBSYSTEM:WINDOWS ^
     /OUT:"%OUT%CtrlDeploy.dll" ^
     "%OUT%CtrlDeploy.obj" ^
     kernel32.lib user32.lib
if errorlevel 1 (echo LINK_FAILED & exit /b 1)

echo BUILD_OK
