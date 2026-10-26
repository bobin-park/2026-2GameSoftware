@echo off
setlocal
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
cd /d "%~dp0"
if not exist "Validation-Skeletal" mkdir "Validation-Skeletal"
cd "Validation-Skeletal"
cl /nologo /EHsc /std:c++14 /utf-8 /DNOMINMAX /Zi /Od /I..\..\SimpleGame ..\SkeletalAnimationTests.cpp ..\..\SimpleGame\SkeletalAnimation.cpp ..\..\SimpleGame\EnvironmentMesh.cpp ..\..\SimpleGame\SceneGraph.cpp ..\..\SimpleGame\Profiler.cpp /Fe:SkeletalAnimationTests.exe
if errorlevel 1 exit /b 1
if /I "%~1"=="build-only" exit /b 0
SkeletalAnimationTests.exe >SkeletalAnimationTests.log 2>&1
set TEST_EXIT=%errorlevel%
type SkeletalAnimationTests.log
if not "%TEST_EXIT%"=="0" exit /b 1
findstr /b /c:"PASS:" SkeletalAnimationTests.log >nul
exit /b %errorlevel%
