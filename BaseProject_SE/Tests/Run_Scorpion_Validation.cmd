@echo off
setlocal
if not defined VCINSTALLDIR (
    call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
    if errorlevel 1 exit /b 1
)
cd /d "%~dp0"
if not exist "Validation-Scorpion" mkdir "Validation-Scorpion"
cd "Validation-Scorpion"
if /I "%~1"=="render-only" goto render
cl /nologo /EHsc /std:c++14 /utf-8 /DNOMINMAX /Zs /I..\..\SimpleGame ..\..\SimpleGame\SpriteWorldRenderer.cpp ..\..\SimpleGame\GameMonitor.cpp ..\..\SimpleGame\WorldScene.cpp ..\..\SimpleGame\SaveSystem.cpp
if errorlevel 1 exit /b 1
cl /nologo /EHsc /std:c++14 /utf-8 /DNOMINMAX /I..\..\SimpleGame ..\EnvironmentMeshTests.cpp ..\..\SimpleGame\EnvironmentMesh.cpp ..\..\SimpleGame\EnvironmentMaterials.cpp ..\..\SimpleGame\Profiler.cpp /Fe:EnvironmentMeshTests.exe
if errorlevel 1 exit /b 1
EnvironmentMeshTests.exe --scorpion
if errorlevel 1 exit /b 1
cl /nologo /EHsc /std:c++14 /utf-8 /DNOMINMAX /I..\..\SimpleGame ..\HumanEcosystemTests.cpp ..\..\SimpleGame\InfiniteWorldManager.cpp ..\..\SimpleGame\HumanNPC.cpp ..\..\SimpleGame\StatComponent.cpp ..\..\SimpleGame\HarvestableObject.cpp ..\..\SimpleGame\TimeWeatherManager.cpp ..\..\SimpleGame\SceneGraph.cpp ..\..\SimpleGame\NeckActionComponent.cpp ..\..\SimpleGame\Profiler.cpp /Fe:HumanEcosystemTests.exe
if errorlevel 1 exit /b 1
HumanEcosystemTests.exe
if errorlevel 1 exit /b 1
echo PASS: scorpion spawn, attack, death and unload/reload persistence.
:render
cl /nologo /EHsc /std:c++14 /utf-8 /DNOMINMAX /DGLEW_STATIC /I..\..\SimpleGame ..\EnvironmentMaterialRenderTests.cpp ..\..\SimpleGame\Environment3D.cpp ..\..\SimpleGame\EnvironmentMesh.cpp ..\..\SimpleGame\EnvironmentMaterials.cpp ..\..\SimpleGame\SkeletalAnimation.cpp ..\..\SimpleGame\SceneGraph.cpp ..\..\SimpleGame\Profiler.cpp InfiniteWorldManager.obj HumanNPC.obj StatComponent.obj HarvestableObject.obj TimeWeatherManager.obj NeckActionComponent.obj /Fe:EnvironmentMaterialRenderTests.exe /link /LIBPATH:..\..\SimpleGame\Dependencies\x64 glew32s.lib opengl32.lib user32.lib gdi32.lib
if errorlevel 1 exit /b 1
if not exist "Assets\Models\Environment_v2" mkdir "Assets\Models\Environment_v2"
copy /y "..\..\SimpleGame\Assets\Models\Environment_v2\*.sgmesh" "Assets\Models\Environment_v2\" >nul
if errorlevel 1 exit /b 1
copy /y "..\..\SimpleGame\Assets\Models\Environment_v2\*.sgmat" "Assets\Models\Environment_v2\" >nul
if errorlevel 1 exit /b 1
copy /y "..\..\SimpleGame\Assets\Models\Environment_v2\*.png" "Assets\Models\Environment_v2\" >nul
if errorlevel 1 exit /b 1
if not exist "..\..\Art\Blender\Scorpion\Runtime" mkdir "..\..\Art\Blender\Scorpion\Runtime"
EnvironmentMaterialRenderTests.exe --scorpion
exit /b %errorlevel%
