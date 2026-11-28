@echo off
title RotorCuda-PRO v2.0 — Multi-Address BinSort Helper
cd /d "%~dp0"

echo ==============================================================================
echo   RotorCuda-PRO v2.0 — Multi-Address Mode & BinSort Utility
echo ==============================================================================
echo.
echo   Step 1: Place your Bitcoin addresses (one per line) in "targets.txt"
echo           OR place an already sorted .bin file in "targets_sorted.bin".
echo.

if exist targets.txt (
    where python >nul 2>&1
    if %errorlevel%==0 (
        echo [*] Converting targets.txt to raw Hash160 binary...
        python BinSort\BTC_addr_to_hash160.py targets.txt targets_raw.bin
        if errorlevel 1 (
            echo [!] Install Python base58 first: pip install base58
            pause
            exit /b 1
        )
        echo [*] Sorting binary targets with BinSort.exe (mandatory for CheckBinary)...
        BinSort\BinSort.exe 20 targets_raw.bin targets_sorted.bin
    ) else (
        echo [!] Python 3 not found. If you already have raw_targets.bin, run:
        echo     BinSort\BinSort.exe 20 raw_targets.bin targets_sorted.bin
    )
)

if not exist targets_sorted.bin (
    echo [!] targets_sorted.bin not found. Create targets.txt and re-run this script.
    pause
    exit /b 1
)

echo.
set "SCAN_RANGE=400000000000000000:7fffffffffffffffff"
set /p CUSTOM_RANGE="Enter hex range [Press Enter for Puzzle 71: %SCAN_RANGE%]: "
if not "%CUSTOM_RANGE%"=="" set "SCAN_RANGE=%CUSTOM_RANGE%"

echo.
echo [*] Launching Multi-Address Persistent Auto-Mode (-m addresses)...
RotorCuda-PRO.exe -g --gpui 0 --gpux 96,256 -m addresses --coin BTC -o Found_Multi.txt -a --range %SCAN_RANGE% --batch 1 --filter 2 --edge-skip 0.5 --history smart_history.db -i targets_sorted.bin
echo.
pause

