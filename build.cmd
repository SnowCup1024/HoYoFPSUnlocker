@echo off
setlocal
cd /d "%~dp0"
if /i "%~1"=="temp" goto temp
if /i "%~1"=="clean" goto clean
if not "%~1"=="" if /i not "%~1"=="test" exit /b 2
set "OBJ=build\obj"
if /i "%~1"=="test" set "OBJ=build\tests"
python packaging\build_workspace.py prepare || exit /b 1
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSPATH=%%i"
if not defined VSPATH exit /b 1
call "%VSPATH%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
set "FLAGS=/nologo /std:c++20 /O1 /GL /Gw /MT /EHsc /utf-8 /W4 /DUNICODE /D_UNICODE /D_WIN32_WINNT=0x0A00"
rem Use Windows UCRT while retaining the static C++ and compiler runtime.
set "LINKFLAGS=/LTCG /OPT:REF,ICF /NODEFAULTLIB:libucrt.lib ucrt.lib"
set "WINLIBS=user32.lib gdi32.lib gdiplus.lib shell32.lib ole32.lib advapi32.lib comctl32.lib windowsapp.lib"
if /i "%~1"=="test" (
    set "FLAGS=%FLAGS:/GL=%"
    set "LINKFLAGS=%LINKFLAGS:/LTCG=%"
)
pushd src\resources || exit /b 1
rc /nologo /fo ..\..\%OBJ%\licenses.res licenses.rc || exit /b 1
popd
pushd src\ui || exit /b 1
rc /nologo /fo ..\..\%OBJ%\settings.res settings.rc || exit /b 1
popd
pushd "%OBJ%" || exit /b 1
set "SRC=..\..\src"
cl %FLAGS% /MP3 /c %SRC%\ui\*.cpp || exit /b 1
lib /nologo /OUT:settings.lib actions.obj appearance.obj events.obj framerate.obj layout.obj painting.obj profiles.obj review.obj view.obj window.obj || exit /b 1
if /i "%~1"=="test" (
    cl %FLAGS% ..\..\tests\offline_test.cpp settings.lib licenses.res settings.res /link %LINKFLAGS% /SUBSYSTEM:CONSOLE /MANIFEST:EMBED /OUT:offline.exe %WINLIBS% || exit /b 1
    offline.exe || exit /b 1
    popd
    exit /b 0
)
cl %FLAGS% /LD %SRC%\fps\genshin.cpp licenses.res /link %LINKFLAGS% /IMPLIB:genshin.lib /OUT:..\package\GenshinImpact.FPSUnlocker.dll user32.lib || exit /b 1
cl %FLAGS% /LD %SRC%\fps\petit.cpp licenses.res /link %LINKFLAGS% /IMPLIB:petit.lib /OUT:..\package\PetitPlanet.FPSUnlocker.dll || exit /b 1
cl %FLAGS% /c %SRC%\app\app.cpp || exit /b 1
cl /nologo app.obj settings.lib licenses.res settings.res /link %LINKFLAGS% /SUBSYSTEM:WINDOWS /MANIFEST:EMBED /OUT:..\package\HoYoFPSUnlocker.exe %WINLIBS% || exit /b 1
popd
python "%~dp0packaging\package_zip.py"
exit /b %errorlevel%

:temp
python packaging\build_workspace.py temp
exit /b %errorlevel%

:clean
python packaging\build_workspace.py clean
exit /b %errorlevel%
