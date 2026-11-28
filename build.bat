@echo off
setlocal
cd /d "%~dp0"

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -property installationPath`) do set "VSDIR=%%i"
if not defined VSDIR (
  echo Visual Studio with C++ tools not found.
  exit /b 1
)
call "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat" >nul

if not exist build mkdir build
set IMGUI=external\imgui

cl /nologo /std:c++17 /O2 /GL /MT /EHsc /utf-8 /W3 /DNDEBUG /D_CRT_SECURE_NO_WARNINGS ^
  /I%IMGUI% /I%IMGUI%\backends ^
  src\main.cpp src\app.cpp src\sys.cpp ^
  %IMGUI%\imgui.cpp %IMGUI%\imgui_draw.cpp %IMGUI%\imgui_tables.cpp %IMGUI%\imgui_widgets.cpp ^
  %IMGUI%\backends\imgui_impl_win32.cpp %IMGUI%\backends\imgui_impl_dx11.cpp ^
  /Fobuild\ /Fe:build\AVXTweaker.exe ^
  /link /LTCG /SUBSYSTEM:WINDOWS d3d11.lib dxgi.lib d3dcompiler.lib dwmapi.lib shell32.lib user32.lib gdi32.lib advapi32.lib ole32.lib setupapi.lib winhttp.lib iphlpapi.lib windowscodecs.lib
if errorlevel 1 exit /b 1
echo.
echo Built build\AVXTweaker.exe
