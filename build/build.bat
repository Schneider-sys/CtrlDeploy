@echo off
setlocal
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" x86 >nul
if errorlevel 1 (echo VCVARS_FAILED & exit /b 1)

set YRPP=D:\\Toos\\DSH_Works\\phobos-0.5-alpha2\\YRpp
set OUT=%~dp0

cl /c /nologo /W3 /O2 /MT /GR- /GS- /Oy- /EHs-c- /std:c++20 /utf-8 ^
   /D SYR_VER=2 /D HAS_EXCEPTIONS=0 /D NOMINMAX /D _CRT_SECURE_NO_WARNINGS ^
   /D _WIN32_WINNT=0x0601 ^
   /I "%YRPP%" ^
   /Fo"%OUT%CtrlDeploy.obj" ^
   "%OUT%..\src\CtrlDeploy.cpp"
if errorlevel 1 (echo COMPILE_FAILED & exit /b 1)

link /DLL /NOLOGO /MACHINE:X86 /SUBSYSTEM:WINDOWS ^
     /OUT:"%OUT%CtrlDeploy.dll" ^
     "%OUT%CtrlDeploy.obj" ^
     kernel32.lib user32.lib
if errorlevel 1 (echo LINK_FAILED & exit /b 1)

echo BUILD_OK
