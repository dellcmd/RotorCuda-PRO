#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
RotorCuda-PRO Smart Supervisor (supervisor.py)
----------------------------------------------
- Runs ./RotorCuda-PRO in native Persistent Zero-Restart Auto-Mode (-a) with <8 ms batch switches.
- Enables Smart Weak-Prefix Filter (--filter 2) + Edge Skip (--edge-skip 0.5) + Hamming bit-balance.
- Non-destructive SIGUSR1 thermal guard: pauses GPU temporarily at MAX_GPU_TEMP without losing progress.
- Clean single-Ctrl+C shutdown via isolated process session (start_new_session=True).
"""

import argparse
import os
import signal
import subprocess
import sys
import time

# ================= Default Configuration =================
ROTOR_EXEC     = "./RotorCuda-PRO"
TARGET_ADDRESS = "1PWo3JeB9jrGwfHDNpdGK54CRas7fsVzXU"
GLOBAL_RANGE   = "400000000000000000:7fffffffffffffffff"  # Bitcoin Puzzle 71

GPU_IDS        = "0"
GPU_GRID       = "96,256"       # Optimal zero-spill grid on RTX 4060 (~1.24–1.28 Gk/s)
BATCH_SIZE     = 1              # 1 prefix (9-hex = 2^36 keys, ~55.5s on RTX 4060)
PREFIX_LENGTH  = 0              # 0 = auto-detect from smart_history.db (default 9)
FILTER_LEVEL   = 2              # 0=off | 1=standard | 2=strict smart filter
EDGE_SKIP_PCT  = 0.5            # Skip extreme 0.5% start/end tails
HISTORY_FILE   = "smart_history.db"
OUTPUT_FILE    = "Found.txt"

MAX_GPU_TEMP   = 87             # Non-destructive SIGUSR1 thermal cooldown threshold in °C (0=off)
COOLDOWN_SEC   = 25             # Cooldown pause duration in seconds
FOUND_FILES    = ["FOUND.TXT", "found.txt", "Found.txt"]


def check_found_file():
    for fname in FOUND_FILES + [OUTPUT_FILE]:
        if os.path.exists(fname) and os.path.getsize(fname) > 0:
            return True, fname
    return False, None


def get_gpu_temp(gpu_id="0"):
    try:
        out = subprocess.check_output(
            ["nvidia-smi", "-i", str(gpu_id).split(",")[0],
             "--query-gpu=temperature.gpu", "--format=csv,noheader,nounits"],
            stderr=subprocess.DEVNULL, timeout=3, text=True
        ).strip()
        return int(out)
    except Exception:
        return None


def main():
    parser = argparse.ArgumentParser(description="RotorCuda-PRO Persistent Smart Supervisor")
    parser.add_argument("--target", default=TARGET_ADDRESS, help="Target BTC address")
    parser.add_argument("--range", default=GLOBAL_RANGE, help="Global hex range START:END")
    parser.add_argument("--gpui", default=GPU_IDS, help="GPU id(s), e.g. 0 or 0,1")
    parser.add_argument("--gpux", default=GPU_GRID, help="GPU grid, e.g. 96,256")
    parser.add_argument("--batch", type=int, default=BATCH_SIZE, help="Prefixes per batch")
    parser.add_argument("--prefix-len", type=int, default=PREFIX_LENGTH, help="Prefix hex length (0=auto)")
    parser.add_argument("--filter", type=int, default=FILTER_LEVEL, choices=[0, 1, 2], help="Filter level")
    parser.add_argument("--edge-skip", type=float, default=EDGE_SKIP_PCT, help="Edge skip %% per side")
    parser.add_argument("--history", default=HISTORY_FILE, help="History DB file")
    parser.add_argument("--max-temp", type=int, default=MAX_GPU_TEMP, help="Max GPU temp °C (0=off)")
    args = parser.parse_args()

    if not os.path.exists(ROTOR_EXEC):
        print(f"[!] Binary '{ROTOR_EXEC}' not found. Run 'make -j8' first.")
        sys.exit(1)

    found, fname = check_found_file()
    if found:
        print(f"[!!!] Found file already exists ({fname}). Stopping.")
        sys.exit(0)

    cmd = [
        ROTOR_EXEC,
        "-g",
        "--gpui", args.gpui,
        "--gpux", args.gpux,
        "-m", "address",
        "--coin", "BTC",
        "-o", OUTPUT_FILE,
        "-a",
        "--range", args.range,
        "--batch", str(args.batch),
        "--filter", str(args.filter),
        "--edge-skip", str(args.edge_skip),
        "--history", args.history,
    ]
    if args.prefix_len > 0:
        cmd += ["--prefix-len", str(args.prefix_len)]
    cmd.append(args.target)

    print("==============================================================================")
    print("  RotorCuda-PRO Supervisor (Persistent Zero-Restart Mode)")
    print("  Command:", " ".join(cmd))
    print("==============================================================================")

    stop_requested = False

    def handle_sig(signum, frame):
        nonlocal stop_requested
        stop_requested = True

    signal.signal(signal.SIGINT, handle_sig)
    signal.signal(signal.SIGTERM, handle_sig)

    restarts = 0
    while not stop_requested:
        proc = subprocess.Popen(cmd, start_new_session=True)
        last_temp_check = time.time()

        try:
            while proc.poll() is None:
                if stop_requested:
                    proc.send_signal(signal.SIGINT)
                    try:
                        proc.wait(timeout=15)
                    except subprocess.TimeoutExpired:
                        proc.terminate()
                    break

                if args.max_temp > 0 and (time.time() - last_temp_check) >= 30:
                    last_temp_check = time.time()
                    temp = get_gpu_temp(args.gpui)
                    if temp is not None and temp >= args.max_temp:
                        print(f"\n[!] GPU temp {temp}°C >= {args.max_temp}°C — sending non-destructive cooldown pause (0% progress lost)...")
                        proc.send_signal(signal.SIGUSR1)
                        last_temp_check = time.time() + COOLDOWN_SEC

                time.sleep(0.5)
        except KeyboardInterrupt:
            stop_requested = True
            if proc.poll() is None:
                proc.send_signal(signal.SIGINT)
                try:
                    proc.wait(timeout=15)
                except subprocess.TimeoutExpired:
                    proc.terminate()
            break

        found, fname = check_found_file()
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

