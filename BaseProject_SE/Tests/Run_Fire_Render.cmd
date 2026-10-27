@echo off
setlocal
call "%~dp0Run_Environment_Material_Render.cmd"
if errorlevel 1 exit /b 1
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "%~dp0Validation-EnvironmentMaterialGL"
for %%D in (Sprites\Walk Sprites\MonkeyParts Sprites\Home Sprites\Fire Sprites\Grizzly Biomes Biomes\River) do (
    if not exist "Assets\%%D" mkdir "Assets\%%D"
    copy /y "..\..\SimpleGame\Assets\%%D\*.png" "Assets\%%D\" >nul
    if errorlevel 1 exit /b 1
)
copy /y "..\..\SimpleGame\Assets\Sprites\world-atlas-eyes-v5.png" "Assets\Sprites\" >nul
cl /nologo /EHsc /std:c++14 /utf-8 /DNOMINMAX /DGLEW_STATIC /DTEST_FIRE_WORLD /Zi /Od /I..\..\SimpleGame ..\EnvironmentMaterialRenderTests.cpp ..\..\SimpleGame\SpriteWorldRenderer.cpp ..\..\SimpleGame\Environment3D.cpp ..\..\SimpleGame\EnvironmentMesh.cpp ..\..\SimpleGame\EnvironmentMaterials.cpp ..\..\SimpleGame\SkeletalAnimation.cpp ..\..\SimpleGame\SceneGraph.cpp ..\..\SimpleGame\Profiler.cpp ..\..\SimpleGame\GpuProfiler.cpp ..\..\SimpleGame\DayNightShadowController.cpp ..\..\SimpleGame\FirstLevel.cpp ..\..\SimpleGame\TutorialWorld.cpp ..\..\SimpleGame\WorldScene.cpp ..\..\SimpleGame\WorldManager.cpp ..\..\SimpleGame\TimeWeatherManager.cpp ..\..\SimpleGame\InfiniteWorldManager.cpp ..\..\SimpleGame\HumanNPC.cpp ..\..\SimpleGame\HarvestableObject.cpp ..\..\SimpleGame\StatComponent.cpp ..\..\SimpleGame\GiraffeController.cpp ..\..\SimpleGame\NeckActionComponent.cpp /Fe:FireRenderTests.exe /link /LIBPATH:..\..\SimpleGame\Dependencies\x64 glew32s.lib opengl32.lib user32.lib gdi32.lib
if errorlevel 1 exit /b 1
FireRenderTests.exe >FireRenderTests.log 2>&1
set TEST_EXIT=%errorlevel%
type FireRenderTests.log
if not "%TEST_EXIT%"=="0" exit /b 1
findstr /b /c:"PASS: actual sprite/environment fire paths" FireRenderTests.log >nul
exit /b %errorlevel%
