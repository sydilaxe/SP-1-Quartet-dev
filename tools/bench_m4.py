#!/usr/bin/env python3
"""Cortex-M4 cycle estimate for Quartet's engine, waveform by waveform.

Builds tools/bench_m4.c with the Zephyr SDK's arm-zephyr-eabi-gcc as the firmware builds the engine and runs
tools/m4cycles.py on it. Prints each waveform's estimate and the worst; with -v, where the worst one's time goes.
"""
import os, re, subprocess, sys, tempfile

here = os.path.dirname(os.path.abspath(__file__))
root = os.path.dirname(here)
gcc = os.environ.get("GCC") or os.path.join(os.environ.get("ZEPHYR_SDK_INSTALL_DIR", ""),
                                            "arm-zephyr-eabi/bin/arm-zephyr-eabi-gcc")
verbose = "-v" in sys.argv
deep = 0 if "--plain" in sys.argv else 1       # page 4 and the rest of the deep timbres: all on, or all off
kind = next((a.split("=")[1] for a in sys.argv if a.startswith("--filter=")), "0")   # the filter's kind
waveforms = [int(a) for a in sys.argv[1:] if a.isdigit()] or list(range(4))
tmp = tempfile.mkdtemp()
src = [os.path.join(here, "bench_m4.c")] + [os.path.join(root, "engine", "west.c")]
env = dict(os.environ, GCC=gcc, WARM="60", BLOCKS="6", FRAMES="256")
worst = (0, None, "")
for p in waveforms:
    elf = os.path.join(tmp, f"b{p}.elf")
    subprocess.check_call([gcc, "-mcpu=cortex-m4", "-mthumb", "-mfloat-abi=hard", "-mfpu=fpv4-sp-d16", "-O2",
                           "-fno-math-errno", "-ffp-contract=off", "-ffreestanding", "-nostdlib", f"-DBENCH_WAVE={p}", f"-DBENCH_DEEP={deep}", f"-DBENCH_FILTER={kind}",
                           "-Wl,-e,bench_block", "-Wl,-Ttext=0x10000", "-Wl,-Tdata=0x20000000",
                           "-I", os.path.join(root, "engine")] + src + ["-lm", "-lc", "-lgcc", "-o", elf])
    out = subprocess.check_output([sys.executable, os.path.join(here, "m4cycles.py"), elf, "-v"], env=env).decode()
    pct = int(re.search(r"\((\d+)% of the 64 MHz M4\)", out).group(1))
    print(f"waveform {p:2d}: {pct}%")
    if pct > worst[0]:
        worst = (pct, p, out)
if worst[0] < 50:
    sys.exit(f"only {worst[0]}%: the voices are not sounding, so this measures nothing")
print(f"worst case: waveform {worst[1]}: {worst[0]}% of one core")
if verbose:
    print(worst[2])
