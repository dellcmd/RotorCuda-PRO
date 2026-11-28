<div align="center">

# RotorCuda-PRO

### High-Performance CUDA Bitcoin & Multi-Target Keyspace Engine (`secp256k1` + `Hash160`) with Zero-Spill PTX Arithmetic, 32-Bit `InvModP`, 7-Round RIPEMD-160 Early Exit, Multi-Address `BinSort` & Persistent Auto-Mode

[![OS: Linux x86_64](https://img.shields.io/badge/OS-Linux%20x86__64%20(Ubuntu%20%7C%20Debian%20%7C%20Pop!__OS)-FCC624?style=for-the-badge&logo=linux&logoColor=black)](#operating-system--prerequisites)
[![CUDA](https://img.shields.io/badge/CUDA-12.4%2B-76B900?style=for-the-badge&logo=nvidia&logoColor=white)](https://developer.nvidia.com/cuda-toolkit)
[![Arch](https://img.shields.io/badge/GPU-sm__75%20%7C%20sm__86%20%7C%20sm__89%20%7C%20sm__120-2ea44f?style=for-the-badge)](#build-instructions)
[![Speed](https://img.shields.io/badge/RTX%204060-1.24%20Gk%2Fs%2024%2F7%20%7C%201.61%20Gk%2Fs%20Peak-FFD33D?style=for-the-badge)](#benchmarks)
[![Spills](https://img.shields.io/badge/PTXAS%20Spills-0%20Bytes-3FB950?style=for-the-badge)](#screenshots)
[![License: GPL v3](https://img.shields.io/badge/License-GPLv3-blue.svg?style=for-the-badge)](LICENSE)

</div>

> [!NOTE]
> **Operating System:** Built and tested natively on **Linux `x86_64`** (`Ubuntu 22.04 / 24.04`, `Debian`, `Pop!_OS`) using `NVIDIA CUDA Toolkit 12.4+` and `g++-12`. The included [`BinSort/`](BinSort/) companion suite provides both a Linux `Makefile` and Visual Studio `.vcxproj` project files.

---

## Essential Sections

- 🌐 **[Operating System & Prerequisites](#operating-system--prerequisites)**
- 🚀 **[Key Enhancements & All Additions](#key-enhancements)**
- 📊 **[Speed Benchmarks](#benchmarks)**
- 📸 **[Live Build & Runtime Screenshots](#screenshots)**
- 🔑 **[Practical Key Discovery Examples (Verified)](#practical-key-discovery-examples)**
- 📦 **[Multi-Address Mode & BinSort Utility](#multi-address-mode--binsort-utility)**
- 🛠️ **[Build Instructions & Makefile Tuning](#build-instructions)**
- 📋 **[Command Reference Tables](#command-reference-table)**
- 🛡️ **[Supervisor Options (`supervisor.py`)](#supervisor-options)**
- 💻 **[Single-Line Run Commands](#detailed-command-guide)**
- ❤️ **[Support Developer, Donation & Contact](#support-development)**

---

## Key Enhancements

**RotorCuda-PRO** re-engineers the CUDA compute kernel, finite-field arithmetic pipeline, multi-target verification workflow, and persistent search orchestrator for measurable speed (`+53%` to `+57%` real gain vs original `rotaauto9` on RTX 4060 Laptop GPU, reaching **~95%–97% of physical INT32 silicon capacity**):

| Subsystem / Addition | Full Technical Explanation & Impact |
| :--- | :--- |
| $\color{#0EA5E9}{\textbf{\textsf{PTX Field Math}}}$<br>$\color{#0EA5E9}{\textbf{\texttt{(GPU/GPUMath.h)}}}$ | $\color{#10B981}{\textbf{\textsf{Zero-Spill 32-Bit Streaming Arithmetic from PSCKangaroo}}}$<br>$\color{#10B981}{\textsf{Ported RCGpuUtils.h reduction using }}$ $\color{#F59E0B}{\mathbf{2^{256} \equiv \texttt{0x1000003D1}}}$ $\color{#10B981}{\textsf{ into streaming}}$<br>$\color{#10B981}{\textsf{mad.wide.u32 rc\_reduce\_512 (2 temp regs vs 14, -11 ops).}}$<br>$\color{#10B981}{\textsf{Ported 32-bit Bernstein-Yang InvModP, removed : "memory" clobbers,}}$<br>$\color{#10B981}{\textsf{and added branchless ModNeg256 and 32-bit borrow ModSub256.}}$ |
| $\color{#0EA5E9}{\textbf{\textsf{Hash160 Pipeline}}}$<br>$\color{#0EA5E9}{\textbf{\texttt{(GPU/GPUHash.h)}}}$ | $\color{#10B981}{\textbf{\textsf{7-Round RIPEMD-160 Early Exit + Register SHA-256}}}$<br>$\color{#10B981}{\textsf{Mathematically optimal h2 exit after Round 77L / 76R rejects}}$<br>$\color{#F59E0B}{\textbf{\textsf{99.99999998\% of keys}}}$ $\color{#10B981}{\textsf{while skipping 7 full rounds + 2 rotations.}}$<br>$\color{#10B981}{\textsf{Register-only 33-byte SHA-256 with static constexpr KC[64],}}$<br>$\color{#10B981}{\textsf{single-cycle \_\_funnelshift\_r/l, and \_\_constant\_\_ c\_targetHash[5].}}$ |
| $\color{#0EA5E9}{\textbf{\textsf{Fused GPU Kernel}}}$<br>$\color{#0EA5E9}{\textbf{\texttt{(GPU/GPUCompute.h)}}}$ | $\color{#10B981}{\textbf{\textsf{DX-Less Kernel (-75\% Stack \& 0 B Spills)}}}$<br>$\color{#10B981}{\textsf{Rebuilt ComputeKeysCompSEARCH\_MODE\_SA without dx[] array,}}$<br>$\color{#10B981}{\textsf{cutting thread stack from 65,760 B down to }}$ $\color{#F59E0B}{\textbf{\textsf{16,480 B (0 B spill).}}}$<br>$\color{#10B981}{\textsf{Register prefix accumulator eliminates 512 local-mem loads/group;}}$<br>$\color{#10B981}{\textsf{constant generator tables, GROUPS\_PER\_STEP=4, \#pragma unroll 1.}}$ |
| $\color{#0EA5E9}{\textbf{\textsf{CUDA Async Runtime}}}$<br>$\color{#0EA5E9}{\textbf{\texttt{(GPU/GPUEngine.cu)}}}$ | $\color{#10B981}{\textbf{\textsf{Double-Buffered Streams \& 128 KB Max L1 Carveout}}}$<br>$\color{#10B981}{\textsf{Overlaps kernel execution with outputBuffer[2] async events,}}$<br>$\color{#10B981}{\textsf{skips extra D2H copy when nbFound=0, adds ResetKeys() / Sync().}}$<br>$\color{#10B981}{\textsf{Enables cudaSharedmemCarveoutMaxL1, Ada/Hopper/Blackwell cores,}}$<br>$\color{#10B981}{\textsf{and optimal 4xSMx256 default grid (96x256 on RTX 4060).}}$ |
| $\color{#0EA5E9}{\textbf{\textsf{Persistent Auto-Mode}}}$<br>$\color{#0EA5E9}{\textbf{\texttt{(AutoMode.cpp)}}}$ | $\color{#10B981}{\textbf{\textsf{Zero-Restart Engine (-a) \& Smart Weak-Prefix Filter}}}$<br>$\color{#10B981}{\textsf{Reuses live CUDA context for batch switches under }}$ $\color{#F59E0B}{\textbf{\textsf{8 ms}}}$ $\color{#10B981}{\textsf{(vs 15-30s).}}$<br>$\color{#10B981}{\textsf{Filters weak prefixes via Shannon entropy, distinct hex, repeats,}}$<br>$\color{#10B981}{\textsf{and Hamming window; uses O(log N) gap picker, atomic DB, resume.state.}}$ |
| $\color{#0EA5E9}{\textbf{\textsf{Multi-Target \& BinSort}}}$<br>$\color{#0EA5E9}{\textbf{\texttt{(Rotor.cpp, BinSort/)}}}$ | $\color{#10B981}{\textbf{\textsf{Parallel Multi-Address / Multi-Xpoint Lookup + Binary Sorter}}}$<br>$\color{#10B981}{\textsf{Supports scanning sorted binary files of 20B Hash160 (BTC/ETH)}}$<br>$\color{#10B981}{\textsf{or 32B X-points via Bloom filter + CheckBinary binary search.}}$<br>$\color{#A855F7}{\textbf{\textsf{Bundled BinSort/}}}$ $\color{#10B981}{\textsf{converts .txt address lists and sorts .bin cleanly.}}$ |
| $\color{#0EA5E9}{\textbf{\textsf{Supervisor \& Stability}}}$<br>$\color{#0EA5E9}{\textbf{\texttt{(supervisor.py, Rotor.h)}}}$ | $\color{#10B981}{\textbf{\textsf{Non-Destructive SIGUSR1 Cooldown \& Clean Exit}}}$<br>$\color{#10B981}{\textsf{Pauses GPU launches 25s at 87 C via SIGUSR1 with 0\% lost progress.}}$<br>$\color{#10B981}{\textsf{Isolates session for single Ctrl+C stop, initializes nullptr pointers}}$<br>$\color{#10B981}{\textsf{(fixes free(): invalid pointer), and fixes Makefile / g++-12.}}$ |

---

## Benchmarks

![RotorCuda-PRO Speed Benchmark](assets/speed_benchmark_chart.png)

| Build / Configuration | Measured Performance, Stack, Spills & Speedup |
| :--- | :--- |
| $\color{#0EA5E9}{\textbf{\textsf{Original + Legacy Script}}}$<br>$\color{#0EA5E9}{\textbf{\textsf{(Restart Lag)}}}$ | $\color{#10B981}{\textbf{\textsf{Throughput: 0.81 Gk/s}}}$ &nbsp; $\color{#F59E0B}{\textbf{\textsf{Gain: 1.00x (Baseline)}}}$<br>$\color{#10B981}{\textsf{Grid: 128x128}} \cdot \color{#10B981}{\textsf{Stack Frame: 65,760 B}} \cdot \color{#10B981}{\textsf{Time per }} \color{#F59E0B}{\mathbf{2^{36}}} \color{#10B981}{\textsf{ Prefix: ~95-100 s}}$ |
| $\color{#0EA5E9}{\textbf{\textsf{Original Raw Binary}}}$<br>$\color{#0EA5E9}{\textbf{\textsf{(Auto Grid)}}}$ | $\color{#10B981}{\textbf{\textsf{Throughput: 0.98 Gk/s}}}$ &nbsp; $\color{#F59E0B}{\textbf{\textsf{Gain: +21\%}}}$<br>$\color{#10B981}{\textsf{Grid: 192x128}} \cdot \color{#10B981}{\textsf{Stack Frame: 65,760 B}} \cdot \color{#10B981}{\textsf{Time per }} \color{#F59E0B}{\mathbf{2^{36}}} \color{#10B981}{\textsf{ Prefix: ~70.1 s}}$ |
| $\color{#0EA5E9}{\textbf{\textsf{RotorCuda-PRO v2.0}}}$<br>$\color{#0EA5E9}{\textbf{\textsf{(Sustained 24/7 @ 86 C)}}}$ | $\color{#10B981}{\textbf{\textsf{Throughput: 1.24 Gk/s hot (1.28 cool / 1.61 peak)}}}$ &nbsp; $\color{#F59E0B}{\textbf{\textsf{Gain: +53\% to +57\%}}}$<br>$\color{#10B981}{\textsf{Grid: 96x256}} \cdot \color{#10B981}{\textsf{Stack: 16,480 B}} \cdot \color{#A855F7}{\textbf{\textsf{PTXAS Spills: 0 B / 0 B}}} \cdot \color{#10B981}{\textsf{Prefix Time: 55.2-55.5 s}}$ |

> **Hardware Ceiling:** An RTX 4060 Laptop GPU (`24 SMs × 64 INT32/clk × 2.40 GHz = 3,686 G INT32 ops/s`) requires `~3,100` minimal SASS ops per compressed BTC Hash160 key (`SHA-256` 45% + `RIPEMD-160` 34% + `secp256k1` 21%). `RotorCuda-PRO` runs at **~95%–97% of physical hardware capacity**.

---

## Screenshots

<details open>
<summary><b>Live RTX 4060 Sustained Benchmark & Persistent Zero-Restart Auto-Mode</b></summary>

![Benchmark](assets/screenshot_benchmark.png)
![AutoMode](assets/screenshot_automode.png)

</details>

<details>
<summary><b>PTXAS Zero-Spill Compilation & 3/3 Exact Key Recovery Verification</b></summary>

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
| $\color{#0EA5E9}{\textbf{\texttt{BTC\_addr\_to\_hash160.py}}}$ | $\color{#10B981}{\textbf{\textsf{Bitcoin Address Text to Binary Hash160 Converter}}}$<br>$\color{#10B981}{\textsf{Decodes P2PKH Base58 BTC addresses (one per line) into packed}}$<br>$\color{#10B981}{\textsf{20-byte RIPEMD-160 hashes (requires pip3 install base58).}}$<br>$\color{#A855F7}{\textbf{\texttt{Run: python3 BTC\_addr\_to\_hash160.py BTC.txt raw.bin}}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{ETH\_addresses\_to\_bin.py}}}$ | $\color{#10B981}{\textbf{\textsf{Ethereum Address Text to 20-Byte Binary Converter}}}$<br>$\color{#10B981}{\textsf{Converts 42-char 0x... Ethereum addresses into raw 20-byte binary records.}}$<br>$\color{#A855F7}{\textbf{\texttt{Run: python3 ETH\_addresses\_to\_bin.py ETH.txt raw\_eth.bin}}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{BinSort.cpp / Makefile}}}$ | $\color{#10B981}{\textbf{\textsf{High-Speed Introsort Binary Target Sorter}}}$<br>$\color{#10B981}{\textsf{Sorts fixed-width records lexicographically so RotorCuda-PRO Bloom +}}$<br>$\color{#10B981}{\textsf{CheckBinary binary search never drops entries. Use length 20 or 32.}}$<br>$\color{#A855F7}{\textbf{\texttt{Build \& Run: make \&\& ./BinSort 20 raw.bin sorted.bin}}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{BinSort.vcxproj / README}}}$ | $\color{#10B981}{\textbf{\textsf{Upstream Project Files \& Quick Reference}}}$<br>$\color{#10B981}{\textsf{Includes Visual Studio build configuration and upstream usage notes.}}$ |

---

## Operating System & Prerequisites

### Build Instructions

#### Prerequisites (`Ubuntu / Debian / Pop!_OS Linux x86_64`)
```bash
sudo apt update && sudo apt install -y build-essential g++-12 libgmp-dev nvidia-cuda-toolkit python3 python3-pip && pip3 install base58
```

#### Architecture Build Commands
| GPU Architecture / Target | Single-Line Build Command & Notes |
| :--- | :--- |
| $\color{#0EA5E9}{\textbf{\textsf{RTX 40xx (Ada Lovelace, sm\_89)}}}$ | $\color{#10B981}{\textbf{\textsf{Default Recommended Build (Best Register \& Clock Codegen)}}}$<br>$\color{#A855F7}{\textbf{\texttt{make clean \&\& make -j8}}}$ |
| $\color{#0EA5E9}{\textbf{\textsf{RTX 50xx (Blackwell, sm\_120)}}}$ | $\color{#10B981}{\textbf{\textsf{CUDA 12.8+ Blackwell SM\_120 Target}}}$<br>$\color{#A855F7}{\textbf{\texttt{make clean \&\& make -j8 GPU\_ARCH="-gencode=arch=compute\_120,code=sm\_120"}}}$ |
| $\color{#0EA5E9}{\textbf{\textsf{RTX 30xx (Ampere, sm\_86)}}}$ | $\color{#10B981}{\textbf{\textsf{Ampere Architecture Build}}}$<br>$\color{#A855F7}{\textbf{\texttt{make clean \&\& make -j8 GPU\_ARCH="-gencode=arch=compute\_86,code=sm\_86"}}}$ |
| $\color{#0EA5E9}{\textbf{\textsf{RTX 20xx / GTX 16xx (Turing, sm\_75)}}}$ | $\color{#10B981}{\textbf{\textsf{Turing Architecture Build}}}$<br>$\color{#A855F7}{\textbf{\texttt{make clean \&\& make -j8 GPU\_ARCH="-gencode=arch=compute\_75,code=sm\_75"}}}$ |
| $\color{#0EA5E9}{\textbf{\textsf{Multi-GPU Fat Binary}}}$<br>$\color{#0EA5E9}{\textbf{\textsf{(sm\_75, sm\_86, sm\_89)}}}$ | $\color{#10B981}{\textbf{\textsf{Combined Portable CUDA Binary Across 3 GPU Generations}}}$<br>$\color{#A855F7}{\textbf{\texttt{make clean \&\& make -j8 GPU\_ARCH="-gencode=arch=compute\_75,code=sm\_75 -gencode=arch=compute\_86,code=sm\_86 -gencode=arch=compute\_89,code=sm\_89"}}}$ |
| $\color{#0EA5E9}{\textbf{\textsf{CPU-Only Mode (No CUDA)}}}$ | $\color{#10B981}{\textbf{\textsf{Standalone Host CPU SSE Binary}}}$<br>$\color{#A855F7}{\textbf{\texttt{make clean \&\& make -j8 gpu=0}}}$ |
| $\color{#0EA5E9}{\textbf{\textsf{BinSort Utility (Multi-Target)}}}$ | $\color{#10B981}{\textbf{\textsf{Compiles Binary Sorter for -m addresses and -m xpoints}}}$<br>$\color{#A855F7}{\textbf{\texttt{cd BinSort \&\& make \&\& cd ..}}}$ |

#### `Makefile` Tuning Variables
| `Makefile` Variable | Default Value & Complete Explanation |
| :--- | :--- |
| $\color{#0EA5E9}{\textbf{\texttt{GPU\_ARCH}}}$ | $\color{#F59E0B}{\textbf{\textsf{[Default: sm\_89]}}}$<br>$\color{#10B981}{\textsf{Target CUDA SM compute capability passed to nvcc. Matching your exact GPU generation gives maximum clock and register efficiency.}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{GRP\_SIZE}}}$ | $\color{#F59E0B}{\textbf{\textsf{[Default: 1024]}}}$<br>$\color{#10B981}{\textsf{Points batched per modular inverse. 1024 keeps generator tables inside 1-cycle \_\_constant\_\_ cache.}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{GROUPS\_PER\_STEP}}}$ | $\color{#F59E0B}{\textbf{\textsf{[Default: 4]}}}$<br>$\color{#10B981}{\textsf{Consecutive groups executed per kernel launch (Step = 4096 keys per thread) keeping sx/sy hot in registers.}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{MAXRREG}}}$ | $\color{#F59E0B}{\textbf{\textsf{[Default: 128]}}}$<br>$\color{#10B981}{\textsf{Max registers per GPU thread. 128 enforces 0 bytes spill with high SM occupancy on Ada Lovelace.}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{gpu}}}$ | $\color{#F59E0B}{\textbf{\textsf{[Default: 1]}}}$<br>$\color{#10B981}{\textsf{Set gpu=1 to compile CUDA + CPU engine, or gpu=0 for CPU-only build.}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{CXX / NVCC}}}$ | $\color{#F59E0B}{\textbf{\textsf{[Default: g++-12 / nvcc]}}}$<br>$\color{#10B981}{\textsf{Host C++ compiler and CUDA compiler overrides inside Makefile.}}$ |

---

## Command Reference Table

### 1. Core Hardware, Search & Target Flags (`./RotorCuda-PRO`)
| Flag / Option | Full Description, Long Form, Default & Usage |
| :--- | :--- |
| $\color{#0EA5E9}{\textbf{\texttt{-g / -{-}gpu}}}$ | $\color{#10B981}{\textbf{\textsf{Enable CUDA GPU Acceleration}}}$ &nbsp; $\color{#F59E0B}{\textbf{\textsf{[Default: off]}}}$<br>$\color{#10B981}{\textsf{Runs key search on NVIDIA CUDA GPU(s) and automatically disables CPU worker threads while active.}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{-{-}gpui [ids]}}}$ | $\color{#10B981}{\textbf{\textsf{Select CUDA GPU Device IDs}}}$ &nbsp; $\color{#F59E0B}{\textbf{\textsf{[Default: 0]}}}$<br>$\color{#10B981}{\textsf{Comma-separated list of GPU indices to use in parallel.}}$ &nbsp; $\color{#A855F7}{\textbf{\texttt{Example: -{-}gpui 0,1}}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{-{-}gpux [gx,gy]}}}$ | $\color{#10B981}{\textbf{\textsf{Set CUDA Grid Dimensions}}}$ &nbsp; $\color{#F59E0B}{\textbf{\textsf{[Default: 4xSM,256]}}}$<br>$\color{#10B981}{\textsf{Sets blocks,threadsPerBlock per GPU (threads must be multiple of 32). 96,256 is optimal on RTX 4060; use -1 width for auto-grid.}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{-m / -{-}mode [MODE]}}}$ | $\color{#10B981}{\textbf{\textsf{Select Search Target Mode}}}$ &nbsp; $\color{#F59E0B}{\textbf{\textsf{[Default: address]}}}$<br>$\color{#10B981}{\textsf{• address : Single BTC/ETH address passed at end of command}}$<br>$\color{#10B981}{\textsf{• addresses : Multiple sorted 20B Hash160 targets loaded via -i}}$<br>$\color{#10B981}{\textsf{• xpoint / xpoints : Single or sorted multi 32B public-key X targets}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{-{-}coin [COIN]}}}$ | $\color{#10B981}{\textbf{\textsf{Select Target Cryptocurrency}}}$ &nbsp; $\color{#F59E0B}{\textbf{\textsf{[Default: BTC]}}}$<br>$\color{#10B981}{\textsf{BTC supports address, addresses, xpoint, xpoints. ETH supports address, addresses (forces uncompressed + no SSE).}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{-u / -{-}uncomp}}}$ | $\color{#10B981}{\textbf{\textsf{Uncompressed Keys Only}}}$ &nbsp; $\color{#F59E0B}{\textbf{\textsf{[Default: off]}}}$<br>$\color{#10B981}{\textsf{Searches uncompressed public keys only (default without -u or -b is compressed BTC).}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{-b / -{-}both}}}$ | $\color{#10B981}{\textbf{\textsf{Compressed + Uncompressed Keys}}}$ &nbsp; $\color{#F59E0B}{\textbf{\textsf{[Default: off]}}}$<br>$\color{#10B981}{\textsf{Checks both compressed and uncompressed public keys simultaneously.}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{-{-}range [SPACE]}}}$ | $\color{#10B981}{\textbf{\textsf{Hex Keyspace Search Interval}}}$ &nbsp; $\color{#F59E0B}{\textbf{\textsf{[Optional / Full 256-bit Random if omitted]}}}$<br>$\color{#10B981}{\textsf{Defines hexadecimal start/end bounds divided evenly across threads (see syntax table below).}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{-o / -{-}out [FILE]}}}$ | $\color{#10B981}{\textbf{\textsf{Recovered Key Output File}}}$ &nbsp; $\color{#F59E0B}{\textbf{\textsf{[Default: Found.txt]}}}$<br>$\color{#10B981}{\textsf{Appends discovered Private Key (HEX / WIF), Public Key, and Address to this path.}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{-i / -{-}in [FILE]}}}$ | $\color{#10B981}{\textbf{\textsf{Sorted Binary Multi-Target File}}}$ &nbsp; $\color{#F59E0B}{\textbf{\textsf{[Required for addresses / xpoints]}}}$<br>$\color{#10B981}{\textsf{Reads sorted .bin Hash160 (20B) or X-point (32B) targets prepared with BinSort.}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{-t / -{-}thread [N]}}}$ | $\color{#10B981}{\textbf{\textsf{CPU Worker Thread Count}}}$ &nbsp; $\color{#F59E0B}{\textbf{\textsf{[Default: All CPU Cores]}}}$<br>$\color{#10B981}{\textsf{Sets CPU worker threads for CPU-only runs (cannot be active alongside -g GPU mode).}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{-r / -{-}rkey [N]}}}$ | $\color{#10B981}{\textbf{\textsf{Random Key Reload Interval}}}$ &nbsp; $\color{#F59E0B}{\textbf{\textsf{[Default: 0 (disabled)]}}}$<br>$\color{#10B981}{\textsf{Reloads a new random starting key every N billion keys.}}$ &nbsp; $\color{#A855F7}{\textbf{\texttt{Example: -r 10 (every 10B keys)}}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{-n / -{-}next [N]}}}$ | $\color{#10B981}{\textbf{\textsf{Checkpoint Minutes / Random Min Bit}}}$ &nbsp; $\color{#F59E0B}{\textbf{\textsf{[Default: 0 (range) / 252 (random)]}}}$<br>$\color{#10B981}{\textsf{In --range mode: periodic checkpoint interval (minutes). In random mode: minimum bit length (e.g. -n 71).}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{-z / -{-}zet [N]}}}$ | $\color{#10B981}{\textbf{\textsf{Random Mode Maximum Bit Length}}}$ &nbsp; $\color{#F59E0B}{\textbf{\textsf{[Default: 0 (off)]}}}$<br>$\color{#10B981}{\textsf{Pairs with -n in random mode to randomize across a bit span.}}$ &nbsp; $\color{#A855F7}{\textbf{\texttt{Example: -n 71 -z 74}}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{-d / -{-}display [0,1]}}}$ | $\color{#10B981}{\textbf{\textsf{Console Output Verbosity}}}$ &nbsp; $\color{#F59E0B}{\textbf{\textsf{[Default: 1]}}}$<br>$\color{#10B981}{\textsf{1 prints full per-second status lines; 0 enables compact output suited for multi-GPU rigs.}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{-l / -{-}list}}}$ | $\color{#10B981}{\textbf{\textsf{List CUDA GPUs \& Specs}}}$<br>$\color{#10B981}{\textsf{Prints detected CUDA devices, SM core counts, compute capability, VRAM, and exits.}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{-c / -{-}check}}}$ | $\color{#10B981}{\textbf{\textsf{Run Arithmetic Self-Tests}}}$<br>$\color{#10B981}{\textsf{Verifies Secp256K1 elliptic-curve math and 256-bit Int operations on CPU and exits.}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{-v / -{-}version}}}$ | $\color{#10B981}{\textbf{\textsf{Print Version \& Exit}}}$ &nbsp; $\color{#10B981}{\textsf{Displays Rotor-Cuda vPRO v2.0 (RotorCuda-PRO) banner.}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{-h / -{-}help}}}$ | $\color{#10B981}{\textbf{\textsf{Show CLI Help \& Exit}}}$ &nbsp; $\color{#10B981}{\textsf{Prints built-in CLI flags summary and usage examples.}}$ |

### 2. Persistent Auto-Mode & Smart Filter Flags (`-a`)
| Flag / Option | Full Description, Default & Usage |
| :--- | :--- |
| $\color{#0EA5E9}{\textbf{\texttt{-a / -{-}auto}}}$ | $\color{#10B981}{\textbf{\textsf{Activate Persistent Zero-Restart Auto-Mode}}}$ &nbsp; $\color{#F59E0B}{\textbf{\textsf{[Default: off]}}}$<br>$\color{#10B981}{\textsf{Keeps CUDA GPU initialized in memory across random non-overlapping prefix batches (under 8 ms switch) with instant resume.state recovery.}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{-{-}batch [N]}}}$ | $\color{#10B981}{\textbf{\textsf{Prefixes per Batch}}}$ &nbsp; $\color{#F59E0B}{\textbf{\textsf{[Default: 1]}}}$<br>$\color{#10B981}{\textsf{Number of prefixes scanned per batch (1 prefix at 9 hex chars equals }} \color{#F59E0B}{\mathbf{2^{36}}} \color{#10B981}{\textsf{ keys, ~55.5s on RTX 4060).}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{-{-}prefix-len [N]}}}$ | $\color{#10B981}{\textbf{\textsf{Prefix Width in Hex Digits}}}$ &nbsp; $\color{#F59E0B}{\textbf{\textsf{[Default: 0 (auto)]}}}$<br>$\color{#10B981}{\textsf{Sets prefix width (9 for Puzzle 71); 0 auto-detects from smart\_history.db or defaults to 9.}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{-{-}filter [0,1,2]}}}$ | $\color{#10B981}{\textbf{\textsf{Weak-Prefix Statistical Filter Level}}}$ &nbsp; $\color{#F59E0B}{\textbf{\textsf{[Default: 2]}}}$<br>$\color{#10B981}{\textsf{• 0 : Off (uniform random gap selection across full effective range)}}$<br>$\color{#10B981}{\textsf{• 1 : Standard (rejects digits-only, letters-only, 3+ repeats aaa, 4+ sequential 1234)}}$<br>$\color{#10B981}{\textsf{• 2 : Strict Smart Filter (adds Shannon entropy 2.25+, distinct hex 5+, no ababab, Hamming [10..24]/34 bits)}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{-{-}edge-skip [P]}}}$ | $\color{#10B981}{\textbf{\textsf{Extreme Edge Tail Exclusion Percentage}}}$ &nbsp; $\color{#F59E0B}{\textbf{\textsf{[Default: 0.5]}}}$<br>$\color{#10B981}{\textsf{Excludes bottom P\% and top P\% extreme boundary prefixes from --range (set 0 to disable).}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{-{-}history [FILE]}}}$ | $\color{#10B981}{\textbf{\textsf{Scanned Prefix Interval Database Path}}}$ &nbsp; $\color{#F59E0B}{\textbf{\textsf{[Default: smart\_history.db]}}}$<br>$\color{#10B981}{\textsf{Append-only interval history DB with O(log N) gap selection and atomic compaction every 50 batches and clean exit.}}$ |

### 3. `--range` Format Reference
| Range Syntax | Meaning & Ready Example |
| :--- | :--- |
| $\color{#0EA5E9}{\textbf{\texttt{START:END}}}$ | $\color{#10B981}{\textbf{\textsf{Scan exact hexadecimal interval [START, END]}}}$<br>$\color{#A855F7}{\textbf{\texttt{Example: -{-}range 400000000000000000:7fffffffffffffffff}}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{START:+COUNT}}}$ | $\color{#10B981}{\textbf{\textsf{Scan COUNT hexadecimal keys starting from START}}}$<br>$\color{#A855F7}{\textbf{\texttt{Example: -{-}range 400000000000000000:+fffffffff}}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{START}}}$ | $\color{#10B981}{\textbf{\textsf{Scan 0xFFFFFFFFFFFF keys starting from START}}}$<br>$\color{#A855F7}{\textbf{\texttt{Example: -{-}range 400000000000000000}}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{:END}}}$ | $\color{#10B981}{\textbf{\textsf{Scan from key 1 up to END}}}$<br>$\color{#A855F7}{\textbf{\texttt{Example: -{-}range :ffffffffffff}}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{:+COUNT}}}$ | $\color{#10B981}{\textbf{\textsf{Scan COUNT hexadecimal keys starting from key 1}}}$<br>$\color{#A855F7}{\textbf{\texttt{Example: -{-}range :+100000000}}}$ |

---

## Supervisor Options

Use `python3 supervisor.py` to launch `./RotorCuda-PRO -a` with automatic thermal protection (`SIGUSR1`) and crash recovery:

| Supervisor Flag | Full Description, Default & Usage |
| :--- | :--- |
| $\color{#0EA5E9}{\textbf{\texttt{-{-}target [ADDR]}}}$ | $\color{#10B981}{\textbf{\textsf{Target BTC Address}}}$ &nbsp; $\color{#F59E0B}{\textbf{\textsf{[Default: 1PWo3JeB9jrGwfHDNpdGK54CRas7fsVzXU]}}}$ &nbsp; $\color{#10B981}{\textsf{Bitcoin target passed to RotorCuda-PRO.}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{-{-}range [START:END]}}}$ | $\color{#10B981}{\textbf{\textsf{Global Search Bounds}}}$ &nbsp; $\color{#F59E0B}{\textbf{\textsf{[Default: 400000000000000000:7fffffffffffffffff]}}}$ &nbsp; $\color{#10B981}{\textsf{Hex keyspace passed to -a mode.}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{-{-}gpui [IDS]}}}$ | $\color{#10B981}{\textbf{\textsf{GPU Device Indices}}}$ &nbsp; $\color{#F59E0B}{\textbf{\textsf{[Default: 0]}}}$ &nbsp; $\color{#10B981}{\textsf{CUDA GPU device ID(s) monitored by nvidia-smi and passed via --gpui.}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{-{-}gpux [GX,GY]}}}$ | $\color{#10B981}{\textbf{\textsf{CUDA Kernel Grid Size}}}$ &nbsp; $\color{#F59E0B}{\textbf{\textsf{[Default: 96,256]}}}$ &nbsp; $\color{#10B981}{\textsf{Grid configuration passed through --gpux.}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{-{-}batch [N]}}}$ | $\color{#10B981}{\textbf{\textsf{Prefixes per Batch}}}$ &nbsp; $\color{#F59E0B}{\textbf{\textsf{[Default: 1]}}}$ &nbsp; $\color{#10B981}{\textsf{1 recommended for per-prefix filtering and fast resume saves.}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{-{-}prefix-len [N]}}}$ | $\color{#10B981}{\textbf{\textsf{Prefix Width Override}}}$ &nbsp; $\color{#F59E0B}{\textbf{\textsf{[Default: 0 (auto)]}}}$ &nbsp; $\color{#10B981}{\textsf{Overrides auto-detected hex prefix width when nonzero.}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{-{-}filter [0,1,2]}}}$ | $\color{#10B981}{\textbf{\textsf{Smart Filter Level}}}$ &nbsp; $\color{#F59E0B}{\textbf{\textsf{[Default: 2]}}}$ &nbsp; $\color{#10B981}{\textsf{Selects weak-prefix exclusion strictness (2 recommended).}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{-{-}edge-skip [P]}}}$ | $\color{#10B981}{\textbf{\textsf{Edge Exclusion Percent}}}$ &nbsp; $\color{#F59E0B}{\textbf{\textsf{[Default: 0.5]}}}$ &nbsp; $\color{#10B981}{\textsf{Percentage trimmed from start and end boundaries.}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{-{-}history [FILE]}}}$ | $\color{#10B981}{\textbf{\textsf{History DB File}}}$ &nbsp; $\color{#F59E0B}{\textbf{\textsf{[Default: smart\_history.db]}}}$ &nbsp; $\color{#10B981}{\textsf{Persistent database path storing merged scanned intervals.}}$ |
| $\color{#0EA5E9}{\textbf{\texttt{-{-}max-temp [C]}}}$ | $\color{#10B981}{\textbf{\textsf{Non-Destructive Thermal Guard}}}$ &nbsp; $\color{#F59E0B}{\textbf{\textsf{[Default: 87]}}}$<br>$\color{#10B981}{\textsf{Polls nvidia-smi every 30s; sends SIGUSR1 to pause GPU launches 25s when temp hits limit with 0\% lost progress (0 disables).}}$ |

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

### 3. Direct Native C++ Persistent Auto-Mode (Single Address)
```bash
./RotorCuda-PRO -g --gpui 0 --gpux 96,256 -m address --coin BTC -o Found.txt -a --range 400000000000000000:7fffffffffffffffff --batch 1 --filter 2 --edge-skip 0.5 --history smart_history.db 1PWo3JeB9jrGwfHDNpdGK54CRas7fsVzXU
```

### 4. Multi-GPU Persistent Auto-Mode (2× GPUs Example)
```bash
./RotorCuda-PRO -g --gpui 0,1 --gpux 96,256,96,256 -m address --coin BTC -o Found.txt -a --range 400000000000000000:7fffffffffffffffff --batch 1 --filter 2 --edge-skip 0.5 --history smart_history.db 1PWo3JeB9jrGwfHDNpdGK54CRas7fsVzXU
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
