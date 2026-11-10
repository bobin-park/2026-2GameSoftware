# GLFW 3.4

Official source: https://github.com/glfw/glfw/releases/tag/3.4
Archive SHA256: a133ddc3d3c66143eba9035621db8e0bcf34dba1ee9514a9e23e96afd39fd57a.
The complete upstream source, headers, CMake files and zlib/libpng license are in glfw-3.4/.
No upstream source has been modified. No submodule or network download is needed when building.

GLFW.targets compiles the official common, null-backend and Win32 sources directly as C,
with _GLFW_WIN32, no PCH, and configuration/platform-specific object paths. The objects are
linked statically into SimpleGame: no GLFW DLL or external CMake installation is required.
Debug/Release and Win32/x64 inherit the application's matching MSVC runtime.
This game's supported platform remains Windows/Visual Studio 2022 v143 + Windows SDK.
Upstream cross-platform source availability does not make the Win32 game Linux/macOS compatible.
