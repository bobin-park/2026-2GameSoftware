@echo off
setlocal
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
cd /d "%~dp0"
if not exist "Validation-Character" mkdir "Validation-Character"
cd "Validation-Character"
cl /nologo /EHsc /std:c++14 /utf-8 /DNOMINMAX /DGLEW_STATIC /Zi /Od /I..\..\SimpleGame ..\CharacterRenderTests.cpp ..\..\SimpleGame\PlayerModelRenderer.cpp ..\..\SimpleGame\CharacterModel.cpp ..\..\SimpleGame\CharacterExpression.cpp ..\..\SimpleGame\CharacterPoseIK.cpp ..\..\SimpleGame\SkeletalAnimation.cpp ..\..\SimpleGame\EnvironmentMesh.cpp ..\..\SimpleGame\SceneGraph.cpp ..\..\SimpleGame\Profiler.cpp /Fe:CharacterRenderTests.exe /link /LIBPATH:..\..\SimpleGame\Dependencies\x64 glew32s.lib opengl32.lib user32.lib gdi32.lib
if errorlevel 1 exit /b 1
if /I "%~1"=="build-only" exit /b 0
if not exist "Assets\Models\Monkey_v1" mkdir "Assets\Models\Monkey_v1"
copy /y "..\..\SimpleGame\Assets\Models\Monkey_v1\*" "Assets\Models\Monkey_v1\" >nul
if errorlevel 1 exit /b 1
if not exist "..\..\Art\Blender\MonkeyRuntime_v01" mkdir "..\..\Art\Blender\MonkeyRuntime_v01"
CharacterRenderTests.exe
exit /b %errorlevel%
