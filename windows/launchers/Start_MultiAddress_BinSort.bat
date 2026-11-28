@echo off
title RotorCuda-PRO v2.0 - Multi-Address BinSort Helper
cd /d "%~dp0"

echo ==============================================================================
echo   RotorCuda-PRO v2.0 - Multi-Address Mode and BinSort Utility
echo ==============================================================================
echo.
echo   Place your Bitcoin addresses [one per line] in "targets.txt"
echo   OR place an already sorted .bin file in "targets_sorted.bin".
echo.

if not exist targets.txt goto :check_sorted
where python >nul 2>&1
if errorlevel 1 goto :no_python

echo [*] Converting targets.txt to raw Hash160 binary...
python BinSort\BTC_addr_to_hash160.py targets.txt targets_raw.bin
if errorlevel 1 goto :base58_err

echo [*] Sorting binary targets with BinSort.exe for CheckBinary...
BinSort\BinSort.exe 20 targets_raw.bin targets_sorted.bin
goto :check_sorted

:base58_err
echo [!] Install Python base58 first: pip install base58
pause
exit /b 1

:no_python
echo [!] Python 3 not found. If you already have raw_targets.bin, run:
echo     BinSort\BinSort.exe 20 raw_targets.bin targets_sorted.bin

:check_sorted
if not exist targets_sorted.bin goto :missing_bin

echo.
set "SCAN_RANGE=400000000000000000:7fffffffffffffffff"
set "CUSTOM_RANGE="
set /p CUSTOM_RANGE="Enter hex range [Press Enter for Puzzle 71]: "
if not "%CUSTOM_RANGE%"=="" set "SCAN_RANGE=%CUSTOM_RANGE%"

echo.
echo [*] Launching Multi-Address Persistent Auto-Mode [-m addresses]...
RotorCuda-PRO.exe -g --gpui 0 --gpux 96,256 -m addresses --coin BTC -o Found_Multi.txt -a --range %SCAN_RANGE% --batch 1 --filter 2 --edge-skip 0.5 --history smart_history.db -i targets_sorted.bin
echo.
pause
exit /b 0

:missing_bin
echo [!] targets_sorted.bin not found. Create targets.txt and re-run this script.
pause
exit /b 1
