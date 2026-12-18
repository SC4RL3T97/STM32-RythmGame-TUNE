@echo off
setlocal
cd /d "%~dp0"
set PYTHONUTF8=1
if not exist ".venv\Scripts\python.exe" (
  where py >nul 2>nul
  if errorlevel 1 (
    python -m venv .venv
  ) else (
    py -3 -m venv .venv
  )
  if errorlevel 1 goto fail
)
".venv\Scripts\python.exe" -c "import pygame,numpy" >nul 2>nul
if errorlevel 1 (
  ".venv\Scripts\python.exe" -m pip install --only-binary=:all: -r editor\requirements.txt
  if errorlevel 1 goto fail
)
".venv\Scripts\python.exe" -B chart_editor.py %*
if errorlevel 1 goto fail
exit /b 0
:fail
echo Check Python 3.12 and the setup guide in docs.
pause
exit /b 1
