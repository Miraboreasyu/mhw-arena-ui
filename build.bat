@echo off
setlocal enabledelayedexpansion

cd /d "%~dp0"

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" (
    echo [ERROR] vswhere.exe not found.
    exit /b 1
)

for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
    set "VSDIR=%%i"
)
if not defined VSDIR (
    echo [ERROR] Visual Studio C++ x64 build tools not found.
    exit /b 1
)

call "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 (
    echo [ERROR] Failed to initialize vcvars64.
    exit /b 1
)

if not exist "build" mkdir "build"

echo [BUILD] Compiling arena_ui.dll ...
cl.exe /nologo /std:c++17 /O2 /GL /GR- /MT /EHsc /W4 /WX /utf-8 /DUNICODE /D_UNICODE /I"include" ^
    "src\dllmain.cpp" ^
    "src\log.cpp" ^
    "src\hook_engine.cpp" ^
    "src\equip_engine.cpp" ^
    "src\catalog_engine.cpp" ^
    "src\arena_session.cpp" ^
    "src\preset_store.cpp" ^
    "src\overlay_panel.cpp" ^
    /Fe:"build\arena_ui.dll" ^
    /Fo:"build\\" ^
    /LD ^
    /link /INCREMENTAL:NO /OPT:REF /OPT:ICF kernel32.lib user32.lib

if errorlevel 1 (
    echo [ERROR] Build failed!
    exit /b 1
)

echo [OK] Built build\arena_ui.dll

if /i "%~1"=="--deploy" (
    tasklist /FI "IMAGENAME eq MonsterHunterWorld.exe" 2>NUL | find /I /N "MonsterHunterWorld.exe" >NUL
    if !errorlevel! equ 0 (
        echo [ERROR] MonsterHunterWorld.exe is currently running. Close the game before deploying.
        exit /b 1
    )
    set "GAME_PLUGINS=%MHW_GAME_DIR%\nativePC\plugins"
    if not defined MHW_GAME_DIR (
        set "GAME_PLUGINS=%ProgramFiles(x86)%\Steam\steamapps\common\Monster Hunter World\nativePC\plugins"
    )
    if exist "!GAME_PLUGINS!" (
        copy /y "build\arena_ui.dll" "!GAME_PLUGINS!\arena_ui.dll" >nul
        echo [DEPLOY] Deployed arena_ui.dll to "!GAME_PLUGINS!"
    ) else (
        echo [WARN] Game plugin directory not found: "!GAME_PLUGINS!"
    )
)

endlocal
exit /b 0
