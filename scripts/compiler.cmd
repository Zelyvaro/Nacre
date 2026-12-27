@echo off
rem Compile dist\Nacre-Setup.exe : installateur et interface, un seul fichier.
setlocal
cd /d "%~dp0.."
if not defined VSCMD_VER for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do call "%%i\VC\Auxiliary\Build\vcvars64.bat" >nul
if not exist obj mkdir obj
if not exist dist mkdir dist
rc /nologo /fo obj\nacre.res res\nacre.rc || exit /b 1
cl /nologo /MP /std:c++20 /utf-8 /EHsc /O1 /GL /Gy /MT /W3 /DUNICODE /D_UNICODE /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /Foobj\ src\*.cpp obj\nacre.res /Fe:dist\Nacre-Setup.exe /link /LTCG /OPT:REF /OPT:ICF /SUBSYSTEM:WINDOWS /DYNAMICBASE /NXCOMPAT /MANIFEST:NO ^
 user32.lib gdi32.lib shell32.lib ole32.lib oleaut32.lib advapi32.lib d2d1.lib dwrite.lib windowscodecs.lib dwmapi.lib shlwapi.lib propsys.lib iphlpapi.lib winhttp.lib bcrypt.lib powrprof.lib msimg32.lib normaliz.lib runtimeobject.lib uuid.lib version.lib setupapi.lib winmm.lib || exit /b 1
echo compile
