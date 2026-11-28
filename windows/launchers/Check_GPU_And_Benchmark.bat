@echo off
title RotorCuda-PRO v2.0 - Hardware Check and Verification
cd /d "%~dp0"

echo ==============================================================================
echo   RotorCuda-PRO v2.0 - GPU Detection and Arithmetic Verification
echo ==============================================================================
echo.
RotorCuda-PRO.exe -v
echo.
echo [1/2] Detecting CUDA-Enabled NVIDIA GPUs...
RotorCuda-PRO.exe -l
echo.
echo [2/2] Running CPU secp256k1 and 256-bit Int Self-Check...
RotorCuda-PRO.exe -c
echo.
set "RUNTEST="
set /p RUNTEST="Run quick 3-second GPU Key Recovery test [Y/N]? "
if /i not "%RUNTEST%"=="Y" goto :done
echo.
echo [*] Testing exact Private Key recovery for 1PhrWErfuHyu3g8xAjGCyCwaN4BRY5EGUe...
RotorCuda-PRO.exe -g --gpui 0 -m address --coin BTC -o Test_Found.txt --range 400000000000000000:4000000000ffffffff 1PhrWErfuHyu3g8xAjGCyCwaN4BRY5EGUe
:done
echo.
pause
