<div align="center">

# RotorCuda-PRO

### High-Performance CUDA Bitcoin Keyspace Engine (`secp256k1` + `Hash160`) with Zero-Spill PTX Arithmetic, 32-Bit `InvModP`, 7-Round RIPEMD-160 Early Exit & Persistent Auto-Mode

[![CUDA](https://img.shields.io/badge/CUDA-12.4%2B-76B900?style=for-the-badge&logo=nvidia&logoColor=white)](https://developer.nvidia.com/cuda-toolkit)
[![Arch](https://img.shields.io/badge/GPU-sm__75%20%7C%20sm__86%20%7C%20sm__89%20%7C%20sm__120-2ea44f?style=for-the-badge)](#build-instructions)
[![Speed](https://img.shields.io/badge/RTX%204060-1.24%20Gk%2Fs%2024%2F7%20%7C%201.61%20Gk%2Fs%20Peak-FFD33D?style=for-the-badge)](#benchmarks)
[![Spills](https://img.shields.io/badge/PTXAS%20Spills-0%20Bytes-3FB950?style=for-the-badge)](#screenshots)
[![License: GPL v3](https://img.shields.io/badge/License-GPLv3-blue.svg?style=for-the-badge)](LICENSE)

<br>

**[Key Enhancements](#key-enhancements)** &nbsp;•&nbsp;
**[Benchmarks](#benchmarks)** &nbsp;•&nbsp;
**[Screenshots](#screenshots)** &nbsp;•&nbsp;
**[Build Instructions](#build-instructions)** &nbsp;•&nbsp;
**[Command Reference Table](#command-reference-table)** &nbsp;•&nbsp;
**[Supervisor Options](#supervisor-options)** &nbsp;•&nbsp;
**[Detailed Command Guide](#detailed-command-guide)** &nbsp;•&nbsp;
**[Support & Contact](#support-development)**

</div>

---

## Key Enhancements

**RotorCuda-PRO** re-engineers the CUDA compute kernel, arithmetic pipeline, and search orchestrator around measurable throughput (`+53%` to `+57%` real gain vs original `rotaauto9` on RTX 4060 Laptop GPU, reaching **~95%–97% of physical INT32 silicon capacity**):

| Subsystem | All Additions & Optimizations Included in `RotorCuda-PRO` |
|---|---|
| **PTX Field Math (`GPU/GPUMath.h`)** | • Ported **`PSCKangaroo` (`RCGpuUtils.h`)** `2^256 ≡ 0x1000003D1 (mod P)` reduction and evolved it into zero-spill streaming **`mad.wide.u32` `rc_reduce_512`** (`2` temp regs vs `14`, `-11` instructions/op).<br>• Ported 32-bit **Bernstein-Yang modular inverse (`InvModP`)** into `_ModInv` (cuts stack to `16,480 B`, **`0 B` spills**).<br>• Removed `": memory"` clobbers from all PTX macros (`UADDO`/`USUBO`/`MADDO`) + branchless `ModNeg256` & 32-bit carry `ModSub256`. |
| **Hash160 Pipeline (`GPU/GPUHash.h`)** | • Optimal **7-round RIPEMD-160 early exit on `h2`** (Round 77L / 76R): rejects `99.99999998%` of keys while skipping 7 rounds + 2 rotations.<br>• Register-only 33-byte SHA-256 with `static constexpr KC[64]` compile-time folding, `__funnelshift_r/l`, and `__constant__ c_targetHash[5]`. |
| **Fused GPU Kernel (`GPU/GPUCompute.h`)** | • Rebuilt `ComputeKeysCompSEARCH_MODE_SA` without `dx[]` (**`-75%` stack**: `65,760 B → 16,480 B`).<br>• Register-resident prefix accumulator (`-512` local-mem loads/group), `__constant__` generator tables (`GRP_SIZE <= 1024`), `GROUPS_PER_STEP=4` (`Step=4096`), `#pragma unroll 1`. |
| **CUDA Runtime (`GPU/GPUEngine.cu`)** | • Double-buffered async CUDA stream (`outputBuffer[2]`, `cudaEventBlockingSync`), skips full D2H copy when `nbFound == 0`, adds `ResetKeys()` / `Sync()`.<br>• Enables **`cudaSharedmemCarveoutMaxL1`** (full `128 KB` SM SRAM → L1 cache), Ada/Hopper/Blackwell core detection, optimal `4×SM×256` default grid (`96×256`). |
| **Persistent Auto-Mode (`AutoMode.cpp`)** | • **Zero-Restart Engine (`-a`)**: reuses live CUDA context (`< 8 ms` batch switch vs `15–30s` process restarts) + multi-threaded CPU key init + `O(1)` `stepOffset`.<br>• **Smart Weak-Range Filter (`--filter 0\|1\|2`, `--edge-skip`)**: Shannon entropy (`>= 2.25`), distinct hex (`>= 5`), no consecutive/alternating/sequential runs, Hamming bit-weight window.<br>• `O(log N)` weighted gap picker, append-only `smart_history.db` with atomic compaction, and chunked `resume.state` recovery. |
| **Supervisor & Stability (`supervisor.py`, `Rotor.h`)** | • Non-destructive **`SIGUSR1`** thermal cooldown (`--max-temp 87` pauses launches `25s` with **0% lost batch progress**), isolated session (`start_new_session=True`), fixed `free(): invalid pointer` on exit, and `Makefile`/`g++-12` fixes. |

---

## Benchmarks

![RotorCuda-PRO Speed Benchmark](assets/speed_benchmark_chart.png)

| Build / Configuration | Grid | Stack Frame | `ptxas` Spills | Measured Throughput | Time per `2^36` Prefix | Gain vs Baseline |
|---|---|---:|---:|---|---:|---|
| Original + legacy script (restart lag) | `128×128` | `65,760 B` | — | `0.81 Gk/s` | `~95 – 100 s` | `1.00×` |
| Original Raw (`Auto Grid`) | `192×128` | `65,760 B` | — | `0.98 Gk/s` | `~70.1 s` | `+21%` |
| **RotorCuda-PRO (24/7 Hot @ 86°C)** | **`96×256`** | **`16,480 B`** | **`0 B / 0 B`** | **`1.24 Gk/s`** (`1.28` cool / `1.61` peak) | **`55.2 – 55.5 s`** | **`+53%` to `+57%`** |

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

## Build Instructions

### Prerequisites (Ubuntu / Debian / Pop!_OS)
```bash
sudo apt update && sudo apt install -y build-essential g++-12 libgmp-dev nvidia-cuda-toolkit python3
```

### Architecture Build Commands
```bash
# Default build — RTX 40xx (Ada Lovelace, sm_89)
make clean && make -j8

# RTX 50xx (Blackwell, sm_120)
make clean && make -j8 GPU_ARCH="-gencode=arch=compute_120,code=sm_120"

# RTX 30xx (Ampere, sm_86)
make clean && make -j8 GPU_ARCH="-gencode=arch=compute_86,code=sm_86"

# RTX 20xx / GTX 16xx (Turing, sm_75)
make clean && make -j8 GPU_ARCH="-gencode=arch=compute_75,code=sm_75"

# Multi-GPU Fat Binary (RTX 20xx + 30xx + 40xx)
make clean && make -j8 GPU_ARCH="-gencode=arch=compute_75,code=sm_75 -gencode=arch=compute_86,code=sm_86 -gencode=arch=compute_89,code=sm_89"

# CPU-only build (no CUDA)
make clean && make -j8 gpu=0
```

### `Makefile` Tuning Variables
| Variable | Default | Detailed Instruction |
|---|---|---|
| `GPU_ARCH` | `sm_89` | Target CUDA SM compute capability (`-gencode=arch=compute_XX,code=sm_XX`). Match your GPU generation for best clock/register codegen. |
| `GRP_SIZE` | `1024` | Points evaluated per modular inverse (`1024` fits generator tables inside 1-cycle `__constant__` cache). |
| `GROUPS_PER_STEP` | `4` | Consecutive groups per kernel launch (`Step = 4096` keys/thread/launch) keeping `sx`/`sy` in registers. |
| `MAXRREG` | `128` | Max registers per thread (`128` enforces `0 bytes` spill and optimal SM occupancy on Ada). |
| `gpu` | `1` | Set `gpu=1` for CUDA+CPU binary or `gpu=0` for standalone CPU build. |
| `CXX` / `NVCC` | `g++-12` / `nvcc` | Host C++ compiler and CUDA toolkit compiler overrides. |

---

## Command Reference Table

### 1. Core Hardware, Search & Target Flags (`./RotorCuda-PRO`)
| Flag | Long Form | Default | Detailed Behavior & Instructions |
|---|---|---|---|
| `-g` | `--gpu` | `off` | Enables CUDA GPU acceleration (disables CPU worker threads automatically when active). |
| — | `--gpui <ids>` | `0` | Comma-separated GPU indices to run in parallel (e.g. `--gpui 0` or `--gpui 0,1,2`). |
| — | `--gpux <gx,gy,...>` | `4×SM,256` | Sets CUDA grid (`blocks,threadsPerBlock`) per GPU; threads/block must be a multiple of 32 (`96,256` optimal on RTX 4060). Use `-1` width for auto-grid. |
| `-m` | `--mode <MODE>` | `address` | Search target type: `address` (single P2PKH/ETH), `addresses` (multi via `-i`), `xpoint` (single 32-byte pubkey X), `xpoints` (multi via `-i`). |
| — | `--coin <COIN>` | `BTC` | Cryptocurrency mode: `BTC` (`ADDRESS`/`ADDRESSES`/`XPOINT`/`XPOINTS`) or `ETH` (`ADDRESS`/`ADDRESSES`, forces uncompressed + no SSE). |
| `-u` | `--uncomp` | `off` | Searches uncompressed public keys only (default without `-u`/`-b` is compressed BTC). |
| `-b` | `--both` | `off` | Searches both compressed and uncompressed public keys simultaneously. |
| — | `--range <SPACE>` | — | Hex keyspace bounds to divide across GPU/CPU threads (see Keyspace Format table below). |
| `-o` | `--out <FILE>` | `Found.txt` | Output file path where recovered Private Key (`HEX`/`WIF`), Public Key, and Address are appended. |
| `-i` | `--in <FILE>` | — | Binary `.bin` input file containing sorted Hash160 (`20B`) or X-point (`32B`) targets for `addresses`/`xpoints` modes. |
| `-t` | `--thread <N>` | CPU cores | Number of CPU worker threads (CPU-only mode; cannot be combined with `-g` simultaneously). |
| `-r` | `--rkey <N>` | `0` (off) | Random mode key-reload interval in billions (`-r 10` reloads a new random start point every 10B keys). |
| `-n` | `--next <N>` | `0` / `252` | In range mode: saves checkpoint interval every `N` minutes. In random mode: minimum bit-length (`-n 71`). |
| `-z` | `--zet <N>` | `0` | In random mode: maximum bit-length paired with `-n` (e.g. `-n 71 -z 74` randomizes across 71–74 bit range). |
| `-d` | `--display <0\|1>` | `1` | `1` prints full per-second status; `0` enables compact output for large multi-GPU rigs. |
| `-l` | `--list` | — | Lists all CUDA-capable GPUs, SM counts, compute capability, and VRAM size, then exits. |
| `-c` | `--check` | — | Runs built-in `Secp256K1` & `Int` 256-bit arithmetic self-checks on CPU and exits. |
| `-v` | `--version` | — | Prints the build version banner and exits. |
| `-h` | `--help` | — | Prints built-in CLI help reference and exits. |

### 2. Persistent Auto-Mode & Smart Filter Flags (`-a`)
| Flag | Default | Detailed Behavior & Instructions |
|---|---|---|
| `-a`, `--auto` | `off` | Activates native **Persistent Zero-Restart Auto-Mode**: keeps GPU context initialized in RAM and switches prefixes in `< 8 ms` with instant `resume.state` recovery. |
| `--batch <N>` | `1` | Number of prefixes grouped per batch (`1` prefix @ 9-hex = `2^36` keys = `~55.5s` on RTX 4060, ensuring every prefix passes the smart filter). |
| `--prefix-len <N>` | `0` (auto) | Hex prefix width (`9` for Puzzle 71); `0` auto-detects from `smart_history.db` or defaults to `9`. |
| `--filter <0\|1\|2>` | `2` | Weak-prefix exclusion:<br>• `0`: disabled (uniform random gaps)<br>• `1`: rejects digits-only, letters-only, 3+ identical repeats (`aaa`), 4+ sequential runs (`1234`)<br>• `2`: **strict smart filter** — adds Shannon entropy (`>= 2.25`), distinct hex (`>= 5`), 2-char alternating repeat rejection (`ababab`), and Hamming weight window (`[10..24]` of 34 varying bits). |
| `--edge-skip <P>` | `0.5` | Skips the extreme `P%` tail from both start and end of `--range` (`0.5` excludes bottom/top 0.5% tails; `0` disables). |
| `--history <FILE>` | `smart_history.db` | Scanned prefix-interval DB file (append-only writes, atomic compaction every 50 batches & on clean exit, `O(log N)` gap selection). |

### 3. `--range` Format Reference
| Syntax | Meaning | Example |
|---|---|---|
| `START:END` | Scan exact hex interval `[START, END]` | `--range 400000000000000000:7fffffffffffffffff` |
| `START:+COUNT` | Scan `COUNT` hex keys starting from `START` | `--range 400000000000000000:+fffffffff` |
| `START` | Scan `0xFFFFFFFFFFFF` keys starting from `START` | `--range 400000000000000000` |
| `:END` | Scan from key `1` up to `END` | `--range :ffffffffffff` |
| `:+COUNT` | Scan `COUNT` keys starting from key `1` | `--range :+100000000` |

---

## Supervisor Options

Use `python3 supervisor.py` to launch `./RotorCuda-PRO -a` with automatic GPU thermal protection and crash recovery:

| Flag | Default | Detailed Instruction |
|---|---|---|
| `--target <ADDR>` | Puzzle 71 (`1PWo3...`) | Target Bitcoin address passed to `RotorCuda-PRO`. |
| `--range <START:END>` | `4000...00:7fff...ff` | Global hex search space bounds. |
| `--gpui <IDS>` | `0` | CUDA GPU index/indices (`0` or `0,1`). |
| `--gpux <GX,GY>` | `96,256` | CUDA grid configuration passed to `./RotorCuda-PRO`. |
| `--batch <N>` | `1` | Prefixes per batch (`1` recommended for maximum filter granularity). |
| `--prefix-len <N>` | `0` | Override auto-detected hex prefix length (`0` = auto). |
| `--filter <0\|1\|2>` | `2` | Weak-prefix filter strictness level. |
| `--edge-skip <P>` | `0.5` | Edge skip percentage per tail. |
| `--history <FILE>` | `smart_history.db` | Scanned intervals database file. |
| `--max-temp <C>` | `87` | Polls `nvidia-smi` every 30s; if `temp >= MAX_GPU_TEMP`, sends **`SIGUSR1`** pausing GPU launches for `25s` to cool down **without killing the process or losing mid-batch progress** (`0` = off). |

---

## Detailed Command Guide

### 1. Inspect Hardware & Run Math Self-Check
```bash
# Verify CUDA GPU detection and core count
./RotorCuda-PRO -l

# Run CPU secp256k1 & 256-bit integer self-test
./RotorCuda-PRO -c
```

### 2. Recommended 24/7 Persistent Hunt with Thermal Guard (Puzzle 71)
```bash
# Uses optimal defaults: 96x256 grid, --batch 1, --filter 2, --edge-skip 0.5, --max-temp 87°C
python3 supervisor.py
```
Custom override example (e.g., lower thermal threshold to `82°C` or switch target/range):
```bash
python3 supervisor.py \
  --target 1PWo3JeB9jrGwfHDNpdGK54CRas7fsVzXU \
  --range 400000000000000000:7fffffffffffffffff \
  --gpui 0 --gpux 96,256 \
  --batch 1 --filter 2 --edge-skip 0.5 \
  --history smart_history.db --max-temp 82
```
> **Clean Stop & Instant Resume:** Press `Ctrl+C` **once** — `supervisor.py` isolates the process session so `RotorCuda-PRO` completes the active kernel step (~0.1s), saves `resume.state` + compacts `smart_history.db`, and exits cleanly. Re-running resumes the exact unfinished chunk immediately.

### 3. Direct Native C++ Auto-Mode (Without Python Supervisor)
```bash
./RotorCuda-PRO -g --gpui 0 --gpux 96,256 -m address --coin BTC -o Found.txt \
  -a --range 400000000000000000:7fffffffffffffffff \
  --batch 1 --filter 2 --edge-skip 0.5 --history smart_history.db \
  1PWo3JeB9jrGwfHDNpdGK54CRas7fsVzXU
```

### 4. Multi-GPU Persistent Hunt
```bash
# Example for 2× GPUs (GPU 0 & GPU 1) with compact multi-GPU status (-d 0 optional)
./RotorCuda-PRO -g --gpui 0,1 --gpux 96,256,96,256 -m address --coin BTC -o Found.txt \
  -a --range 400000000000000000:7fffffffffffffffff \
  --batch 1 --filter 2 --edge-skip 0.5 1PWo3JeB9jrGwfHDNpdGK54CRas7fsVzXU
```

### 5. Single-Range Benchmark (`2^36` = 68.7B Keys) & Known-Key Verification (3/3 Tested)
```bash
# Single-prefix raw GPU throughput test
./RotorCuda-PRO -g --gpui 0 --gpux 96,256 -m address --coin BTC -o /tmp/bench.txt \
  --range 400000000000000000:400000000fffffffff 1PWo3JeB9jrGwfHDNpdGK54CRas7fsVzXU

# Self-verification test vectors (all 3 verified passing exact HEX/WIF recovery)
./RotorCuda-PRO -g --gpui 0 --gpux 96,256 -m address --coin BTC -o /tmp/t1.txt --range 400000000000000000:4000000000ffffffff 12HRoFBkdwkfp1L9oMJvjAoqBwkEUYEk24
./RotorCuda-PRO -g --gpui 0 --gpux 96,256 -m address --coin BTC -o /tmp/t2.txt --range 400000000000000000:4000000000ffffffff 1PhrWErfuHyu3g8xAjGCyCwaN4BRY5EGUe
./RotorCuda-PRO -g --gpui 0 --gpux 96,256 -m address --coin BTC -o /tmp/t3.txt --range 400000000000000000:4000000000ffffffff 17kwTfpQE6xbSidXCYX2iCFQcj1uCjqmWH
```

### 6. Multi-Target & Ethereum Examples
```bash
# Multiple Bitcoin Hash160 targets from binary .bin file
./RotorCuda-PRO -g --gpui 0 -m addresses --coin BTC -i targets_hash160.bin -o Found.txt --range 400000000000000000:7fffffffffffffffff

# Single Ethereum address search (automatically switches to uncompressed + Keccak160)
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
