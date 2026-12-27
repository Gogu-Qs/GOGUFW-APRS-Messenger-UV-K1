#!/usr/bin/env python3
"""Host tests for the portable APRS core using the existing APRS RF model."""
from pathlib import Path
from tempfile import TemporaryDirectory
import os
import random
import struct
import subprocess
import sys

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / "App/apps/aprsrx/test"))
sys.dont_write_bytecode = True
from ax25 import build
from model_rx import sine_wave, channel

frames = [
    build("TA1ABC-7", info=":TA2XYZ-3 :Merhaba{A12"),
    build("TA1ABC-7", info=":TA2XYZ-2 :Not ours{A13"),
    build("TA0GAT-1", info="}TA3DEF-4>APRS,TCPIP,TA0GAT-1*::TA2XYZ-3 :Via iGate{B12"),
    build("TA4DIR-1", info="!3746.50N/03031.00E[Position"),
    build("TA4DIR-1", info=">Ready"),
]
bad = bytearray(build("TA4ERR-1", info=":TA2XYZ-3 :Bad FCS{404"))
bad[-1] ^= 1
frames.append(bytes(bad))
random.seed(4829)

# Exercise the complete RF watch with 1..6 character AX.25 destinations,
# routed frames, and all supported DTIs. No station-specific RX exceptions.
watched = [
    ("TA1ABC-7", "APRS", "!3746.50N/03031.00E[Position"),
    ("TA2WX", "APW13", "_12191200c315s007g011t065h62b10172"),
    ("F4HWN", "AP", ">" + "Long status " * 20),
    ("TA3DEF", "T", "T#001,010,015,020,025,030,00000000"),
    ("TA4OBJ", "GPS", ";OBJECT   *191200z3746.50N/03031.00E[Object"),
    ("TA1ABC", "APRS-1", ")Item!3746.50N/03031.00E[Item"),
    ("TA1ABC", "APRS", "?APRS?"),
    ("TA1ABC", "APRS", "<IGATE,MSG_CNT=2"),
    ("TA1ABC", "SWTVUP", "'abcdefg/"),
    ("TA1ABC", "GPS", "$GPRMC,120000,A,3746.50,N,03031.00,E"),
    ("TA0GAT", "APRS", "}TA3DEF-4>APRS,TCPIP*::TA4CCG-3 :Via iGate{7"),
    ("TA2RX", "APRS", "unclassified payload"),
    ("TA2RX", "APRS", ":TA4CCG-3 :ack42"),
]

with TemporaryDirectory() as temp:
    temp = Path(temp)
    flags = [os.environ.get("CC", "cc"), "-std=c11", "-Wall", "-Wextra", "-Werror",
             "-g", "-fsanitize=address,undefined", "-fno-omit-frame-pointer",
             *(["-no-pie"] if sys.platform.startswith("linux") else []),
             "-I", str(root / "App")]
    core = root / "App/app/aprs"
    for source, additions in [("test_core", ["aprs_log.c", "aprs_watch.c"]), ("test_samples", ["aprs_rx.c", "aprs_watch.c"]), ("test_store", ["aprs_store.c", "aprs_log.c"])]:
        executable = temp / source
        subprocess.run([*flags, "-DAPRS_STORE_HOST_TEST", *(["-DENABLE_FEAT_F4HWN_FW_ASSETS"] if source == "test_samples" else []), str(Path(__file__).parent / (source + ".c")),
                        str(core / "aprs_core.c"), *[str(core / x) for x in additions],
                        str(root / "App/driver/crc.c"),
                        "-o", str(executable)], check=True)
        if source != "test_samples":
            subprocess.run([str(executable)], check=True)
        else:
            for mode in ("raw", "std"):
                samples = [v for frame in frames for v in channel(sine_wave(frame), mode=mode)]
                audio = struct.pack(f"<{len(samples)}H", *samples)
                print(f"Bell 202 synthesized audio mode={mode}", flush=True)
                subprocess.run([str(executable)], input=audio, check=True)
                # K10 Pro sends 45 flags, a space-padded APZK5 and three tail flags.
                def check_watch(msg, dst, flags, *args):
                    # Carrier rises at 100 ms, followed by the model's 100 ms key-up.
                    samples = channel(sine_wave(msg, lead_flags=flags), mode=mode, gap_ms=100)
                    subprocess.run([str(executable), dst, *args], check=True,
                                   input=struct.pack("<H",len(msg))+msg+struct.pack(f"<{len(samples)}H", *samples))
                for dst in ("APZK10", "APZK5", "APRS"):
                    msg = build("TA4CCG-6", dst=dst, info=":TA4CCG-3 :K10 to K1{42")
                    check_watch(msg, dst, 45, "sms")
                for src, dst, info in watched:
                    check_watch(build(src, dst, ["WIDE1-1*", "WIDE2-1"], info), dst, 40)
