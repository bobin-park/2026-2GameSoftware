# Existing GLEW runtime deployment

runtime/x64 and runtime/Win32 contain the existing project's corresponding glew32.dll,
copied from its Release deployment directories. Headers and import libraries remain in
SimpleGame/Dependencies and Dependencies/x64. The copyright/license text from the bundled
GLEW header is included in LICENSE-header.txt. This migration does not upgrade GLEW.
The project copies the correct DLL from this version-controlled directory after Build,
instead of depending on a pre-existing Debug/Release output folder or a machine PATH.
