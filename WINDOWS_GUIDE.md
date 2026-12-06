<div align="center">

# RotorCuda-PRO — Windows x64 Complete Guide

### Standalone Zero-DLL Windows Edition (`Windows 7 SP1 / 8 / 8.1 / 10 / 11`) — Installer (`Setup.exe`), Portable ZIP, One-Click Launchers, Multi-Address `BinSort.exe` & Win32 Thermal Guard

[![OS: Windows x64](https://img.shields.io/badge/Windows-7%20%7C%208%20%7C%2010%20%7C%2011%20(x64)-0078D6?style=for-the-badge&logo=windows&logoColor=white)](#download--installation)
[![Zero DLLs](https://img.shields.io/badge/Runtime-Static%20%2FMT%20%2B%20cudart__static-10B981?style=for-the-badge)](#download--installation)
[![GPUs](https://img.shields.io/badge/NVIDIA%20GPUs-GTX%209xx%20to%20RTX%2050xx-76B900?style=for-the-badge&logo=nvidia&logoColor=white)](#windows-command-reference)
[![Main README](https://img.shields.io/badge/Back%20to-Main%20README.md-0EA5E9?style=for-the-badge)](README.md)

</div>

> [!NOTE]
> **Windows Compatibility Summary:**
> - **All 64-bit Windows (`Windows 7 SP1 / 8 / 8.1 / 10 / 11`):** Static `/MT` linkage guarantees **zero missing DLLs** (`VCRUNTIME140.dll`, `MSVCP140.dll`, `cudart64_*.dll`, `gmp.dll`). CPU mode (`-t`), `BinSort.exe`, and the Inno Setup installer work out of the box on all 64-bit Windows systems.
> - **NVIDIA CUDA GPU Acceleration (`-g`):** Requires **Windows 10 or Windows 11 (64-bit)** with an NVIDIA GPU (`GTX 9xx / 10xx / 16xx` or `RTX 20xx / 30xx / 40xx / 50xx`) and NVIDIA Driver **`525+`** *(no CUDA Toolkit installation required to run)*.

---

## Essential Sections

- 📥 **[Download & Installation (`Setup.exe` & `Portable.zip`)](#download--installation)**
- 🖱️ **[One-Click Windows `.bat` Launchers](#one-click-windows-launchers)**
- 💻 **[Single-Line Windows Run Commands (`CMD` / `PowerShell`)](#windows-command-reference)**
- 📦 **[Multi-Address Mode & `BinSort.exe` on Windows](#multi-address-mode--binsortexe)**
- 🔄 **[Safe Stop, Resume & Moving `smart_history.db` from Linux](#safe-stop-resume--linux-compatibility)**
- 🛠️ **[Building Locally from Source on Windows](#building-locally-on-windows)**
- 🩺 **[Windows Troubleshooting](#windows-troubleshooting)**
- 🔙 **[Back to Main `README.md` (Linux + Architecture + Full CLI Flags)](README.md)**

---

## Download & Installation

Download the latest prebuilt Windows binaries directly from **[GitHub Releases](https://github.com/dellcmd/RotorCuda-PRO/releases)**:

| Release Package | What It Includes & How to Use |
| :--- | :--- |
| **[`RotorCuda-PRO-v2.0-Windows-x64-Setup.exe`](https://github.com/dellcmd/RotorCuda-PRO/releases)** | $\color{#10B981}{\textbf{\textsf{Windows Installer}}}$ · $\color{#F59E0B}{\textbf{\textsf{Recommended}}}$ <br> <span style="color:#10B981">Double-click to install with Start Menu shortcuts, Desktop shortcuts, optional **Add to Windows `PATH`** integration (run `RotorCuda-PRO` and `BinSort` from any terminal), and clean uninstall in Control Panel. Works with or without Admin rights.</span> |
| **[`RotorCuda-PRO-v2.0-Windows-x64-Portable.zip`](https://github.com/dellcmd/RotorCuda-PRO/releases)** | $\color{#10B981}{\textbf{\textsf{Portable Archive}}}$ · $\color{#A855F7}{\textbf{\textsf{Zero Install}}}$ <br> <span style="color:#10B981">Extract anywhere (for example `C:\RotorCuda-PRO\`) and launch immediately. Contains `RotorCuda-PRO.exe`, `BinSort\BinSort.exe`, Python converters, `supervisor.py`, and all 4 one-click `.bat` launchers.</span> |

---

## One-Click Windows Launchers

Double-click any `.bat` launcher inside the program folder (or from Desktop / Start Menu after running `Setup.exe`):

| Launcher File | What It Does Automatically |
| :--- | :--- |
| **[`Check_GPU_And_Benchmark.bat`](windows/launchers/Check_GPU_And_Benchmark.bat)** | $\color{#10B981}{\textbf{\textsf{Hardware and Math Check}}}$ <br> <span style="color:#10B981">Prints build version (`-v`), detects CUDA GPUs (`-l`), runs `secp256k1` + 256-bit `Int` self-tests (`-c`), and optionally executes a 3-second real private-key recovery test.</span> |
| **[`Start_Puzzle71_AutoMode.bat`](windows/launchers/Start_Puzzle71_AutoMode.bat)** | $\color{#10B981}{\textbf{\textsf{24-7 Persistent Hunt}}}$ <br> <span style="color:#10B981">Launches Persistent Zero-Restart Auto-Mode (`-a --batch 1 --filter 2 --edge-skip 0.5`). Automatically uses `supervisor.py` (with `87°C` Win32 non-destructive thermal cooldown) if Python 3 is installed, or runs `RotorCuda-PRO.exe -a` directly with zero Python dependency.</span> |
| **[`Start_MultiAddress_BinSort.bat`](windows/launchers/Start_MultiAddress_BinSort.bat)** | $\color{#10B981}{\textbf{\textsf{Multi-Address Helper}}}$ <br> <span style="color:#10B981">Converts `targets.txt` via `BTC_addr_to_hash160.py`, sorts via `BinSort\BinSort.exe 20`, prompts for your hex range (default Puzzle 71), and starts `-m addresses -i targets_sorted.bin`.</span> |
| **[`Open_CLI.bat`](windows/launchers/Open_CLI.bat)** | $\color{#10B981}{\textbf{\textsf{Command Prompt Shortcut}}}$ <br> <span style="color:#10B981">Opens Windows `cmd.exe` inside the installation directory with a quick single-line command cheat sheet.</span> |

---

## Windows Command Reference

Open `Open_CLI.bat` (or `CMD` / `PowerShell` in the program folder). Every command below is on **one continuous line**:

### 1. Inspect CUDA GPUs & Verify Crypto Math
```bat
RotorCuda-PRO.exe -l && RotorCuda-PRO.exe -c
```

### 2. Practical 3-Second Private Key Recovery Test (`400000000000123456`)
```bat
RotorCuda-PRO.exe -g --gpui 0 -m address --coin BTC -o Found_Test.txt --range 400000000000000000:4000000000ffffffff 1PhrWErfuHyu3g8xAjGCyCwaN4BRY5EGUe
```

### 3. Native 24/7 Persistent Auto-Mode (No Python Required — Puzzle 71)
```bat
RotorCuda-PRO.exe -g --gpui 0 -m address --coin BTC -o Found.txt -a --range 400000000000000000:7fffffffffffffffff --batch 1 --filter 2 --edge-skip 0.5 --history smart_history.db 1PWo3JeB9jrGwfHDNpdGK54CRas7fsVzXU
```

### 4. Supervised 24/7 Auto-Mode with `87°C` Win32 Thermal Guard (Requires Python 3)
```bat
python supervisor.py --target 1PWo3JeB9jrGwfHDNpdGK54CRas7fsVzXU --range 400000000000000000:7fffffffffffffffff --gpui 0 --batch 1 --filter 2 --edge-skip 0.5 --history smart_history.db --max-temp 87
```

### 5. Multi-GPU Run (`GPU 0` & `GPU 1` — Dynamic Work-Stealing & Fixed Colored Dashboard)
```bat
RotorCuda-PRO.exe -g --gpui 0,1 -m address --coin BTC -o Found.txt -a --range 400000000000000000:7fffffffffffffffff --batch 1 --filter 2 --edge-skip 0.5 --history smart_history.db 1PWo3JeB9jrGwfHDNpdGK54CRas7fsVzXU
```
*(Omitting `--gpux` automatically configures `4×SM,256` per GPU — e.g. `680×256` on RTX 5090 + `336×256` on RTX 5080 — and Guided Dynamic Work-Stealing keeps all GPUs busy up to ~99% of every batch with a fixed in-place colored dashboard. Pass a single `--filter` digit: `0`, `1`, or `2`.)*

### 6. Address Prefix Capture (`--prefix N` -> `Prefix.txt`) + Optional Pure Random (`--random -r 20`)
Save every discovered address matching the first `N` characters of the target (e.g. `--prefix 8` -> `1PWo3JeB...`) to an independent `Prefix.txt` file via CPU verification **without stopping** the hunt for the full target address:
```bat
RotorCuda-PRO.exe -g --gpui 0,1 -m address --coin BTC -o Found.txt -a --range 400000000000000000:7fffffffffffffffff --batch 1 --filter 2 --edge-skip 0.5 --prefix 8 --history smart_history.db 1PWo3JeB9jrGwfHDNpdGK54CRas7fsVzXU
```
Pure continuous CSPRNG random jumps every `20` billion keys with `--prefix 8` logging to `Prefix.txt`:
```bat
RotorCuda-PRO.exe -g --gpui 0,1 -m address --coin BTC -o Found.txt -a --random -r 20 --range 400000000000000000:7fffffffffffffffff --prefix 8 1PWo3JeB9jrGwfHDNpdGK54CRas7fsVzXU
```

### 7. CPU-Only Mode (Works on All Windows 7 / 8 / 10 / 11 PCs Without NVIDIA GPU)
```bat
RotorCuda-PRO.exe -t 8 -m address --coin BTC -o Found_CPU.txt --range 400000000000000000:4000000000ffffffff 1PhrWErfuHyu3g8xAjGCyCwaN4BRY5EGUe
```

### 8. Ethereum Single-Address Search
```bat
RotorCuda-PRO.exe -g --gpui 0 -m address --coin ETH -o Found_ETH.txt --range 1:+ffffffffffff 0xYourTargetEthAddress
```

---

## Multi-Address Mode & `BinSort.exe`

> [!IMPORTANT]
> **Sorting with `BinSort.exe` is mandatory** before passing any `.bin` file to `-i`. `GPUEngine::CheckBinary` uses binary search (`memcmp`), so unsorted `.bin` files silently miss targets.

1. Install Python `base58` once (only needed when converting `.txt` BTC addresses):
```bat
pip install base58
```
2. Convert `targets.txt` to raw 20-byte Hash160 and sort with `BinSort\BinSort.exe`:
```bat
python BinSort\BTC_addr_to_hash160.py targets.txt targets_raw.bin && BinSort\BinSort.exe 20 targets_raw.bin targets_sorted.bin
```
*(For Ethereum addresses use `python BinSort\ETH_addresses_to_bin.py ETH_targets.txt eth_raw.bin && BinSort\BinSort.exe 20 eth_raw.bin eth_sorted.bin`; for 32-byte BTC X-points use `BinSort\BinSort.exe 32 raw_xpoints.bin sorted_xpoints.bin`.)*

3. Scan a small test range and recover every matching key inside it (without `-a`):
```bat
RotorCuda-PRO.exe -g --gpui 0 -m addresses --coin BTC -o Found_Multi.txt --range 400000000000000000:4000000000ffffffff -i targets_sorted.bin
```
4. Scan Puzzle 71 continuously in Persistent Auto-Mode (`-a` + `-m addresses`):
```bat
RotorCuda-PRO.exe -g --gpui 0 -m addresses --coin BTC -o Found_Multi.txt -a --range 400000000000000000:7fffffffffffffffff --batch 1 --filter 2 --edge-skip 0.5 --history smart_history.db -i targets_sorted.bin
```

---

## Safe Stop, Resume & Linux Compatibility

- **Clean Stop:** Press **`Ctrl + C` once** (or close the window). Windows `SetConsoleCtrlHandler` finishes the active GPU kernel step (~0.1s), atomically updates `resume.state` via `MoveFileExA`, compacts `smart_history.db`, and exits cleanly.
- **Non-Destructive Windows Thermal Cooldown:** When launched via `supervisor.py`, reaching `--max-temp 87` signals the Win32 Named Event `Local\RotorCudaPRO_Cooldown_<PID>` to pause GPU launches for 25 seconds while preserving **100% of active batch progress**.
- **Seamless Linux ↔ Windows History Transfer:** `smart_history.db` and `resume.state` share the exact same plain-text format on both OSes. Copy `smart_history.db` directly between Linux and Windows to continue scanning without repeating any previously checked prefix.

---

## Building Locally on Windows

Only needed if you modify the C++/CUDA source code yourself:
1. Install **Visual Studio 2022** (Community or Build Tools) with **"Desktop development with C++"** (`MSVC 14.4x` toolset — note: if Visual Studio 2026 / `14.5x` is installed, also include the `MSVC v143 / 14.44` compatibility component for CUDA 12.6).
2. Install **NVIDIA CUDA Toolkit 12.x for Windows** (and optionally **Inno Setup 6** to compile `Setup.exe`).
3. Double-click or run from `CMD`:
```bat
windows\build_windows.bat
```
Outputs are created in `dist\RotorCuda-PRO-Windows-x64\`, `dist\RotorCuda-PRO-v2.0-Windows-x64-Portable.zip`, and `dist\RotorCuda-PRO-v2.0-Windows-x64-Setup.exe`.

---

## Windows Troubleshooting

| Symptom on Windows | Cause & Quick Solution |
| :--- | :--- |
| **[`Windows Defender SmartScreen`](#windows-troubleshooting)** | $\color{#10B981}{\textbf{\textsf{Unsigned Open-Source Binary}}}$ <br> <span style="color:#10B981">Click **More info → Run anyway** (standard warning for community-built GitHub binaries without a paid EV code-signing certificate).</span> |
| **[`No CUDA Device Found`](#windows-troubleshooting)** | $\color{#10B981}{\textbf{\textsf{Driver or Non-NVIDIA PC}}}$ <br> <span style="color:#10B981">Update your NVIDIA Game Ready / Studio Driver to `525+` on Windows 10/11, or use CPU mode (`-t 8`) on machines without an NVIDIA GPU.</span> |
| **[`Low GPU Speed or Display Lag`](#windows-troubleshooting)** | $\color{#10B981}{\textbf{\textsf{Grid Size Tuning}}}$ <br> <span style="color:#10B981">Adjust `--gpux` to match your card (`96,256` for RTX 4060; omit `--gpux` for automatic `4×SM,256` sizing; lower blocks slightly if using the desktop simultaneously).</span> |
| **[`Missing base58 in Python`](#windows-troubleshooting)** | $\color{#10B981}{\textbf{\textsf{BTC Converter Dependency}}}$ <br> <span style="color:#10B981">Run `pip install base58` once before calling `BinSort\BTC_addr_to_hash160.py`.</span> |

---

## Support & Links

- **Main Documentation (Linux + Architecture + Full CLI Reference):** [README.md](README.md)
- **GitHub Releases:** https://github.com/dellcmd/RotorCuda-PRO/releases
- **Telegram:** [@Dellcmd](https://t.me/Dellcmd) · **GitHub:** [@dellcmd](https://github.com/dellcmd)
- **Bitcoin (BTC — Bech32):** `bc1qsca4zt69ny9hc54wqd4neu6eu2shh2cr8ezfn0`
