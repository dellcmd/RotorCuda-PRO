#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
RotorCuda-PRO Cross-Platform Smart Supervisor (Windows & Linux)
---------------------------------------------------------------
- Runs RotorCuda-PRO / RotorCuda-PRO.exe in native Persistent Zero-Restart Auto-Mode (-a).
- Supports single-address (-m address) AND multi-address sorted .bin (-m addresses -i FILE).
- Enables Smart Weak-Prefix Filter (--filter 2) + Edge Skip (--edge-skip 0.5) + Hamming balance.
- Non-destructive thermal guard: pauses GPU temporarily at MAX_GPU_TEMP without losing progress
  (SIGUSR1 on Linux; Win32 Named Event Local\\RotorCudaPRO_Cooldown_<PID> on Windows).
- Clean single-Ctrl+C shutdown on both Linux and Windows (7 / 8 / 10 / 11).
"""

import argparse
import ctypes
import os
import shutil
import signal
import subprocess
import sys
import time

IS_WINDOWS = (os.name == "nt")

# ================= Default Configuration =================
ROTOR_EXEC     = "RotorCuda-PRO.exe" if IS_WINDOWS else "./RotorCuda-PRO"
TARGET_ADDRESS = "1PWo3JeB9jrGwfHDNpdGK54CRas7fsVzXU"
GLOBAL_RANGE   = "400000000000000000:7fffffffffffffffff"  # Bitcoin Puzzle 71

GPU_IDS        = "0"
GPU_GRID       = ""             # Empty = Auto-Grid (4*SM,256 per GPU: 96,256 on RTX 4060; 680,256 on RTX 5090; works with --gpui 0,1)
BATCH_SIZE     = 1              # 1 prefix (9-hex = 2^36 keys, ~55.5s on RTX 4060)
PREFIX_LENGTH  = 0              # 0 = auto-detect from smart_history.db (default 9)
FILTER_LEVEL   = 2              # 0=off | 1=standard | 2=strict smart filter
EDGE_SKIP_PCT  = 0.5            # Skip extreme 0.5% start/end tails
HISTORY_FILE   = "smart_history.db"
OUTPUT_FILE    = "Found.txt"

MAX_GPU_TEMP   = 87             # Non-destructive thermal cooldown threshold in °C (0=off)
COOLDOWN_SEC   = 25             # Cooldown pause duration in seconds
FOUND_FILES    = ["FOUND.TXT", "found.txt", "Found.txt"]


def find_executable(default_name):
    if os.path.exists(default_name):
        return default_name
    script_dir = os.path.dirname(os.path.abspath(__file__))
    candidate = os.path.join(script_dir, os.path.basename(default_name))
    if os.path.exists(candidate):
        return candidate
    found = shutil.which(os.path.basename(default_name))
    return found or default_name


def find_nvidia_smi():
    smi = shutil.which("nvidia-smi")
    if smi:
        return smi
    if IS_WINDOWS:
        for path in [
            r"C:\Windows\System32\nvidia-smi.exe",
            r"C:\Program Files\NVIDIA Corporation\NVSMI\nvidia-smi.exe",
        ]:
            if os.path.exists(path):
                return path
    return None


def check_found_file(output_file=OUTPUT_FILE):
    for fname in FOUND_FILES + [output_file]:
        if os.path.exists(fname) and os.path.getsize(fname) > 0:
            return True, fname
    return False, None


def get_gpu_temp(gpu_id="0", smi_path=None):
    if not smi_path:
        return None
    try:
        kwargs = {"stderr": subprocess.DEVNULL, "timeout": 3, "text": True}
        if IS_WINDOWS:
            kwargs["creationflags"] = getattr(subprocess, "CREATE_NO_WINDOW", 0)
        out = subprocess.check_output(
            [smi_path, "-i", str(gpu_id),
             "--query-gpu=temperature.gpu", "--format=csv,noheader,nounits"],
            **kwargs
        ).strip()
        temps = [int(line.strip()) for line in out.splitlines() if line.strip().isdigit()]
        return max(temps) if temps else None
    except Exception:
        return None


def trigger_thermal_pause(proc):
    if IS_WINDOWS:
        EVENT_MODIFY_STATE = 0x0002
        evt_name = f"Local\\RotorCudaPRO_Cooldown_{proc.pid}"
        k32 = ctypes.windll.kernel32
        h_evt = k32.OpenEventW(EVENT_MODIFY_STATE, False, evt_name)
        if h_evt:
            k32.SetEvent(h_evt)
            k32.CloseHandle(h_evt)
            return True
        return False
    else:
        proc.send_signal(signal.SIGUSR1)
        return True


def stop_child_gracefully(proc):
    if proc.poll() is not None:
        return
    try:
        if IS_WINDOWS:
            proc.send_signal(signal.CTRL_BREAK_EVENT)
        else:
            proc.send_signal(signal.SIGINT)
        proc.wait(timeout=15)
    except Exception:
        try:
            proc.terminate()
            proc.wait(timeout=5)
        except Exception:
            proc.kill()


def main():
    parser = argparse.ArgumentParser(description="RotorCuda-PRO Persistent Smart Supervisor (Windows & Linux)")
    parser.add_argument("--target", default=TARGET_ADDRESS, help="Target BTC address (ignored if --in is used)")
    parser.add_argument("--in", dest="input_file", default="", help="Sorted .bin file for multi-address mode (-m addresses)")
    parser.add_argument("--mode", default="", help="Search mode override (address/addresses/xpoint/xpoints)")
    parser.add_argument("--coin", default="BTC", choices=["BTC", "ETH"], help="Coin type (BTC or ETH)")
    parser.add_argument("--range", default=GLOBAL_RANGE, help="Global hex range START:END")
    parser.add_argument("--gpui", default=GPU_IDS, help="GPU id(s), e.g. 0 or 0,1")
    parser.add_argument("--gpux", default=GPU_GRID, help="Optional GPU grid override (empty = auto 4*SM,256 per GPU)")
    parser.add_argument("--batch", type=int, default=BATCH_SIZE, help="Prefixes per batch")
    parser.add_argument("--prefix-len", type=int, default=PREFIX_LENGTH, help="Prefix hex length (0=auto)")
    parser.add_argument("--filter", type=int, default=FILTER_LEVEL, choices=[0, 1, 2], help="Filter level")
    parser.add_argument("--edge-skip", type=float, default=EDGE_SKIP_PCT, help="Edge skip %% per side")
    parser.add_argument("--history", default=HISTORY_FILE, help="History DB file")
    parser.add_argument("--out", default=OUTPUT_FILE, help="Output file for found keys")
    parser.add_argument("--prefix", type=int, default=0, help="Log addresses matching first N target chars to Prefix.txt without stopping (0=off, 4..33)")
    parser.add_argument("--prefix-out", default="Prefix.txt", help="Independent output file for --prefix matches (default: Prefix.txt)")
    parser.add_argument("--random", action="store_true", help="Enable continuous CSPRNG random jumps in -a mode")
    parser.add_argument("--rkey", "-r", type=int, default=0, help="Billion keys per random jump in --random mode (default: 10)")
    parser.add_argument("--max-temp", type=int, default=MAX_GPU_TEMP, help="Max GPU temp °C (0=off)")
    args = parser.parse_args()

    exe_path = find_executable(ROTOR_EXEC)
    if not os.path.exists(exe_path):
        hint = "Run windows\\build_windows.bat or download release" if IS_WINDOWS else "Run 'make -j8'"
        print(f"[!] Binary '{exe_path}' not found. {hint}.")
        sys.exit(1)

    found, fname = check_found_file(args.out)
    if found:
        print(f"[!!!] Found file already exists ({fname}). Stopping.")
        sys.exit(0)

    mode = args.mode.strip() if args.mode else ("addresses" if args.input_file else "address")

    cmd = [
        exe_path,
        "-g",
        "--gpui", args.gpui,
    ]
    if args.gpux and args.gpux.strip():
        cmd += ["--gpux", args.gpux.strip()]
    cmd += [
        "-m", mode,
        "--coin", args.coin,
        "-o", args.out,
        "-a",
        "--range", args.range,
        "--batch", str(args.batch),
        "--filter", str(args.filter),
        "--edge-skip", str(args.edge_skip),
        "--history", args.history,
    ]
    if args.prefix_len > 0:
        cmd += ["--prefix-len", str(args.prefix_len)]
    if args.prefix > 0:
        cmd += ["--prefix", str(args.prefix), "--prefix-out", args.prefix_out]
    if args.random:
        cmd.append("--random")
    if args.rkey > 0:
        cmd += ["-r", str(args.rkey)]
    if args.input_file:
        cmd += ["-i", args.input_file]
    else:
        cmd.append(args.target)

    smi_path = find_nvidia_smi()

    print("==============================================================================")
    print(f"  RotorCuda-PRO Supervisor ({'Windows' if IS_WINDOWS else 'Linux'} Persistent Zero-Restart Mode)")
    print("  Command:", " ".join(cmd))
    print("==============================================================================")

    stop_requested = False

    def handle_sig(signum, frame):
        nonlocal stop_requested
        stop_requested = True

    signal.signal(signal.SIGINT, handle_sig)
    if hasattr(signal, "SIGTERM"):
        signal.signal(signal.SIGTERM, handle_sig)

    restarts = 0
    while not stop_requested:
        popen_kwargs = {}
        if IS_WINDOWS:
            popen_kwargs["creationflags"] = subprocess.CREATE_NEW_PROCESS_GROUP
        else:
            popen_kwargs["start_new_session"] = True

        proc = subprocess.Popen(cmd, **popen_kwargs)
        last_temp_check = time.time()

        try:
            while proc.poll() is None:
                if stop_requested:
                    stop_child_gracefully(proc)
                    break

                if args.max_temp > 0 and smi_path and (time.time() - last_temp_check) >= 30:
                    last_temp_check = time.time()
                    temp = get_gpu_temp(args.gpui, smi_path)
                    if temp is not None and temp >= args.max_temp:
                        if not trigger_thermal_pause(proc):
                            print(f"\n[!] GPU temp {temp}°C >= {args.max_temp}°C — cooldown trigger failed.")
                        last_temp_check = time.time() + COOLDOWN_SEC

                time.sleep(0.5)
        except KeyboardInterrupt:
            stop_requested = True
            stop_child_gracefully(proc)
            break

        found, fname = check_found_file(args.out)
        if found:
            print("\a")
            print("##################################################")
            print(f"###   KEY FOUND! Check {fname} immediately!   ###")
            print("##################################################")
            sys.exit(0)

        if stop_requested:
            print("[*] Stopped cleanly by user.")
            sys.exit(0)

        rc = proc.returncode
        if rc == 0:
            print("[*] RotorCuda-PRO exited cleanly.")
            sys.exit(0)
        else:
            restarts += 1
            print(f"\n[!] Exited with code {rc} (restart #{restarts}). Waiting 5s before safe resume...")
            if restarts >= 10:
                print("[!] Too many consecutive errors. Aborting.")
                sys.exit(rc)
            time.sleep(5)


if __name__ == "__main__":
    main()
