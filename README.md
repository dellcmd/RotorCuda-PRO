<div align="center">

# RotorCuda-PRO

### High-Performance CUDA Bitcoin & Multi-Target Keyspace Engine (`secp256k1` + `Hash160`) with Universal Colored Console UI, Zero-Spill PTX Arithmetic, Zero-Overhead `--prefix` Logger, Async Multi-GPU CSPRNG Random Engine, `BinSort` & Persistent Auto-Mode

[![Linux](https://img.shields.io/badge/Linux-Ubuntu%20%7C%20Debian%20%7C%20Pop!__OS%20(x86__64)-FCC624?style=for-the-badge&logo=linux&logoColor=black)](#build-instructions)
[![Windows](https://img.shields.io/badge/Windows-7%20%7C%208%20%7C%2010%20%7C%2011%20(x64%20Installer%20%2B%20Portable)-0078D6?style=for-the-badge&logo=windows&logoColor=white)](WINDOWS_GUIDE.md)
[![CUDA](https://img.shields.io/badge/CUDA-12.4%2B-76B900?style=for-the-badge&logo=nvidia&logoColor=white)](https://developer.nvidia.com/cuda-toolkit)
[![Arch](https://img.shields.io/badge/GPU-sm__52%20to%20sm__120-2ea44f?style=for-the-badge)](#build-instructions)
[![Speed](https://img.shields.io/badge/RTX%204060-1.24%20Gk%2Fs%2024%2F7%20%7C%201.61%20Gk%2Fs%20Peak-FFD33D?style=for-the-badge)](#benchmarks)
[![Spills](https://img.shields.io/badge/PTXAS%20Spills-0%20Bytes-3FB950?style=for-the-badge)](#screenshots)
[![License: GPL v3](https://img.shields.io/badge/License-GPLv3-blue.svg?style=for-the-badge)](LICENSE)

</div>

> [!NOTE]
> **Supported Operating Systems (`Windows & Linux`):**
> - **Windows `x64` (`Windows 7 SP1 / 8 / 8.1 / 10 / 11`):** Ready-to-install **`Setup.exe`** & **`Portable.zip`** in **[Releases](https://github.com/dellcmd/RotorCuda-PRO/releases)** (static `/MT` + `cudart_static.lib`, zero DLLs needed) — see quick commands below or the full **[Windows Guide (`WINDOWS_GUIDE.md`)](WINDOWS_GUIDE.md)**.
> - **Linux `x86_64` (`Ubuntu / Debian / Pop!_OS`):** Native build via `Makefile` with `NVIDIA CUDA Toolkit 12.4+` & `g++-12` (zero external `libgmp` dependency).

---

## Essential Sections

- 🪟 **[Windows Quick Start & Full Guide (`WINDOWS_GUIDE.md`)](#windows-quick-start)**
- 🐧 **[Linux Build Instructions & Makefile Tuning](#build-instructions)**
- 🚀 **[Key Enhancements & All Additions](#key-enhancements)**
- 📊 **[Speed Benchmarks](#benchmarks)**
- 📸 **[Live Build & Runtime Screenshots](#screenshots)**
- 🔑 **[Practical Key Discovery Examples (Verified)](#practical-key-discovery-examples)**
- 📦 **[Multi-Address Mode & BinSort Utility](#multi-address-mode--binsort-utility)**
- 📋 **[Command Reference Tables](#command-reference-table)**
- 🛡️ **[Supervisor Options (`supervisor.py`)](#supervisor-options)**
- 💻 **[Single-Line Run Commands (Linux)](#detailed-command-guide)**
- ❤️ **[Support Developer, Donation & Contact](#support-development)**

---

## Key Enhancements

**RotorCuda-PRO** re-engineers the CUDA compute kernel, finite-field arithmetic pipeline, multi-target verification workflow, and persistent search orchestrator for measurable speed (`+53%` to `+57%` real gain vs original `rotaauto9` on RTX 4060 Laptop GPU, reaching **~95%–97% of physical INT32 silicon capacity**):

| Subsystem / Addition | Full Technical Explanation & Impact |
| :--- | :--- |
| **[`PTX Field Math`](#key-enhancements)** <br> `GPU/GPUMath.h` | $\color{#10B981}{\textbf{\textsf{Zero-Spill 32-Bit PTX Math}}}$ · $\color{#F59E0B}{\textbf{\textsf{PSCKangaroo Port}}}$ <br> <span style="color:#10B981">• Ported `RCGpuUtils.h` `2^256 ≡ 0x1000003D1 (mod P)` reduction into streaming `mad.wide.u32` `rc_reduce_512` (`2` temp regs vs `14`, `-11` instructions/op).<br>• Ported 32-bit **Bernstein-Yang `InvModP`** into `_ModInv` (`16,480 B` stack, **`0 B` spills**).<br>• Removed `: "memory"` clobbers across all PTX macros + branchless `ModNeg256` & `ModSub256`.</span> |
| **[`Hash160 Pipeline`](#key-enhancements)** <br> `GPU/GPUHash.h` | $\color{#10B981}{\textbf{\textsf{7-Round RIPEMD160 Exit}}}$ · $\color{#F59E0B}{\textbf{\textsf{79 Pct Kernel Time}}}$ <br> <span style="color:#10B981">• Optimal **`h2` early exit** after Round 77L / 76R rejects **`99.99999998%`** of keys while skipping 7 full rounds + 2 rotations.<br>• Register-only 33-byte SHA-256 with `static constexpr KC[64]` folding, single-cycle `__funnelshift_r/l`, and `__constant__ c_targetHash[5]`.</span> |
| **[`Fused GPU Kernel`](#key-enhancements)** <br> `GPU/GPUCompute.h` | $\color{#10B981}{\textbf{\textsf{DX-Less Fused Kernel}}}$ · $\color{#F59E0B}{\textbf{\textsf{75 Pct Smaller Stack}}}$ <br> <span style="color:#10B981">• Rebuilt `ComputeKeysCompSEARCH_MODE_SA` without `dx[]` (`65,760 B → 16,480 B`, **`0 B` spills**).<br>• Register prefix accumulator eliminates `512` local-mem loads/group; `__constant__` generator tables (`GRP_SIZE <= 1024`), `GROUPS_PER_STEP=4`, `#pragma unroll 1`.</span> |
| **[`CUDA Async Runtime`](#key-enhancements)** <br> `GPU/GPUEngine.cu` | $\color{#10B981}{\textbf{\textsf{Zero-Waste Pipeline and sm\_120}}}$ · $\color{#F59E0B}{\textbf{\textsf{CUDA 12.8 Blackwell}}}$ <br> <span style="color:#10B981">• Double-buffered `outputBuffer[2]` + dedicated non-blocking `cudaReadbackStream` + zero-waste bounded pipeline drain (`0%` `--prefix` penalty, `+5.5%` to `+12%` jump gain).<br>• Native **Blackwell `sm_120`** Windows x64 codegen (`RTX 5090 / 5080`) alongside `sm_52..sm_89`, `cudaSharedmemCarveoutMaxL1`, and live throughput-weighted Multi-GPU work-stealing.</span> |
| **[`Universal Colored UI`](#screenshots)** <br> `Rotor.cpp` + `AutoMode.cpp` | $\color{#10B981}{\textbf{\textsf{All-Mode Colored Console}}}$ · $\color{#F59E0B}{\textbf{\textsf{64x Faster IntGroup Init}}}$ <br> <span style="color:#10B981">• Full-screen colored console dashboard across **every** command (`-a` Auto-Mode, `--random` / `-r` Async CSPRNG, Direct `--range` scans, Multi-Target `-i`, and CPU `-t`) + **Bright Green Key Discovery & Celebration Box**.<br>• `IntGroup` batched EC point initialization (`370K` threads in `~10 ms`), Zero-Barrier Async Multi-GPU Random (`128` CSPRNG anchors/GPU), and independent `--prefix N -> Prefix.txt` logger.</span> |
| **[`Multi-Target Suite`](#multi-address-mode--binsort-utility)** <br> `Rotor.cpp` + `BinSort/` | $\color{#10B981}{\textbf{\textsf{Multi-Address and BinSort}}}$ · $\color{#A855F7}{\textbf{\textsf{Bundled Toolset}}}$ <br> <span style="color:#10B981">• Parallel scanning of sorted binary `.bin` files containing `20B` Hash160 (`BTC`/`ETH`) or `32B` X-points via Bloom filter + `CheckBinary` binary search.<br>• Includes [`BinSort/`](BinSort/) Python converters and `Introsort` binary sorter.</span> |
| **[`Thermal Supervisor`](#supervisor-options)** <br> `supervisor.py` + `Rotor.h` | $\color{#10B981}{\textbf{\textsf{Non-Destructive Cooldown}}}$ · $\color{#F59E0B}{\textbf{\textsf{Zero Progress Lost}}}$ <br> <span style="color:#10B981">• Sends `SIGUSR1` at `--max-temp 87` to pause GPU launches `25s` with **0% lost batch progress**.<br>• Isolated session (`start_new_session=True`) for clean single `Ctrl+C` exit, `nullptr` init fixing `free(): invalid pointer`, and `Makefile`/`g++-12` fixes.</span> |

---

## Benchmarks

![RotorCuda-PRO Speed Benchmark](assets/speed_benchmark_chart.png)

| Build / Configuration | Measured Performance, Stack, Spills & Speedup |
| :--- | :--- |
| **[`Original + Legacy Script`](#benchmarks)** <br> `Restart Lag` | $\color{#10B981}{\textbf{\textsf{0.81 Gk per sec}}}$ · $\color{#F59E0B}{\textbf{\textsf{Baseline 1.00x}}}$ <br> <span style="color:#10B981">Grid: `128×128` · Stack Frame: `65,760 B` · Time per `2^36` Prefix: `~95 – 100 s`</span> |
| **[`Original Raw Binary`](#benchmarks)** <br> `Auto Grid` | $\color{#10B981}{\textbf{\textsf{0.98 Gk per sec}}}$ · $\color{#F59E0B}{\textbf{\textsf{Gain +21 Pct}}}$ <br> <span style="color:#10B981">Grid: `192×128` · Stack Frame: `65,760 B` · Time per `2^36` Prefix: `~70.1 s`</span> |
| **[`RotorCuda-PRO v2.0`](#benchmarks)** <br> `Sustained 24/7 @ 86°C` | $\color{#10B981}{\textbf{\textsf{1.24 Gk per sec Sustained}}}$ · $\color{#A855F7}{\textbf{\textsf{Gain +53 to +57 Pct}}}$ <br> <span style="color:#10B981">Speed: **`1.24 Gk/s`** hot (`1.28 Gk/s` cool / **`1.61 Gk/s`** peak) · Grid: **`96×256`** · Stack: **`16,480 B`** · PTXAS Spills: **`0 B / 0 B`** · Prefix Time: **`55.2 – 55.5 s`**</span> |

> **Hardware Ceiling:** An RTX 4060 Laptop GPU (`24 SMs × 64 INT32/clk × 2.40 GHz = 3,686 G INT32 ops/s`) requires `~3,100` minimal SASS ops per compressed BTC Hash160 key (`SHA-256` 45% + `RIPEMD-160` 34% + `secp256k1` 21%). `RotorCuda-PRO` runs at **~95%–97% of physical hardware capacity**.

---

## Screenshots

Every command in **RotorCuda-PRO `v2.0.8`** launches the unified, flicker-free colored console dashboard (Linux & Windows `CMD` / PowerShell / Windows Terminal). Below are real runtime captures paired with the exact single-line command used for each mode:

### 1. Persistent Smart Auto-Mode (Without `--prefix` — Zero-Restart + Level-2 Smart Filter)

Scans non-overlapping `2^36` prefix batches at **`1.243 Gk/s`** sustained on RTX 4060 Laptop GPU, automatically skipping weak/low-entropy prefixes and persisting scanned intervals in `smart_history.db`:

```bash
./RotorCuda-PRO -g --gpui 0 -m address --coin BTC -o Found.txt -a --range 400000000000000000:7fffffffffffffffff --batch 1 --filter 2 --edge-skip 0.5 --history smart_history.db 1PWo3JeB9jrGwfHDNpdGK54CRas7fsVzXU
```

![Persistent Smart Auto-Mode Without Prefix](assets/screenshot_ui_automode.jpg)

---

### 2. Persistent Smart Auto-Mode WITH `--prefix 8` (Independent `Prefix.txt` Logger at 0% Speed Loss)

Captures every address matching the first **8 characters** of the target (`1PWo3JeB...`) into an independent `Prefix.txt` file while keeping both **`✓ Last Batch`** and **`★ Last Prefix`** permanently visible on screen without stopping the hunt:

```bash
./RotorCuda-PRO -g --gpui 0 -m address --coin BTC -o Found.txt -a --range 400000000000000000:7fffffffffffffffff --batch 1 --filter 2 --edge-skip 0.5 --prefix 8 --history smart_history.db 1PWo3JeB9jrGwfHDNpdGK54CRas7fsVzXU
```

![Persistent Auto-Mode With --prefix 8](assets/screenshot_ui_prefix8.jpg)

---

### 3. Custom Hex Prefix Width (`--prefix-len 7`) + `--prefix 7` & Instant Interrupted-Batch Resume

Resumes an interrupted `7+11` (`2^44` keys/prefix) batch seamlessly from `resume.state` while logging 7-character partial address hits (`1PWo3Je...`) into `Prefix.txt`:

```bash
./RotorCuda-PRO -g --gpui 0 -m address --coin BTC -o Found.txt -a --range 400000000000000000:7fffffffffffffffff --prefix-len 7 --batch 1 --filter 2 --edge-skip 0.5 --prefix 7 --history smart_history.db 1PWo3JeB9jrGwfHDNpdGK54CRas7fsVzXU
```

![Auto-Mode With --prefix 7 and Instant Resume](assets/screenshot_ui_prefix7_resume.jpg)

---

### 4. Pure Zero-Barrier Async Random Engine (`--random -r 1` Only — Continuous CSPRNG Jumps)

Runs pure OS-CSPRNG random jumps (`128` parallel anchors per GPU, no History DB required — even without `-a`), sustaining **`1.236 Gk/s`** across **11,400+ jumps (`11.47 Trillion` keys)** with zero cross-GPU barrier stalls:

```bash
./RotorCuda-PRO -g --gpui 0 -m address --coin BTC -o Found.txt --random -r 1 --range 400000000000000000:7fffffffffffffffff 1PWo3JeB9jrGwfHDNpdGK54CRas7fsVzXU
```

![Pure CSPRNG Random Engine](assets/screenshot_ui_random.jpg)

---

### 5. Real Key Discovery — Bright Green Result & Celebration Box (`[ ★ KEY FOUND! ]`)

When a target private key is discovered, the dashboard freezes at **`[ ★ KEY FOUND! ]`**, saves clean `WIF` / `HEX` credentials to the output file, and renders the **Bright Emerald Green Celebration & Developer Support Box** right below the dashboard:

```bash
./RotorCuda-PRO -g --gpui 0 -m address --coin BTC -o Found_t3.txt --random -r 1 --range 400000000000000000:400000000fffffffff 1AFR9GmJv741FdXYSLzEsZgumEzfdnQ1sD
```

![Live Key Discovery with Bright Green Result & Celebration Box](assets/screenshot_ui_green_found_box.jpg)

<details>
<summary><b>Additional Runtime & Compilation Captures (Random Hit Capture, PTXAS Zero-Spill Build & Legacy Benchmarks)</b></summary>

![Random Mode Live Discovery Capture](assets/screenshot_ui_random_hit.jpg)
![Benchmark](assets/screenshot_benchmark.png)
![AutoMode](assets/screenshot_automode.png)
![Compile](assets/screenshot_compile.png)
![Verification](assets/screenshot_found.png)

</details>

---

## Practical Key Discovery Examples

All commands below were executed directly on **RTX 4060 Laptop GPU** and recovered exact Private Keys (`HEX`, `WIF`, and Compressed Public Key).

### Example 1 — Single-Address Exact Private Key Recovery (3/3 Verified)

Run any single-line test command directly against range `400000000000000000:4000000000ffffffff`:

```bash
./RotorCuda-PRO -g --gpui 0 --gpux 96,256 -m address --coin BTC -o Found_t1.txt --range 400000000000000000:4000000000ffffffff 12HRoFBkdwkfp1L9oMJvjAoqBwkEUYEk24
```
```bash
./RotorCuda-PRO -g --gpui 0 --gpux 96,256 -m address --coin BTC -o Found_t2.txt --range 400000000000000000:4000000000ffffffff 1PhrWErfuHyu3g8xAjGCyCwaN4BRY5EGUe
```
```bash
./RotorCuda-PRO -g --gpui 0 --gpux 96,256 -m address --coin BTC -o Found_t3.txt --range 400000000000000000:4000000000ffffffff 17kwTfpQE6xbSidXCYX2iCFQcj1uCjqmWH
```

Observed recovery results (also shown in `assets/screenshot_found.png`):
```text
=== TEST 1: Range Start Boundary Key ===
  PubAddress : 12HRoFBkdwkfp1L9oMJvjAoqBwkEUYEk24
  Priv (HEX) : 400000000000000000
  Priv (WIF) : KwDiBf89QgGbjEhKnhXJuH7LrciVrZi3qxGLkchTagWEWqxugkbD
  PubK (HEX) : 03A91D1F5CEE87B7F3081E142018F8AAED79020D47ECFBC8D2C7170923E8BEE8B6

=== TEST 2: Mid-Group Positive/Negative Offset Key ===
  PubAddress : 1PhrWErfuHyu3g8xAjGCyCwaN4BRY5EGUe
  Priv (HEX) : 400000000000123456
  Priv (WIF) : KwDiBf89QgGbjEhKnhXJuH7LrciVrZi3qxGLkchTajYqeucRUVSr
  PubK (HEX) : 03B9BC1007E49D838D8AD13B67D90F4D6BAB784459F8F806EB1D1F9D92F444D17D

=== TEST 3: Multi-Step Cross-Group Key ===
  PubAddress : 17kwTfpQE6xbSidXCYX2iCFQcj1uCjqmWH
  Priv (HEX) : 400000000037654321
  Priv (WIF) : KwDiBf89QgGbjEhKnhXJuH7LrciVrZi3qxGLkchUHaWExqaThmcy
  PubK (HEX) : 0254E0C19B5C8EDDD865D5FB02713501C35004B077352935398716766CDC3028C
```

### Example 2 — Multi-Address Batch Discovery Using `BinSort` + `-m addresses` (3/3 Verified)

1. Save target BTC addresses in `targets.txt` (3 addresses inside `400000000000000000:4000000000ffffffff`):
```text
12AUC5Pg7rGxzQgHsYiEZM6jBPZn89xTsn
1CJyJZS91r1noD8GZ2aS6MDQkZnH6Zbo6h
182w9v7owbP3aK6SdmnFbE42ZH7neeHz4X
```

2. Build `BinSort`, encode Base58 addresses to raw 20-byte Hash160, and sort with `./BinSort 20`:
```bash
cd BinSort && make && python3 BTC_addr_to_hash160.py ../targets.txt ../targets_raw.bin && ./BinSort 20 ../targets_raw.bin ../targets_sorted.bin && cd ..
```

3. Run `RotorCuda-PRO` in `-m addresses` multi-target mode on a single line:
```bash
./RotorCuda-PRO -g --gpui 0 --gpux 96,256 -m addresses --coin BTC -o Found_multi.txt --range 400000000000000000:4000000000ffffffff -i targets_sorted.bin
```

Observed output (`Found_multi.txt` — all **3/3** keys recovered in ~4 seconds at `1.04 – 1.28 Gk/s`):
```text
Loaded       : 3 Bitcoin addresses
SEARCH MODE  : Multi Address
======================================================================================
Priv (WIF): KwDiBf89QgGbjEhKnhXJuH7LrciVrZi3qxGLkchTeNbqsaGwqtQz
Priv (HEX): 40000000000500002A
PubK (HEX): 02923E34528B1731A7E34ECE52B55C4D4901551D349316F143C9776FC9A9B878F1
======================================================================================
Priv (WIF): KwDiBf89QgGbjEhKnhXJuH7LrciVrZi3qxGLkchUsFFq1cYHit17
Priv (HEX): 40000000006500002A
PubK (HEX): 0369ADEBE6079F6544D3F0C05CA1159F29B3C1F853DC2C6F1489E336D032E9A80A
======================================================================================
Priv (WIF): KwDiBf89QgGbjEhKnhXJuH7LrciVrZi3qxGLkchUEM8JQY7WKHf6
Priv (HEX): 40000000003305002A
PubK (HEX): 02F253D0A2720C74BEE38E40515250EEEB05B3854862EC2B956EE61AFF25FB1CD0
```

---

## Multi-Address Mode & BinSort Utility

`RotorCuda-PRO` supports simultaneous high-speed scanning against thousands or millions of Bitcoin Hash160 addresses (`-m addresses`), Ethereum addresses (`-m addresses --coin ETH`), or Bitcoin public key X-coordinates (`-m xpoints`) loaded from a binary `.bin` file via `-i`.

> [!IMPORTANT]
> **Mandatory Binary Sorting Rule (`BinSort`):** `GPUEngine::CheckBinary` uses **Binary Search (`memcmp`)** to confirm Bloom-filter hits. An unsorted `.bin` file generated directly by `BTC_addr_to_hash160.py` or `ETH_addresses_to_bin.py` **will silently miss valid targets**! Always run `./BinSort 20` (for BTC/ETH 20-byte hashes) or `./BinSort 32` (for 32-byte X-points) before scanning.

| Component inside [`BinSort/`](BinSort/) | Full Role, Format & Usage Instructions |
| :--- | :--- |
| **[`BTC_addr_to_hash160.py`](BinSort/BTC_addr_to_hash160.py)** | $\color{#10B981}{\textbf{\textsf{BTC Base58 to Hash160}}}$ <br> <span style="color:#10B981">Decodes P2PKH Base58 BTC addresses (one per line) into packed 20-byte RIPEMD-160 hashes (requires `pip3 install base58`).</span> <br> $\color{#A855F7}{\textbf{\textsf{Run}}}$ `python3 BTC_addr_to_hash160.py BTC.txt raw.bin` |
| **[`ETH_addresses_to_bin.py`](BinSort/ETH_addresses_to_bin.py)** | $\color{#10B981}{\textbf{\textsf{ETH Hex to 20B Binary}}}$ <br> <span style="color:#10B981">Converts 42-character `0x...` Ethereum addresses into raw 20-byte binary records.</span> <br> $\color{#A855F7}{\textbf{\textsf{Run}}}$ `python3 ETH_addresses_to_bin.py ETH.txt raw_eth.bin` |
| **[`BinSort.cpp`](BinSort/BinSort.cpp)** <br> [`Makefile`](BinSort/Makefile) | $\color{#10B981}{\textbf{\textsf{Introsort Binary Sorter}}}$ <br> <span style="color:#10B981">Sorts fixed-width records lexicographically so `RotorCuda-PRO` Bloom + `CheckBinary` binary search never drops entries (`20` for Hash160, `32` for X-points).</span> <br> $\color{#A855F7}{\textbf{\textsf{Run}}}$ `make && ./BinSort 20 raw.bin sorted.bin` |
| **[`BinSort.vcxproj`](BinSort/BinSort.vcxproj)** <br> [`README.md`](BinSort/README.md) | $\color{#10B981}{\textbf{\textsf{Project Files and Guide}}}$ <br> <span style="color:#10B981">Includes Visual Studio project files and upstream binary conversion reference notes.</span> |

---

## Windows Quick Start

Download **`RotorCuda-PRO-v2.0-Windows-x64-Setup.exe`** (Installer) or **`Portable.zip`** from **[Releases](https://github.com/dellcmd/RotorCuda-PRO/releases)** (zero DLLs needed — double-click `Start_Puzzle71_AutoMode.bat` or run directly in `CMD`):

```bat
REM 1. Check NVIDIA GPU & self-test
RotorCuda-PRO.exe -l && RotorCuda-PRO.exe -c

REM 2. Start 24/7 Persistent Auto-Mode (Puzzle 71 — single GPU or --gpui 0,1,2,3 for Multi-GPU)
RotorCuda-PRO.exe -g --gpui 0 -m address --coin BTC -o Found.txt -a --range 400000000000000000:7fffffffffffffffff --batch 1 --filter 2 --edge-skip 0.5 --history smart_history.db 1PWo3JeB9jrGwfHDNpdGK54CRas7fsVzXU

REM 3. Persistent Auto-Mode + Independent Partial-Address Prefix Logger (--prefix 8 -> Prefix.txt)
RotorCuda-PRO.exe -g --gpui 0 -m address --coin BTC -o Found.txt -a --range 400000000000000000:7fffffffffffffffff --batch 1 --filter 2 --edge-skip 0.5 --prefix 8 --history smart_history.db 1PWo3JeB9jrGwfHDNpdGK54CRas7fsVzXU

REM 4. Pure Zero-Barrier Async Random Engine (--random -r 50, works with 1 to 16 mixed GPUs)
RotorCuda-PRO.exe -g --gpui 0 -m address --coin BTC -o Found.txt --random -r 50 --range 400000000000000000:7fffffffffffffffff --prefix 8 1PWo3JeB9jrGwfHDNpdGK54CRas7fsVzXU

REM 5. Multi-Address mode (sort first with BinSort.exe 20)
BinSort\BinSort.exe 20 targets_raw.bin targets_sorted.bin && RotorCuda-PRO.exe -g --gpui 0 -m addresses --coin BTC -o Found_Multi.txt --range 400000000000000000:4000000000ffffffff -i targets_sorted.bin
```

> 👉 **Full Windows Documentation (Launchers, Supervisor Thermal Guard, Multi-GPU, CPU Mode, Local Build & Troubleshooting):** **[`WINDOWS_GUIDE.md`](WINDOWS_GUIDE.md)**

---

## Build Instructions

#### Prerequisites (`Ubuntu / Debian / Pop!_OS Linux x86_64`)
```bash
sudo apt update && sudo apt install -y build-essential g++-12 nvidia-cuda-toolkit python3 python3-pip && pip3 install base58
```

#### Architecture Build Commands
| GPU Architecture / Target | Single-Line Build Command & Notes |
| :--- | :--- |
| **[`RTX 40xx — Ada`](#architecture-build-commands)** <br> `sm_89` | $\color{#10B981}{\textbf{\textsf{Default Recommended Build}}}$ <br> <span style="color:#10B981">Optimal register & clock codegen for RTX 4060 / 4070 / 4080 / 4090:</span> <br> `make clean && make -j8` |
| **[`RTX 50xx — Blackwell`](#architecture-build-commands)** <br> `sm_120` | $\color{#10B981}{\textbf{\textsf{Blackwell GPU Build}}}$ <br> <span style="color:#10B981">Requires CUDA 12.8+ for RTX 5070 / 5080 / 5090:</span> <br> `make clean && make -j8 GPU_ARCH="-gencode=arch=compute_120,code=sm_120"` |
| **[`RTX 30xx — Ampere`](#architecture-build-commands)** <br> `sm_86` | $\color{#10B981}{\textbf{\textsf{Ampere GPU Build}}}$ <br> <span style="color:#10B981">Tuned for RTX 3060 / 3070 / 3080 / 3090:</span> <br> `make clean && make -j8 GPU_ARCH="-gencode=arch=compute_86,code=sm_86"` |
| **[`RTX 20xx / GTX 16xx`](#architecture-build-commands)** <br> `sm_75` | $\color{#10B981}{\textbf{\textsf{Turing GPU Build}}}$ <br> <span style="color:#10B981">Tuned for RTX 2060 / 2080 Ti / GTX 1660:</span> <br> `make clean && make -j8 GPU_ARCH="-gencode=arch=compute_75,code=sm_75"` |
| **[`Multi-GPU Fat Binary`](#architecture-build-commands)** <br> `sm_75, sm_86, sm_89` | $\color{#10B981}{\textbf{\textsf{Portable Multi-Arch Build}}}$ <br> <span style="color:#10B981">Combined binary supporting RTX 20xx, 30xx, and 40xx simultaneously:</span> <br> `make clean && make -j8 GPU_ARCH="-gencode=arch=compute_75,code=sm_75 -gencode=arch=compute_86,code=sm_86 -gencode=arch=compute_89,code=sm_89"` |
| **[`CPU-Only Build`](#architecture-build-commands)** <br> `gpu=0` | $\color{#10B981}{\textbf{\textsf{Host CPU SSE Binary}}}$ <br> <span style="color:#10B981">Standalone CPU build without CUDA toolkit dependency:</span> <br> `make clean && make -j8 gpu=0` |
| **[`BinSort Utility`](#multi-address-mode--binsort-utility)** <br> `BinSort/` | $\color{#10B981}{\textbf{\textsf{Multi-Target Sorter Build}}}$ <br> <span style="color:#10B981">Compiles the binary target sorter required for `-m addresses` and `-m xpoints`:</span> <br> `cd BinSort && make && cd ..` |

#### `Makefile` Tuning Variables
| `Makefile` Variable | Default Value & Complete Explanation |
| :--- | :--- |
| **[`GPU_ARCH`](#makefile-tuning-variables)** | $\color{#10B981}{\textbf{\textsf{Target CUDA SM Arch}}}$ · $\color{#F59E0B}{\textbf{\textsf{Default}}}$ `sm_89` <br> <span style="color:#10B981">Target CUDA SM compute capability (`-gencode=arch=compute_XX,code=sm_XX`). Match your GPU generation for maximum clock and register efficiency.</span> |
| **[`GRP_SIZE`](#makefile-tuning-variables)** | $\color{#10B981}{\textbf{\textsf{Group Batch Size}}}$ · $\color{#F59E0B}{\textbf{\textsf{Default}}}$ `1024` <br> <span style="color:#10B981">Points evaluated per modular inverse (`1024` fits generator tables inside 1-cycle `__constant__` cache).</span> |
| **[`GROUPS_PER_STEP`](#makefile-tuning-variables)** | $\color{#10B981}{\textbf{\textsf{Groups per Kernel Launch}}}$ · $\color{#F59E0B}{\textbf{\textsf{Default}}}$ `4` <br> <span style="color:#10B981">Consecutive groups executed per launch (`Step = 4096` keys/thread) while keeping `sx`/`sy` hot in registers.</span> |
| **[`MAXRREG`](#makefile-tuning-variables)** | $\color{#10B981}{\textbf{\textsf{Max Thread Registers}}}$ · $\color{#F59E0B}{\textbf{\textsf{Default}}}$ `128` <br> <span style="color:#10B981">Maximum registers per GPU thread (`128` enforces `0 bytes` spill and optimal SM occupancy on Ada).</span> |
| **[`gpu`](#makefile-tuning-variables)** | $\color{#10B981}{\textbf{\textsf{Enable CUDA Build}}}$ · $\color{#F59E0B}{\textbf{\textsf{Default}}}$ `1` <br> <span style="color:#10B981">Set `gpu=1` for CUDA+CPU binary or `gpu=0` for standalone CPU build.</span> |
| **[`CXX` / `NVCC`](#makefile-tuning-variables)** | $\color{#10B981}{\textbf{\textsf{Compiler Overrides}}}$ · $\color{#F59E0B}{\textbf{\textsf{Default}}}$ `g++-12` / `nvcc` <br> <span style="color:#10B981">Host C++ compiler and CUDA compiler binary paths used during build.</span> |

---

## Command Reference Table

### 1. Core Hardware, Search & Target Flags (`./RotorCuda-PRO`)
| Flag / Option | Full Description, Long Form, Default & Usage |
| :--- | :--- |
| **[`-g` / `--gpu`](#command-reference-table)** | $\color{#10B981}{\textbf{\textsf{Enable CUDA GPU Mode}}}$ · $\color{#F59E0B}{\textbf{\textsf{Default}}}$ `off` <br> <span style="color:#10B981">Runs key search on NVIDIA CUDA GPU(s) and automatically disables CPU worker threads while active.</span> |
| **[`--gpui`](#command-reference-table)** `[ids]` | $\color{#10B981}{\textbf{\textsf{Select GPU Device IDs}}}$ · $\color{#F59E0B}{\textbf{\textsf{Default}}}$ `0` <br> <span style="color:#10B981">Comma-separated list of CUDA GPU indices to run in parallel.</span> · $\color{#A855F7}{\textbf{\textsf{Example}}}$ `--gpui 0,1` |
| **[`--gpux`](#command-reference-table)** `[gx,gy]` | $\color{#10B981}{\textbf{\textsf{Set CUDA Grid Size}}}$ · $\color{#F59E0B}{\textbf{\textsf{Default}}}$ `4×SM,256` <br> <span style="color:#10B981">Sets `blocks,threadsPerBlock` per GPU (threads must be a multiple of 32; `96,256` is optimal on RTX 4060; `-1` width uses auto-grid).</span> |
| **[`-m` / `--mode`](#command-reference-table)** <br> `[MODE]` | $\color{#10B981}{\textbf{\textsf{Select Search Mode}}}$ · $\color{#F59E0B}{\textbf{\textsf{Default}}}$ `address` <br> <span style="color:#10B981">• `address` : Single BTC/ETH address at end of command<br>• `addresses` : Multiple sorted `20B` Hash160 targets via `-i`<br>• `xpoint` / `xpoints` : Single or sorted multi `32B` pubkey X targets</span> |
| **[`--coin`](#command-reference-table)** `[COIN]` | $\color{#10B981}{\textbf{\textsf{Select Cryptocurrency}}}$ · $\color{#F59E0B}{\textbf{\textsf{Default}}}$ `BTC` <br> <span style="color:#10B981">`BTC` supports `address`, `addresses`, `xpoint`, `xpoints`. `ETH` supports `address`, `addresses` (forces uncompressed + disables SSE).</span> |
| **[`-u` / `--uncomp`](#command-reference-table)** | $\color{#10B981}{\textbf{\textsf{Uncompressed Keys Only}}}$ · $\color{#F59E0B}{\textbf{\textsf{Default}}}$ `off` <br> <span style="color:#10B981">Searches uncompressed public keys only (default without `-u` or `-b` is compressed BTC).</span> |
| **[`-b` / `--both`](#command-reference-table)** | $\color{#10B981}{\textbf{\textsf{Compressed and Uncomp}}}$ · $\color{#F59E0B}{\textbf{\textsf{Default}}}$ `off` <br> <span style="color:#10B981">Checks both compressed and uncompressed public keys simultaneously.</span> |
| **[`--range`](#command-reference-table)** <br> `[SPACE]` | $\color{#10B981}{\textbf{\textsf{Hex Keyspace Interval}}}$ · $\color{#F59E0B}{\textbf{\textsf{Optional}}}$ <br> <span style="color:#10B981">Defines hexadecimal start/end bounds divided evenly across threads (see `--range` syntax table below).</span> |
| **[`-o` / `--out`](#command-reference-table)** <br> `[FILE]` | $\color{#10B981}{\textbf{\textsf{Output Results File}}}$ · $\color{#F59E0B}{\textbf{\textsf{Default}}}$ `Found.txt` <br> <span style="color:#10B981">Appends discovered Private Key (`HEX` / `WIF`), Public Key, and Address to this file.</span> |
| **[`-i` / `--in`](#command-reference-table)** <br> `[FILE]` | $\color{#10B981}{\textbf{\textsf{Sorted Binary Input}}}$ · $\color{#F59E0B}{\textbf{\textsf{Multi-Mode}}}$ <br> <span style="color:#10B981">Reads **sorted** `.bin` Hash160 (`20B`) or X-point (`32B`) targets prepared with `BinSort` for `addresses` / `xpoints`.</span> |
| **[`-t` / `--thread`](#command-reference-table)** <br> `[N]` | $\color{#10B981}{\textbf{\textsf{CPU Worker Threads}}}$ · $\color{#F59E0B}{\textbf{\textsf{Default}}}$ `All Cores` <br> <span style="color:#10B981">Number of CPU threads for CPU-only runs (cannot be combined simultaneously with `-g`).</span> |
| **[`-r` / `--rkey`](#command-reference-table)** <br> `[N]` | $\color{#10B981}{\textbf{\textsf{Random Key Reload}}}$ · $\color{#F59E0B}{\textbf{\textsf{Default}}}$ `0 (off)` <br> <span style="color:#10B981">Reloads a fresh random starting private key every `N` billion keys (`-r 10` = every 10B keys).</span> |
| **[`-n` / `--next`](#command-reference-table)** <br> `[N]` | $\color{#10B981}{\textbf{\textsf{Checkpoint or Min Bit}}}$ · $\color{#F59E0B}{\textbf{\textsf{Default}}}$ `0 / 252` <br> <span style="color:#10B981">In `--range` mode: checkpoint save interval in minutes. In random mode: minimum bit length (e.g. `-n 71`).</span> |
| **[`-z` / `--zet`](#command-reference-table)** <br> `[N]` | $\color{#10B981}{\textbf{\textsf{Random Max Bit Length}}}$ · $\color{#F59E0B}{\textbf{\textsf{Default}}}$ `0 (off)` <br> <span style="color:#10B981">Pairs with `-n` in random mode to bound bit-length span.</span> · $\color{#A855F7}{\textbf{\textsf{Example}}}$ `-n 71 -z 74` |
| **[`-d` / `--display`](#command-reference-table)** <br> `[0,1]` | $\color{#10B981}{\textbf{\textsf{Console Display Mode}}}$ · $\color{#F59E0B}{\textbf{\textsf{Default}}}$ `1` <br> <span style="color:#10B981">`1` prints full per-second status lines; `0` enables compact output for large multi-GPU rigs.</span> |
| **[`-l` / `--list`](#command-reference-table)** | $\color{#10B981}{\textbf{\textsf{List CUDA Devices}}}$ <br> <span style="color:#10B981">Prints all detected CUDA GPUs, SM core counts, compute capability, and VRAM size, then exits.</span> |
| **[`-c` / `--check`](#command-reference-table)** | $\color{#10B981}{\textbf{\textsf{Run Math Self-Check}}}$ <br> <span style="color:#10B981">Verifies `Secp256K1` elliptic-curve math and 256-bit `Int` arithmetic on CPU and exits.</span> |
| **[`-v` / `--version`](#command-reference-table)** | $\color{#10B981}{\textbf{\textsf{Print Build Version}}}$ <br> <span style="color:#10B981">Displays `Rotor-Cuda vPRO v2.0 (RotorCuda-PRO)` version banner and exits.</span> |
| **[`-h` / `--help`](#command-reference-table)** | $\color{#10B981}{\textbf{\textsf{Display CLI Help}}}$ <br> <span style="color:#10B981">Prints built-in CLI flags summary and usage examples, then exits.</span> |

### 2. Persistent Auto-Mode & Smart Filter Flags (`-a`)
| Flag / Option | Full Description, Default & Usage |
| :--- | :--- |
| **[`-a` / `--auto`](#2-persistent-auto-mode--smart-filter-flags--a)** | $\color{#10B981}{\textbf{\textsf{Persistent Auto-Mode}}}$ · $\color{#F59E0B}{\textbf{\textsf{Default}}}$ `off` <br> <span style="color:#10B981">Keeps CUDA GPU initialized in memory across random non-overlapping prefix batches (`< 8 ms` switch) with instant `resume.state` recovery.</span> |
| **[`--batch`](#2-persistent-auto-mode--smart-filter-flags--a)** `[N]` | $\color{#10B981}{\textbf{\textsf{Prefixes per Batch}}}$ · $\color{#F59E0B}{\textbf{\textsf{Default}}}$ `1` <br> <span style="color:#10B981">Number of prefixes scanned per batch (`1` prefix at 9 hex digits = `2^36` keys ≈ `55.5s` on RTX 4060).</span> |
| **[`--prefix-len`](#2-persistent-auto-mode--smart-filter-flags--a)** <br> `[N]` | $\color{#10B981}{\textbf{\textsf{Hex Prefix Width}}}$ · $\color{#F59E0B}{\textbf{\textsf{Default}}}$ `0 (auto)` <br> <span style="color:#10B981">Sets hex prefix width (`9` for Puzzle 71); `0` auto-detects from `smart_history.db` or defaults to `9`.</span> |
| **[`--filter`](#2-persistent-auto-mode--smart-filter-flags--a)** <br> `0` / `1` / `2` | $\color{#10B981}{\textbf{\textsf{Smart Weak-Prefix Filter}}}$ · $\color{#F59E0B}{\textbf{\textsf{Default}}}$ `2` <br> <span style="color:#10B981">Pass ONE digit (`0`, `1`, or `2`):<br>• `0` : Off (uniform random gap selection across full effective range)<br>• `1` : Standard (rejects digits-only, letters-only, 3+ repeats `aaa`, 4+ sequential `1234`)<br>• `2` : Strict Smart Filter (adds Shannon entropy `>= 2.25`, distinct hex `>= 5`, no `ababab`, Hamming `[10..24]` of 34 bits)</span> |
| **[`--edge-skip`](#2-persistent-auto-mode--smart-filter-flags--a)** <br> `[P]` | $\color{#10B981}{\textbf{\textsf{Extreme Tail Exclusion}}}$ · $\color{#F59E0B}{\textbf{\textsf{Default}}}$ `0.5` <br> <span style="color:#10B981">Excludes bottom `P%` and top `P%` extreme boundary prefixes from `--range` (`0` disables).</span> |
| **[`--history`](#2-persistent-auto-mode--smart-filter-flags--a)** <br> `[FILE]` | $\color{#10B981}{\textbf{\textsf{Scanned Interval DB}}}$ · $\color{#F59E0B}{\textbf{\textsf{Default}}}$ `smart_history.db` <br> <span style="color:#10B981">Append-only interval history database with `O(log N)` weighted gap selection and atomic compaction every 50 batches and on clean exit.</span> |
| **[`--prefix`](#2-persistent-auto-mode--smart-filter-flags--a)** <br> `[N]` | $\color{#10B981}{\textbf{\textsf{Address Prefix Logger}}}$ · $\color{#F59E0B}{\textbf{\textsf{Default}}}$ `0 (off)` <br> <span style="color:#10B981">Inside `-m address`, captures and saves every address matching the first `N` characters of the target (`4` to `33`, e.g. `7`, `8`, `11`, `15`) into an independent `Prefix.txt` file via CPU verification **without stopping** the hunt for the full target address.</span> |
| **[`--prefix-out`](#2-persistent-auto-mode--smart-filter-flags--a)** <br> `[FILE]` | $\color{#10B981}{\textbf{\textsf{Prefix Log Output File}}}$ · $\color{#F59E0B}{\textbf{\textsf{Default}}}$ `Prefix.txt` <br> <span style="color:#10B981">Custom independent output filename for partial address prefix matches captured by `--prefix N`.</span> |
| **[`--random`](#2-persistent-auto-mode--smart-filter-flags--a)** | $\color{#10B981}{\textbf{\textsf{CSPRNG Random Jumps}}}$ · $\color{#F59E0B}{\textbf{\textsf{Default}}}$ `off` <br> <span style="color:#10B981">Enables continuous OS-CSPRNG random jumps inside `-a` (64 parallel anchors per GPU every `-r N` billion keys) across `--range` or full 256-bit space, fully compatible with `--prefix N`, Multi-GPU, and the fixed colored dashboard.</span> |

### 3. `--range` Format Reference
| Range Syntax | Meaning & Ready Example |
| :--- | :--- |
| **[`START:END`](#3---range-format-reference)** | $\color{#10B981}{\textbf{\textsf{Exact Hex Interval}}}$ <br> <span style="color:#10B981">Scans inclusive hexadecimal interval `[START, END]`.</span> <br> $\color{#A855F7}{\textbf{\textsf{Example}}}$ `--range 400000000000000000:7fffffffffffffffff` |
| **[`START:+COUNT`](#3---range-format-reference)** | $\color{#10B981}{\textbf{\textsf{Start Plus Hex Count}}}$ <br> <span style="color:#10B981">Scans `COUNT` hexadecimal keys starting from `START`.</span> <br> $\color{#A855F7}{\textbf{\textsf{Example}}}$ `--range 400000000000000000:+fffffffff` |
| **[`START`](#3---range-format-reference)** | $\color{#10B981}{\textbf{\textsf{Fixed Span From Start}}}$ <br> <span style="color:#10B981">Scans `0xFFFFFFFFFFFF` keys starting from `START`.</span> <br> $\color{#A855F7}{\textbf{\textsf{Example}}}$ `--range 400000000000000000` |
| **[`:END`](#3---range-format-reference)** | $\color{#10B981}{\textbf{\textsf{From Key 1 to End}}}$ <br> <span style="color:#10B981">Scans from key `1` up to `END`.</span> <br> $\color{#A855F7}{\textbf{\textsf{Example}}}$ `--range :ffffffffffff` |
| **[`:+COUNT`](#3---range-format-reference)** | $\color{#10B981}{\textbf{\textsf{Count From Key 1}}}$ <br> <span style="color:#10B981">Scans `COUNT` hexadecimal keys starting from key `1`.</span> <br> $\color{#A855F7}{\textbf{\textsf{Example}}}$ `--range :+100000000` |

---

## Supervisor Options

Use `python3 supervisor.py` to launch `./RotorCuda-PRO -a` with automatic thermal protection (`SIGUSR1`) and crash recovery:

| Supervisor Flag | Full Description, Default & Usage |
| :--- | :--- |
| **[`--target`](#supervisor-options)** <br> `[ADDR]` | $\color{#10B981}{\textbf{\textsf{Target BTC Address}}}$ · $\color{#F59E0B}{\textbf{\textsf{Default}}}$ `1PWo3JeB9jrGwfHDNpdGK54CRas7fsVzXU` <br> <span style="color:#10B981">Bitcoin address passed to `RotorCuda-PRO`.</span> |
| **[`--range`](#supervisor-options)** <br> `[START:END]` | $\color{#10B981}{\textbf{\textsf{Global Search Bounds}}}$ · $\color{#F59E0B}{\textbf{\textsf{Default}}}$ `400000000000000000:7fffffffffffffffff` <br> <span style="color:#10B981">Hexadecimal keyspace bounds passed to `-a` persistent auto-mode.</span> |
| **[`--gpui`](#supervisor-options)** `[IDS]` | $\color{#10B981}{\textbf{\textsf{GPU Device Indices}}}$ · $\color{#F59E0B}{\textbf{\textsf{Default}}}$ `0` <br> <span style="color:#10B981">CUDA GPU device ID(s) monitored by `nvidia-smi` and passed via `--gpui`.</span> |
| **[`--gpux`](#supervisor-options)** <br> `[GX,GY]` | $\color{#10B981}{\textbf{\textsf{CUDA Kernel Grid}}}$ · $\color{#F59E0B}{\textbf{\textsf{Default}}}$ `96,256` <br> <span style="color:#10B981">CUDA grid configuration passed through `--gpux`.</span> |
| **[`--batch`](#supervisor-options)** `[N]` | $\color{#10B981}{\textbf{\textsf{Prefixes per Batch}}}$ · $\color{#F59E0B}{\textbf{\textsf{Default}}}$ `1` <br> <span style="color:#10B981">`1` is recommended for per-prefix smart filtering and rapid resume checkpoints.</span> |
| **[`--prefix-len`](#supervisor-options)** <br> `[N]` | $\color{#10B981}{\textbf{\textsf{Prefix Width Override}}}$ · $\color{#F59E0B}{\textbf{\textsf{Default}}}$ `0 (auto)` <br> <span style="color:#10B981">Overrides auto-detected hex prefix width when set above `0`.</span> |
| **[`--filter`](#supervisor-options)** <br> `0` / `1` / `2` | $\color{#10B981}{\textbf{\textsf{Smart Filter Level}}}$ · $\color{#F59E0B}{\textbf{\textsf{Default}}}$ `2` <br> <span style="color:#10B981">Selects weak-prefix exclusion strictness — pass one digit (`2` recommended).</span> |
| **[`--edge-skip`](#supervisor-options)** <br> `[P]` | $\color{#10B981}{\textbf{\textsf{Edge Skip Percent}}}$ · $\color{#F59E0B}{\textbf{\textsf{Default}}}$ `0.5` <br> <span style="color:#10B981">Percentage trimmed from both extreme start and end boundaries.</span> |
| **[`--history`](#supervisor-options)** <br> `[FILE]` | $\color{#10B981}{\textbf{\textsf{History DB File}}}$ · $\color{#F59E0B}{\textbf{\textsf{Default}}}$ `smart_history.db` <br> <span style="color:#10B981">Persistent database path storing merged scanned prefix intervals.</span> |
| **[`--max-temp`](#supervisor-options)** <br> `[C]` | $\color{#10B981}{\textbf{\textsf{Thermal Guard Limit}}}$ · $\color{#F59E0B}{\textbf{\textsf{Default}}}$ `87` <br> <span style="color:#10B981">Polls `nvidia-smi` across all active GPUs every 30s; sends non-destructive pause (`SIGUSR1` / Win32 Event) cooling 25s at limit with **0% lost progress** (`0` disables).</span> |
| **[`--prefix`](#supervisor-options)** <br> `[N]` | $\color{#10B981}{\textbf{\textsf{Prefix Capture Length}}}$ · $\color{#F59E0B}{\textbf{\textsf{Default}}}$ `0 (off)` <br> <span style="color:#10B981">Forwards `--prefix N` and optional `--prefix-out Prefix.txt` to log partial target address matches while continuing the hunt.</span> |
| **[`--random`](#supervisor-options)** <br> `[-r N]` | $\color{#10B981}{\textbf{\textsf{Random Jump Mode}}}$ · $\color{#F59E0B}{\textbf{\textsf{Default}}}$ `off` <br> <span style="color:#10B981">Forwards `--random` and `-r N` (billion keys per jump) for supervised continuous CSPRNG random hunting with thermal protection.</span> |

---

## Detailed Command Guide

Every command below is formatted on **one single uninterrupted line** for direct copy-paste execution.

### 1. Inspect Hardware & Run Math Self-Check
```bash
./RotorCuda-PRO -l && ./RotorCuda-PRO -c
```

### 2. Recommended 24/7 Persistent Hunt with Thermal Guard (Puzzle 71)
```bash
python3 supervisor.py
```
Custom single-line override (e.g., thermal guard at `82°C`):
```bash
python3 supervisor.py --target 1PWo3JeB9jrGwfHDNpdGK54CRas7fsVzXU --range 400000000000000000:7fffffffffffffffff --gpui 0 --gpux 96,256 --batch 1 --filter 2 --edge-skip 0.5 --history smart_history.db --max-temp 82
```
> **Clean Stop & Instant Resume:** Press `Ctrl+C` **once** — `supervisor.py` isolates the process session so `RotorCuda-PRO` completes the active kernel step (~0.1s), saves `resume.state` + compacts `smart_history.db`, and exits cleanly. Re-running resumes the exact unfinished chunk immediately.

### 3. Direct Native C++ Persistent Auto-Mode (Without & With `--prefix`)
```bash
./RotorCuda-PRO -g --gpui 0 --gpux 96,256 -m address --coin BTC -o Found.txt -a --range 400000000000000000:7fffffffffffffffff --batch 1 --filter 2 --edge-skip 0.5 --history smart_history.db 1PWo3JeB9jrGwfHDNpdGK54CRas7fsVzXU
```
```bash
./RotorCuda-PRO -g --gpui 0 --gpux 96,256 -m address --coin BTC -o Found.txt -a --range 400000000000000000:7fffffffffffffffff --batch 1 --filter 2 --edge-skip 0.5 --prefix 8 --history smart_history.db 1PWo3JeB9jrGwfHDNpdGK54CRas7fsVzXU
```

### 4. Multi-GPU Persistent Auto-Mode & Zero-Barrier Async `--random` Mode
```bash
./RotorCuda-PRO -g --gpui 0,1 -m address --coin BTC -o Found.txt -a --range 400000000000000000:7fffffffffffffffff --batch 8 --filter 2 --edge-skip 0.5 --prefix 8 --history smart_history.db 1PWo3JeB9jrGwfHDNpdGK54CRas7fsVzXU
```
```bash
./RotorCuda-PRO -g --gpui 0,1 -m address --coin BTC -o Found.txt --random -r 50 --range 400000000000000000:7fffffffffffffffff --prefix 8 1PWo3JeB9jrGwfHDNpdGK54CRas7fsVzXU
```

### 5. Multi-Address Mode with Sorted `.bin` File (`BinSort` + `-m addresses`)
Convert and sort targets first (once per target list):
```bash
cd BinSort && make && python3 BTC_addr_to_hash160.py ../targets.txt ../targets_raw.bin && ./BinSort 20 ../targets_raw.bin ../targets_sorted.bin && cd ..
```
Run continuous scan across a small test range (without `-a`, scans full range and collects every matching target inside it):
```bash
./RotorCuda-PRO -g --gpui 0 --gpux 96,256 -m addresses --coin BTC -o Found.txt --range 400000000000000000:4000000000ffffffff -i targets_sorted.bin
```
Run Multi-Address scan in Persistent Auto-Mode across Puzzle 71 (`-a`):
```bash
./RotorCuda-PRO -g --gpui 0 --gpux 96,256 -m addresses --coin BTC -o Found.txt -a --range 400000000000000000:7fffffffffffffffff --batch 1 --filter 2 --edge-skip 0.5 --history smart_history.db -i targets_sorted.bin
```

### 6. Single-Prefix Benchmark (`2^36` = 68.7B Keys) & Ethereum Search
```bash
./RotorCuda-PRO -g --gpui 0 --gpux 96,256 -m address --coin BTC -o /tmp/bench.txt --range 400000000000000000:400000000fffffffff 1PWo3JeB9jrGwfHDNpdGK54CRas7fsVzXU
```
```bash
./RotorCuda-PRO -g --gpui 0 -m address --coin ETH -o Found_ETH.txt --range 1:+ffffffffffff 0xYourTargetEthAddress
```

---

## Support Development

If **RotorCuda-PRO** accelerates your research or saves GPU hours, please consider giving the repository a **Star ⭐** or supporting ongoing CUDA development and hardware benchmarking:

- **Bitcoin (BTC — Bech32):**
  ```text
  bc1qsca4zt69ny9hc54wqd4neu6eu2shh2cr8ezfn0
  ```

### Contact & Links
- **Telegram:** [@Dellcmd](https://t.me/Dellcmd)
- **GitHub:** [@dellcmd](https://github.com/dellcmd) &nbsp;|&nbsp; Related Project: **[Point-PSCKangaroo-v1](https://github.com/dellcmd/Point-PSCKangaroo-v1)**

### License & Credits
Licensed under **GPLv3** ([LICENSE](LICENSE)). Built upon **Jean-Luc Pons** (`VanitySearch`) and **Mehdi256** (`Rotor-Cuda`), incorporating streaming PTX reduction and 32-bit Bernstein-Yang `InvModP` techniques derived from **RetiredCoder** (`RCKangaroo` / `RCGpuUtils.h`) and **PSCKangaroo**.

> **Disclaimer:** Provided strictly for educational, benchmarking, and cryptographic research purposes. Use responsibly and in compliance with applicable laws.
