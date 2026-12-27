@echo off
chcp 65001 >nul
cd /d "%~dp0"
set "PY="
rem 优先使用常规系统 Python（通常已被 Windows 防火墙放行）
if exist "%LOCALAPPDATA%\Programs\Python\Python312\python.exe" set "PY=%LOCALAPPDATA%\Programs\Python\Python312\python.exe"
if not defined PY (
  where python >nul 2>nul
  if errorlevel 1 (
    set "PY=%USERPROFILE%\.platformio\penv\Scripts\python.exe"
  ) else (
    set "PY=python"
  )
)
echo ============================================================
echo  墨水屏 WiFi + 蓝牙统一控制台 - 正在启动 HTTPS 服务...
echo  使用解释器: %PY%
echo ============================================================
"%PY%" ble_https_server.py %*
if errorlevel 1 (
  echo.
  echo 启动失败。请确认本机已安装 Python 3（含 cryptography）或 openssl，
  echo 并允许 Python 通过 Windows 防火墙（专用/公用网络，TCP 8765 端口）。
  pause
)
