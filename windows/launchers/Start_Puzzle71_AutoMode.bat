@echo off
title RotorCuda-PRO v2.0 — Persistent Auto-Mode (Puzzle 71)
cd /d "%~dp0"

echo ==============================================================================
echo   RotorCuda-PRO v2.0 — Persistent Zero-Restart Auto-Mode (Windows x64)
echo   Press Ctrl+C ONCE to finish active step and save resume.state safely!
echo ==============================================================================
echo.

where python >nul 2>&1
if %errorlevel%==0 (
    echo [*] Python detected — launching supervisor.py with 87C Non-Destructive Thermal Guard...
    python supervisor.py --target 1PWo3JeB9jrGwfHDNpdGK54CRas7fsVzXU --range 400000000000000000:7fffffffffffffffff --gpui 0 --gpux 96,256 --batch 1 --filter 2 --edge-skip 0.5 --history smart_history.db --max-temp 87
) else (
    echo [*] Python not found — launching native C++ Persistent Auto-Mode directly...
    RotorCuda-PRO.exe -g --gpui 0 --gpux 96,256 -m address --coin BTC -o Found.txt -a --range 400000000000000000:7fffffffffffffffff --batch 1 --filter 2 --edge-skip 0.5 --history smart_history.db 1PWo3JeB9jrGwfHDNpdGK54CRas7fsVzXU
)

echo.
pause

