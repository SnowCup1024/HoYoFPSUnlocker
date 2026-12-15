@echo off
setlocal
cd /d "%~dp0"
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSPATH=%%i"
if not defined VSPATH exit /b 1
call "%VSPATH%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
if not exist build mkdir build
if not exist build\package mkdir build\package
set "FLAGS=/nologo /std:c++20 /O2 /MT /EHsc /utf-8 /W4 /DUNICODE /D_UNICODE /D_WIN32_WINNT=0x0A00"
pushd src
rc /nologo /fo ..\build\licenses.res licenses.rc || exit /b 1
rc /nologo /fo ..\build\settings.res settings.rc || exit /b 1
popd
pushd build
cl %FLAGS% /LD ..\src\genshin.cpp licenses.res /link /IMPLIB:genshin.lib /OUT:package\GenshinImpact.FPSUnlocker.dll user32.lib || exit /b 1
cl %FLAGS% /LD ..\src\petit.cpp licenses.res /link /IMPLIB:petit.lib /OUT:package\PetitPlanet.FPSUnlocker.dll || exit /b 1
cl %FLAGS% ..\src\app.cpp licenses.res settings.res /link /SUBSYSTEM:WINDOWS /MANIFEST:EMBED /OUT:package\HoYoFPSUnlocker.exe user32.lib gdi32.lib gdiplus.lib shell32.lib ole32.lib advapi32.lib comctl32.lib windowsapp.lib || exit /b 1
if /i "%~1"=="test" (
    cl %FLAGS% ..\tests\offline_test.cpp licenses.res settings.res /link /SUBSYSTEM:CONSOLE /OUT:offline.exe user32.lib gdi32.lib gdiplus.lib shell32.lib ole32.lib advapi32.lib comctl32.lib windowsapp.lib || exit /b 1
    offline.exe "package\HoYoFPSUnlocker.exe" || exit /b 1
)
popd
python "%~dp0packaging\package_zip.py"
exit /b %errorlevel%
