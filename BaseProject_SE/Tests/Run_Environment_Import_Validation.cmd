@echo off
setlocal
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
cl /nologo /EHsc /std:c++14 /utf-8 /DNOMINMAX /Zs /I"%~dp0..\SimpleGame" "%~dp0..\SimpleGame\Environment3D.cpp" "%~dp0..\SimpleGame\EnvironmentMesh.cpp" "%~dp0..\SimpleGame\EnvironmentMaterials.cpp" "%~dp0..\SimpleGame\Profiler.cpp" "%~dp0..\SimpleGame\SpriteWorldRenderer.cpp"
if errorlevel 1 exit /b 1
cd /d "%~dp0"
if not exist "Validation-EnvironmentImport" mkdir "Validation-EnvironmentImport"
cd "Validation-EnvironmentImport"
cl /nologo /EHsc /std:c++14 /utf-8 /DNOMINMAX /Zi /Od /I..\..\SimpleGame ..\EnvironmentMeshTests.cpp ..\..\SimpleGame\EnvironmentMesh.cpp ..\..\SimpleGame\EnvironmentMaterials.cpp ..\..\SimpleGame\Profiler.cpp /Fe:EnvironmentMeshTests.exe
if errorlevel 1 exit /b 1
cl /nologo /EHsc /std:c++14 /utf-8 /DNOMINMAX /Zi /Od /I..\..\SimpleGame ..\Environment3DTests.cpp /Fe:Environment3DTests.exe
if errorlevel 1 exit /b 1
if /I "%~1"=="build-only" exit /b 0
if /I "%~1"=="gatherables-only" (
    EnvironmentMeshTests.exe --gatherables ..\..\SimpleGame\Assets\Models\Gatherables_v1\plant-fiber.sgmesh ..\..\SimpleGame\Assets\Models\Gatherables_v1\clay.sgmesh ..\..\SimpleGame\Assets\Models\Gatherables_v1\mushroom.sgmesh
    exit /b
)
EnvironmentMeshTests.exe ..\..\SimpleGame\Assets\Models\Environment_v1\broadleaf.sgmesh ..\..\SimpleGame\Assets\Models\Environment_v1\moss_rock.sgmesh ..\..\SimpleGame\Assets\Models\Environment_v2\broadleaf.sgmesh ..\..\SimpleGame\Assets\Models\Environment_v2\moss_rock.sgmesh >EnvironmentMeshTests.log 2>&1
set MESH_EXIT=%errorlevel%
type EnvironmentMeshTests.log
if not "%MESH_EXIT%"=="0" exit /b 1
findstr /b /c:"PASS:" EnvironmentMeshTests.log >nul
if errorlevel 1 exit /b 1
Environment3DTests.exe >Environment3DTests.log 2>&1
set BOUNDARY_EXIT=%errorlevel%
type Environment3DTests.log
if not "%BOUNDARY_EXIT%"=="0" exit /b 1
findstr /b /c:"PASS:" Environment3DTests.log >nul
exit /b %errorlevel%
