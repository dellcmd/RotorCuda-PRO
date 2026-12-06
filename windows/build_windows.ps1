# ==============================================================================
# RotorCuda-PRO v2.0 — Universal Windows x64 Static Builder (PowerShell)
# Produces zero-DLL standalone RotorCuda-PRO.exe, BinSort.exe, Portable ZIP,
# and Inno Setup 6 Windows Installer (compatible with Windows 7 SP1/8/10/11 x64).
# ==============================================================================

$ErrorActionPreference = "Stop"

$RootDir = Split-Path -Parent $PSScriptRoot
Set-Location $RootDir

Write-Host "=============================================================================="
Write-Host "  RotorCuda-PRO v2.0 - Universal Windows x64 Static Builder (Win 7/8/10/11)"
Write-Host "=============================================================================="

# 1. Ensure MSVC x64 environment (cl.exe / link.exe)
if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
    $vsWhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
    if (-not (Test-Path $vsWhere)) {
        throw "Visual Studio Installer (vswhere.exe) not found. Install Visual Studio 2019/2022 with C++ tools."
    }
    $vsPath = (& $vsWhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath | Select-Object -First 1)
    if (-not $vsPath) {
        throw "Visual Studio x64 C++ build tools not found."
    }
    $vcvars = Join-Path $vsPath "VC\Auxiliary\Build\vcvars64.bat"
    if (-not (Test-Path $vcvars)) {
        throw "vcvars64.bat not found at $vcvars"
    }
    $msvcRoot = Join-Path $vsPath "VC\Tools\MSVC"
    $vcvarsExtra = ""
    if (Test-Path $msvcRoot) {
        $compat144 = Get-ChildItem -Path $msvcRoot -Directory | Where-Object { $_.Name -like "14.4*" } | Sort-Object Name -Descending | Select-Object -First 1
        if ($compat144) { $vcvarsExtra = " -vcvars_ver=$($compat144.Name)" }
    }
    Write-Host "[*] Loading MSVC x64 environment from: $vsPath$vcvarsExtra"
    $envDump = cmd /c "`"$vcvars`"$vcvarsExtra >nul && set"
    foreach ($line in $envDump) {
        if ($line -match '^([^=]+)=(.*)$') {
            [System.Environment]::SetEnvironmentVariable($Matches[1], $Matches[2], "Process")
        }
    }
}
Write-Host "[*] MSVC compiler : $((Get-Command cl.exe).Source)"

# 2. Locate NVIDIA CUDA Toolkit
$CudaPath = $env:CUDA_PATH
if (-not $CudaPath -or -not (Test-Path (Join-Path $CudaPath "bin\nvcc.exe"))) {
    $nvccCmd = Get-Command nvcc.exe -ErrorAction SilentlyContinue
    if ($nvccCmd) {
        $CudaPath = Split-Path -Parent (Split-Path -Parent $nvccCmd.Source)
    } else {
        $cudaRoot = "C:\Program Files\NVIDIA GPU Computing Toolkit\CUDA"
        if (Test-Path $cudaRoot) {
            $latestCuda = Get-ChildItem -Path $cudaRoot -Directory | Sort-Object Name -Descending | Select-Object -First 1
            if ($latestCuda) { $CudaPath = $latestCuda.FullName }
        }
    }
}
if (-not $CudaPath -or -not (Test-Path (Join-Path $CudaPath "bin\nvcc.exe"))) {
    throw "NVIDIA CUDA Toolkit (nvcc.exe) not found. Install CUDA Toolkit 12.x for Windows."
}
$NvccExe = Join-Path $CudaPath "bin\nvcc.exe"
$CudaInc = Join-Path $CudaPath "include"
$CudaLib = Join-Path $CudaPath "lib\x64"
Write-Host "[*] CUDA Toolkit  : $CudaPath"
$nvccVersionOut = (& $NvccExe --version | Out-String)
Write-Host $nvccVersionOut.Trim()

# 3. Configure Universal Multi-GPU Fat Binary (GTX 9xx/10xx/16xx + RTX 20xx/30xx/40xx/50xx)
if ($nvccVersionOut -match 'release 13\.') {
    Write-Host "[*] CUDA 13.x detected - building sm_75..sm_89 + native RTX 50xx Blackwell sm_120!"
    $archArgs = @(
        "-gencode=arch=compute_75,code=sm_75",
        "-gencode=arch=compute_80,code=sm_80",
        "-gencode=arch=compute_86,code=sm_86",
        "-gencode=arch=compute_89,code=sm_89",
        "-gencode=arch=compute_120,code=sm_120",
        "-gencode=arch=compute_120,code=compute_120"
    )
} else {
    $archArgs = @(
        "-gencode=arch=compute_52,code=sm_52",
        "-gencode=arch=compute_61,code=sm_61",
        "-gencode=arch=compute_70,code=sm_70",
        "-gencode=arch=compute_75,code=sm_75",
        "-gencode=arch=compute_80,code=sm_80",
        "-gencode=arch=compute_86,code=sm_86",
        "-gencode=arch=compute_89,code=sm_89",
        "-gencode=arch=compute_89,code=compute_89"
    )
    if ($nvccVersionOut -match 'release 12\.[89]') {
        Write-Host "[*] CUDA 12.8+ detected - adding native RTX 50xx Blackwell sm_120 target!"
        $archArgs += "-gencode=arch=compute_120,code=sm_120"
        $archArgs += "-gencode=arch=compute_120,code=compute_120"
    }
}

if (Test-Path "obj_win") { Remove-Item -Recurse -Force "obj_win" }
New-Item -ItemType Directory -Path "obj_win" | Out-Null

# Native compilers write diagnostics/ptxas info to stderr; handle exit codes explicitly
$ErrorActionPreference = "Continue"

# Step 1: Compile CUDA Kernel
Write-Host ""
Write-Host "[1/4] Compiling CUDA GPU Kernel (GPUEngine.cu - GRP_SIZE=1024, GPS=4, MAXRREG=128)..."
$nvccArgs = @(
    "-maxrregcount=128",
    "--ptxas-options=-v",
    "-O3",
    "-Xptxas", "-O3",
    "--std=c++17",
    "-allow-unsupported-compiler",
    "-DWIN64",
    "-DNOMINMAX",
    "-D_CRT_SECURE_NO_WARNINGS",
    "-DWITHGPU",
    "-DGRP_SIZE=1024",
    "-DGROUPS_PER_STEP=4",
    "-D_WIN32_WINNT=0x0601",
    "-Xcompiler", "/MT,/O2,/EHsc,/D_MBCS",
    "-I.",
    "-I", $CudaInc
) + $archArgs + @(
    "-c", "GPU\GPUEngine.cu",
    "-o", "obj_win\GPUEngine.obj"
)
& $NvccExe @nvccArgs
if ($LASTEXITCODE -ne 0) { throw "CUDA compilation failed with exit code $LASTEXITCODE" }

# Step 2: Compile C++ Host Sources (Static /MT - Zero external DLLs)
Write-Host ""
Write-Host "[2/4] Compiling C++ Host Sources (Static /MT - Zero external DLLs)..."
$cppFiles = @(
    "Base58.cpp", "IntGroup.cpp", "Main.cpp", "Bloom.cpp", "Random.cpp", "Sort.cpp",
    "Timer.cpp", "Int.cpp", "IntMod.cpp", "Point.cpp", "SECP256K1.cpp",
    "Rotor.cpp", "GPU\GPUGenerate.cpp", "hash\ripemd160.cpp",
    "hash\sha256.cpp", "hash\sha512.cpp", "hash\ripemd160_sse.cpp",
    "hash\sha256_sse.cpp", "hash\keccak160.cpp", "GmpUtil.cpp", "CmdParse.cpp",
    "AutoMode.cpp"
)
$clArgs = @(
    "/nologo", "/MP", "/c", "/O2", "/Ob2", "/Oi", "/Ot", "/MT", "/EHsc", "/std:c++17",
    "/DWIN64", "/DWIN32", "/D_MBCS", "/DNOMINMAX", "/D_CRT_SECURE_NO_WARNINGS",
    "/D_WIN32_WINNT=0x0601", "/DWITHGPU", "/DGRP_SIZE=1024", "/DGROUPS_PER_STEP=4",
    "/I.", "/I", $CudaInc, "/Foobj_win/"
) + $cppFiles
& cl.exe @clArgs
if ($LASTEXITCODE -ne 0) { throw "C++ host compilation failed with exit code $LASTEXITCODE" }

# Step 3: Link Standalone RotorCuda-PRO.exe
Write-Host ""
Write-Host "[3/4] Linking Standalone RotorCuda-PRO.exe (Static CUDA + Static CRT)..."
$objFiles = Get-ChildItem -Path "obj_win\*.obj" | ForEach-Object { $_.FullName }
$linkArgs = @(
    "/nologo",
    "/OUT:RotorCuda-PRO.exe",
    "/SUBSYSTEM:CONSOLE",
    "/OPT:REF",
    "/OPT:ICF",
    "/LIBPATH:$CudaLib"
) + $objFiles + @(
    "cudart_static.lib",
    "advapi32.lib",
    "kernel32.lib",
    "user32.lib"
)
& link.exe @linkArgs
if ($LASTEXITCODE -ne 0) { throw "Linking RotorCuda-PRO.exe failed with exit code $LASTEXITCODE" }

# Step 4: Build Standalone BinSort.exe
Write-Host ""
Write-Host "[4/4] Building Standalone BinSort.exe (Static /MT)..."
& cl.exe /nologo /O2 /MT /EHsc /DWIN64 /D_CRT_SECURE_NO_WARNINGS /D_WIN32_WINNT=0x0601 "BinSort\BinSort.cpp" "/Fe:BinSort\BinSort.exe" "/Fo:obj_win\BinSort.obj"
if ($LASTEXITCODE -ne 0) { throw "Building BinSort.exe failed with exit code $LASTEXITCODE" }

# Step 5: Package Portable Folder & ZIP
Write-Host ""
Write-Host "[*] Packaging Portable Windows Distribution..."
$distDir = "dist\RotorCuda-PRO-Windows-x64"
$distBinSort = Join-Path $distDir "BinSort"
if (Test-Path $distDir) { Remove-Item -Recurse -Force $distDir }
New-Item -ItemType Directory -Path $distBinSort -Force | Out-Null

Copy-Item -Force "RotorCuda-PRO.exe" $distDir
Copy-Item -Force "supervisor.py" $distDir
Copy-Item -Force "README.md" $distDir
Copy-Item -Force "WINDOWS_GUIDE.md" $distDir
Copy-Item -Force "LICENSE" $distDir
Copy-Item -Force "windows\launchers\*.bat" $distDir

Copy-Item -Force "BinSort\BinSort.exe" $distBinSort
Copy-Item -Force "BinSort\BTC_addr_to_hash160.py" $distBinSort
Copy-Item -Force "BinSort\ETH_addresses_to_bin.py" $distBinSort
Copy-Item -Force "BinSort\README.md" $distBinSort

$zipPath = "dist\RotorCuda-PRO-v2.0-Windows-x64-Portable.zip"
if (Test-Path $zipPath) { Remove-Item -Force $zipPath }
Compress-Archive -Path "$distDir\*" -DestinationPath $zipPath -Force

# Step 6: Build Windows Installer (Inno Setup 6)
$isccCandidates = @(
    (Join-Path ${env:ProgramFiles(x86)} "Inno Setup 6\ISCC.exe"),
    (Join-Path $env:ProgramFiles "Inno Setup 6\ISCC.exe")
)
$isccExe = $isccCandidates | Where-Object { $_ -and (Test-Path $_) } | Select-Object -First 1
if ($isccExe) {
    Write-Host "[*] Building Windows Installer via Inno Setup 6: $isccExe"
    & $isccExe "windows\RotorCuda-PRO.iss"
    if ($LASTEXITCODE -ne 0) { throw "Inno Setup compilation failed with exit code $LASTEXITCODE" }
} else {
    Write-Host "[*] Inno Setup 6 not found locally - skipped Setup.exe (Portable ZIP created)."
}

Write-Host ""
Write-Host "=============================================================================="
Write-Host "  BUILD SUCCESSFUL!"
Write-Host "  - Portable Folder : $distDir"
Write-Host "  - Portable ZIP    : $zipPath"
if (Test-Path "dist\RotorCuda-PRO-v2.0-Windows-x64-Setup.exe") {
    Write-Host "  - Setup Installer : dist\RotorCuda-PRO-v2.0-Windows-x64-Setup.exe"
}
Write-Host "=============================================================================="
