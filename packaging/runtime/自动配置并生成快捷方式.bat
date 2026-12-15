@echo off
setlocal DisableDelayedExpansion
chcp 65001 >nul
if not exist "%~dp0HoYoFPSUnlocker.exe" (
    echo 未找到 HoYoFPSUnlocker.exe。请完整解压 ZIP 后再运行此脚本。
    pause
    exit /b 1
)
echo 正在检测已安装的原神和星布谷地并创建桌面快捷方式……
start "" /wait /b "%~dp0HoYoFPSUnlocker.exe" --configure-all
set "SETUP_RESULT=%errorlevel%"
if "%SETUP_RESULT%"=="0" (
    echo 配置和快捷方式创建完成。
    timeout /t 3 /nobreak >nul
    exit /b 0
)
if "%SETUP_RESULT%"=="3" (
    echo 未检测到已安装的原神或星布谷地。
) else (
    echo 自动配置未完成。请查看同目录 log 文件夹中的运行日志。
)
pause
exit /b %SETUP_RESULT%
