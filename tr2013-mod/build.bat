@echo off
rem Builds out\binkw32.dll (32-bit) with MSVC.
setlocal
cd /d "%~dp0"
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
if not defined VSDIR (echo Visual Studio not found & exit /b 1)
call "%VSDIR%\VC\Auxiliary\Build\vcvars32.bat" >nul || exit /b 1

if not exist out\obj mkdir out\obj
cl /nologo /LD /O2 /MT /EHsc /std:c++17 /W3 /DUNICODE /D_UNICODE /DNOMINMAX ^
   /I third_party\imgui ^
   src\*.cpp third_party\imgui\imgui.cpp third_party\imgui\imgui_draw.cpp ^
   third_party\imgui\imgui_tables.cpp third_party\imgui\imgui_widgets.cpp ^
   third_party\imgui\imgui_impl_dx11.cpp third_party\imgui\imgui_impl_win32.cpp ^
   /Fo:out\obj\ /Fe:out\binkw32.dll ^
   /link /DEF:src\binkw32.def d3d11.lib dxgi.lib user32.lib kernel32.lib d3dcompiler.lib || exit /b 1
del out\binkw32.exp out\binkw32.lib 2>nul
echo Built out\binkw32.dll
