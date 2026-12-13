@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
cl /nologo /EHsc /std:c++14 /utf-8 /DNOMINMAX /I..\..\SimpleGame MakeNaturalWatch.cpp SaveSystem.obj GameManager.obj TimeWeatherManager.obj WorldManager.obj SceneGraph.obj WorldScene.obj FirstLevel.obj InfiniteWorldManager.obj HumanNPC.obj StatComponent.obj HarvestableObject.obj TutorialWorld.obj Profiler.obj GiraffeController.obj NeckActionComponent.obj DayNightShadowController.obj /Fe:MakeNaturalWatch.exe
if errorlevel 1 exit /b 1
MakeNaturalWatch.exe > watch-gen.log 2>&1




