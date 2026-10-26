@echo off
setlocal
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
cd /d "%~dp0"
if not exist "Validation-EnvironmentMaterialGL" mkdir "Validation-EnvironmentMaterialGL"
cd "Validation-EnvironmentMaterialGL"
cl /nologo /EHsc /std:c++14 /utf-8 /DNOMINMAX /DGLEW_STATIC /Zi /Od /I..\..\SimpleGame ..\EnvironmentMaterialRenderTests.cpp ..\..\SimpleGame\Environment3D.cpp ..\..\SimpleGame\EnvironmentMesh.cpp ..\..\SimpleGame\EnvironmentMaterials.cpp ..\..\SimpleGame\SkeletalAnimation.cpp ..\..\SimpleGame\SceneGraph.cpp ..\..\SimpleGame\Profiler.cpp /Fe:EnvironmentMaterialRenderTests.exe /link /LIBPATH:..\..\SimpleGame\Dependencies\x64 glew32s.lib opengl32.lib user32.lib gdi32.lib
if errorlevel 1 exit /b 1
if /I "%~1"=="build-only" exit /b 0
if not exist "Assets\Models\Environment_v1" mkdir "Assets\Models\Environment_v1"
if not exist "Assets\Models\Environment_v2" mkdir "Assets\Models\Environment_v2"
copy /y "..\..\SimpleGame\Assets\Models\Environment_v1\*.sgmesh" "Assets\Models\Environment_v1\" >nul
if errorlevel 1 exit /b 1
copy /y "..\..\SimpleGame\Assets\Models\Environment_v2\*.sgmesh" "Assets\Models\Environment_v2\" >nul
if errorlevel 1 exit /b 1
copy /y "..\..\SimpleGame\Assets\Models\Environment_v2\*.sgmat" "Assets\Models\Environment_v2\" >nul
if errorlevel 1 exit /b 1
copy /y "..\..\SimpleGame\Assets\Models\Environment_v2\*.png" "Assets\Models\Environment_v2\" >nul
if errorlevel 1 exit /b 1
if not exist "..\..\Art\Blender\MaterialPilot_v03\Renders" mkdir "..\..\Art\Blender\MaterialPilot_v03\Renders"
if not exist "Assets\Models\Environment_Skin_v1" mkdir "Assets\Models\Environment_Skin_v1"
copy /y "..\..\SimpleGame\Assets\Models\Environment_Skin_v1\*.sgskin" "Assets\Models\Environment_Skin_v1\" >nul
if errorlevel 1 exit /b 1
if not exist "..\..\Art\Blender\SkeletonImport_v01\Renders" mkdir "..\..\Art\Blender\SkeletonImport_v01\Renders"
EnvironmentMaterialRenderTests.exe >EnvironmentMaterialRenderTests.log 2>&1
set TEST_EXIT=%errorlevel%
type EnvironmentMaterialRenderTests.log
if not "%TEST_EXIT%"=="0" exit /b 1
findstr /b /c:"PASS:" EnvironmentMaterialRenderTests.log >nul
exit /b %errorlevel%
