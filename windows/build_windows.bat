@echo off
setlocal enabledelayedexpansion

echo ==============================================================================
echo   RotorCuda-PRO v2.0 — Universal Windows x64 Static Builder (Win 7/8/10/11)
echo ==============================================================================

set "ROOT_DIR=%~dp0.."
pushd "%ROOT_DIR%"

REM 1. Locate Visual Studio x64 build tools (VS 2022 / VS 2019 / BuildTools)
if not defined VCINSTALLDIR (
    set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
    if exist "!VSWHERE!" (
        for /f "usebackq tokens=*" %%i in (`"!VSWHERE!" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
            set "VS_PATH=%%i"
        )
    )
    if defined VS_PATH if exist "!VS_PATH!\VC\Auxiliary\Build\vcvars64.bat" (
        echo [*] Initializing MSVC x64 environment from: !VS_PATH!
        call "!VS_PATH!\VC\Auxiliary\Build\vcvars64.bat"
    ) else (
        echo [!] ERROR: Visual Studio 2019/2022 C++ x64 tools not found.
        echo     Install Visual Studio 2022 Community or Build Tools with "Desktop development with C++".
        popd
        exit /b 1
    )
)

REM 2. Locate NVIDIA CUDA Toolkit
if not defined CUDA_PATH (
    for /f "delims=" %%c in ('where nvcc.exe 2^>nul') do (
        set "NVCC_EXE=%%c"
        for %%d in ("%%~dpc..") do set "CUDA_PATH=%%~fd"
    )
)
if not defined CUDA_PATH (
    echo [!] ERROR: NVIDIA CUDA Toolkit not found. Install CUDA Toolkit 12.x for Windows.
    popd
    exit /b 1
)
set "NVCC_EXE=%CUDA_PATH%\bin\nvcc.exe"
if not exist "%NVCC_EXE%" (
    echo [!] ERROR: nvcc.exe not found at %NVCC_EXE%
    popd
    exit /b 1
)
echo [*] Using CUDA Toolkit: %CUDA_PATH%

REM 3. Configure Universal Multi-GPU Fat Binary (GTX 9xx/10xx/16xx + RTX 20xx/30xx/40xx/50xx)
set "CUDA_ARCH_FLAGS=-gencode=arch=compute_52,code=sm_52 -gencode=arch=compute_61,code=sm_61 -gencode=arch=compute_70,code=sm_70 -gencode=arch=compute_75,code=sm_75 -gencode=arch=compute_80,code=sm_80 -gencode=arch=compute_86,code=sm_86 -gencode=arch=compute_89,code=sm_89 -gencode=arch=compute_89,code=compute_89"

REM Auto-enable native Blackwell sm_120 when CUDA 12.8+ is installed
"%NVCC_EXE%" --version | findstr /R "release 12\.[89] release 13\." >nul 2>&1
if %errorlevel%==0 (
    echo [*] CUDA 12.8+ detected — enabling native RTX 50xx Blackwell sm_120 target!
    set "CUDA_ARCH_FLAGS=!CUDA_ARCH_FLAGS! -gencode=arch=compute_120,code=sm_120 -gencode=arch=compute_120,code=compute_120"
)

if exist obj_win rmdir /s /q obj_win
mkdir obj_win

echo.
echo [1/4] Compiling CUDA GPU Kernel (GPUEngine.cu — GRP_SIZE=1024, GPS=4, MAXRREG=128)...
"%NVCC_EXE%" -maxrregcount=128 --ptxas-options=-v -O3 -Xptxas -O3 --std=c++17 -allow-unsupported-compiler ^
    -DWIN64 -DNOMINMAX -D_CRT_SECURE_NO_WARNINGS -DWITHGPU -DGRP_SIZE=1024 -DGROUPS_PER_STEP=4 -D_WIN32_WINNT=0x0601 ^
    -Xcompiler "/MT /O2 /EHsc /D_MBCS" -I. %CUDA_ARCH_FLAGS% -c GPU\GPUEngine.cu -o obj_win\GPUEngine.obj
if errorlevel 1 (
    echo [!] CUDA compilation failed!
    popd
    exit /b 1
)

echo.
echo [2/4] Compiling C++ Host Sources (Static /MT — Zero external DLLs)...
cl.exe /nologo /MP /c /O2 /Ob2 /Oi /Ot /MT /EHsc /std:c++17 ^
    /DWIN64 /DWIN32 /D_MBCS /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /D_WIN32_WINNT=0x0601 ^
    /DWITHGPU /DGRP_SIZE=1024 /DGROUPS_PER_STEP=4 ^
    /I. /I"%CUDA_PATH%\include" /Foobj_win\ ^
    Base58.cpp IntGroup.cpp Main.cpp Bloom.cpp Random.cpp Sort.cpp ^
    Timer.cpp Int.cpp IntMod.cpp Point.cpp SECP256K1.cpp ^
    Rotor.cpp GPU\GPUGenerate.cpp hash\ripemd160.cpp ^
    hash\sha256.cpp hash\sha512.cpp hash\ripemd160_sse.cpp ^
    hash\sha256_sse.cpp hash\keccak160.cpp GmpUtil.cpp CmdParse.cpp ^
    AutoMode.cpp
if errorlevel 1 (
    echo [!] C++ host compilation failed!
    popd
    exit /b 1
)

echo.
echo [3/4] Linking Standalone RotorCuda-PRO.exe (Static CUDA + Static CRT)...
link.exe /nologo /OUT:RotorCuda-PRO.exe /SUBSYSTEM:CONSOLE /OPT:REF /OPT:ICF ^
    /LIBPATH:"%CUDA_PATH%\lib\x64" obj_win\*.obj cudart_static.lib advapi32.lib kernel32.lib user32.lib
if errorlevel 1 (
    echo [!] Linking RotorCuda-PRO.exe failed!
    popd
    exit /b 1
)

echo.
echo [4/4] Building Standalone BinSort.exe (Static /MT)...
cl.exe /nologo /O2 /MT /EHsc /DWIN64 /D_CRT_SECURE_NO_WARNINGS /D_WIN32_WINNT=0x0601 ^
    BinSort\BinSort.cpp /Fe:BinSort\BinSort.exe /Fo:obj_win\BinSort.obj
if errorlevel 1 (
    echo [!] Building BinSort.exe failed!
    popd
    exit /b 1
)

echo.
echo [*] Packaging Portable Windows Distribution...
if exist dist\RotorCuda-PRO-Windows-x64 rmdir /s /q dist\RotorCuda-PRO-Windows-x64
mkdir dist\RotorCuda-PRO-Windows-x64
mkdir dist\RotorCuda-PRO-Windows-x64\BinSort

copy /y RotorCuda-PRO.exe dist\RotorCuda-PRO-Windows-x64\ >nul
copy /y supervisor.py dist\RotorCuda-PRO-Windows-x64\ >nul
copy /y README.md dist\RotorCuda-PRO-Windows-x64\ >nul
copy /y LICENSE dist\RotorCuda-PRO-Windows-x64\ >nul
copy /y windows\launchers\*.bat dist\RotorCuda-PRO-Windows-x64\ >nul

copy /y BinSort\BinSort.exe dist\RotorCuda-PRO-Windows-x64\BinSort\ >nul
copy /y BinSort\BTC_addr_to_hash160.py dist\RotorCuda-PRO-Windows-x64\BinSort\ >nul
copy /y BinSort\ETH_addresses_to_bin.py dist\RotorCuda-PRO-Windows-x64\BinSort\ >nul
copy /y BinSort\README.md dist\RotorCuda-PRO-Windows-x64\BinSort\ >nul

powershell -NoProfile -Command "Compress-Archive -Path 'dist\RotorCuda-PRO-Windows-x64\*' -DestinationPath 'dist\RotorCuda-PRO-v2.0-Windows-x64-Portable.zip' -Force"

REM Optional: Compile Windows Installer (.exe) if Inno Setup 6 is installed
set "ISCC_EXE=%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe"
if not exist "%ISCC_EXE%" set "ISCC_EXE=%ProgramFiles%\Inno Setup 6\ISCC.exe"
if exist "%ISCC_EXE%" (
    echo [*] Building Windows Installer (RotorCuda-PRO-v2.0-Windows-x64-Setup.exe)...
    "%ISCC_EXE%" windows\RotorCuda-PRO.iss
) else (
    echo [*] Inno Setup 6 not installed locally — skipped Setup.exe (Portable ZIP created).
)

echo.
echo ==============================================================================
echo   BUILD SUCCESSFUL!
echo   - Portable Folder : dist\RotorCuda-PRO-Windows-x64\
echo   - Portable ZIP    : dist\RotorCuda-PRO-v2.0-Windows-x64-Portable.zip
if exist dist\RotorCuda-PRO-v2.0-Windows-x64-Setup.exe (
echo   - Setup Installer : dist\RotorCuda-PRO-v2.0-Windows-x64-Setup.exe
)
echo ==============================================================================

popd
endlocal

