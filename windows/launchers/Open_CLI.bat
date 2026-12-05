@echo off
title RotorCuda-PRO v2.0 - Windows Command Prompt
cd /d "%~dp0"
echo ==============================================================================
echo   RotorCuda-PRO v2.0 - Windows x64 Ready-to-Run CLI
echo ==============================================================================
echo   Quick Single-Line Examples:
echo     RotorCuda-PRO.exe -l
echo     RotorCuda-PRO.exe -g --gpui 0 -m address --coin BTC -o Found.txt -a --range 400000000000000000:7fffffffffffffffff --batch 1 --filter 2 --edge-skip 0.5 1PWo3JeB9jrGwfHDNpdGK54CRas7fsVzXU
echo     RotorCuda-PRO.exe -g --gpui 0,1 -m address --coin BTC -o Found.txt -a --range 400000000000000000:7fffffffffffffffff --batch 1 --filter 2 --edge-skip 0.5 1PWo3JeB9jrGwfHDNpdGK54CRas7fsVzXU
echo     BinSort\BinSort.exe 20 targets_raw.bin targets_sorted.bin
echo     RotorCuda-PRO.exe -g --gpui 0 -m addresses --coin BTC -o Found.txt --range 400000000000000000:4000000000ffffffff -i targets_sorted.bin
echo ==============================================================================
echo.
cmd /k
