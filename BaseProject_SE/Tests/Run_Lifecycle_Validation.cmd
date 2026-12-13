@echo off
setlocal EnableDelayedExpansion
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
cd /d "%~dp0"
if not exist "Validation-20261024" mkdir "Validation-20261024"
cd "Validation-20261024"
set COMMON_SOURCES=SaveSystem GameManager TimeWeatherManager WorldManager SceneGraph WorldScene FirstLevel InfiniteWorldManager HumanNPC StatComponent HarvestableObject TutorialWorld Profiler GiraffeController NeckActionComponent DayNightShadowController
set COMMON_OBJECTS=SaveSystem.obj GameManager.obj TimeWeatherManager.obj WorldManager.obj SceneGraph.obj WorldScene.obj FirstLevel.obj InfiniteWorldManager.obj HumanNPC.obj StatComponent.obj HarvestableObject.obj TutorialWorld.obj Profiler.obj GiraffeController.obj NeckActionComponent.obj DayNightShadowController.obj
for %%S in (%COMMON_SOURCES%) do (
    cl /nologo /EHsc /std:c++14 /utf-8 /DNOMINMAX /Zi /Od /I..\..\SimpleGame /c "..\..\SimpleGame\%%S.cpp"
    if errorlevel 1 exit /b 1
)
set FAILED=0
set SUITES=InventoryEquipmentTests TreeDropTests SurvivalContentTests CraftingTests SurvivalTests TemperatureTests AnimalNPCTests FrameworkTests HomeBaseTests SaveGameTests InfiniteWorldTests StartingTutorialTests FruitHarvestTests SceneGraphTests SurvivalStartTests FireSurvivalTests CampfireCookingTests GrizzlyBossTests GrizzlyAnimationTests
if not "%~1"=="" if /I not "%~1"=="build-only" set SUITES=%*
for %%T in (%SUITES%) do (
    cl /nologo /EHsc /std:c++14 /utf-8 /DNOMINMAX /Zi /Od /I..\..\SimpleGame "..\%%T.cpp" %COMMON_OBJECTS% /Fe:%%T.exe
    if errorlevel 1 exit /b 1
    if /I "%~1"=="build-only" (
        echo BUILT %%T
    ) else (
    echo RUN %%T
    %%T.exe >%%T.log 2>&1
    set TEST_EXIT=!errorlevel!
    type %%T.log
    findstr /c:"was blocked" %%T.log >nul
    if not errorlevel 1 (
        echo BLOCKED %%T
        exit /b 2
    )
    findstr /c:"Assertion failed" %%T.log >nul
    if not errorlevel 1 (
        echo FAIL %%T assertion
        exit /b 1
    )
    if not "!TEST_EXIT!"=="0" (
        echo FAIL %%T
        set FAILED=1
    ) else (
        echo PASS %%T
    )
    )
)
exit /b %FAILED%
