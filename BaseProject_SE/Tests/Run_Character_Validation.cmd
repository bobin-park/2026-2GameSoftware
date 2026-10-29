@echo off
setlocal
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
cd /d "%~dp0"
if not exist "Validation-Character" mkdir "Validation-Character"
cd "Validation-Character"
cl /nologo /EHsc /std:c++14 /utf-8 /DNOMINMAX /Zi /Od /I..\..\SimpleGame ..\CharacterModelTests.cpp ..\..\SimpleGame\CharacterModel.cpp ..\..\SimpleGame\CharacterExpression.cpp ..\..\SimpleGame\CharacterPoseIK.cpp ..\..\SimpleGame\NeckActionComponent.cpp ..\..\SimpleGame\SkeletalAnimation.cpp ..\..\SimpleGame\EnvironmentMesh.cpp ..\..\SimpleGame\SceneGraph.cpp ..\..\SimpleGame\Profiler.cpp /Fe:CharacterModelTests.exe
if errorlevel 1 exit /b 1
CharacterModelTests.exe
exit /b %errorlevel%
