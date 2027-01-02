# SPDX-License-Identifier: GPL-2.0-only
"""Stage verified ZX279133 firmware for both initrds and the RouterOS disk."""
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


ZWRT_REV = "7f836f1cc6b18e57b49e59a915d069b2a87bf9d5"
NPU_SOURCE = "package/firmware/zte/flies/zx279133-npu.bin"
NPU_SHA256 = "056da8ecb66d8aa13248eb974a87b81ad97d96507fc5c526edbe2b98cc992b40"

QCN = "ath12k/QCN9274/hw2.0"
BOARD = QCN + "/zte-g7715v5"
# Board files live in the local G7715V5 overlay. Keep the unit calibration
# out of git. The firmware and regdb are from linux-firmware 66a9a75560fc.
RADIO_FILES = {
    f"{BOARD}/firmware-2.bin": "5115c1c1e91278f0c50dcf2bbdacf9ba666cd5e99d225005c4d462d234deebfc",
    f"{BOARD}/regdb.bin": "3b064e269c22861ca80b2c2052df28b0d414344ba810b47b302eecbfb0310eb9",
    f"{BOARD}/cal-pci-0000:01:00.0.bin": "271d5c0f9c0c7105dc95d0cac23efe5768246a3c6e03d96fe326beae0469beb9",
    f"{QCN}/board-2.bin": "7a2808109f07294bea19fa3eb3212886291dd39ac78f1aebd211dc5814daeb5a",
    "regulatory.db": "7e236caecd939c8ec98be4870bf30422f28ffef2565a38aaaa2d9ddabd0c2641",
    "regulatory.db.p7s": "50332f0db09b8bcc719235ec4985c27377f2cc2f42abb7b5dcf951866c5a888a",
}


def verify(path, digest):
    if hashlib.sha256(path.read_bytes()).hexdigest() != digest:
        sys.exit(f"Firmware checksum mismatch for {path.name}")


def stage(cache, out, name, digest, source):
    path = cache / name
    if not path.is_file():
        path.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=path.parent) as work:
            tmp = Path(work) / path.name
            if os.environ.get("ZWRT_SOURCE"):
                local = Path(os.environ["ZWRT_SOURCE"]) / source
                if not local.is_file():
                    sys.exit(f"Missing {source} in ZWRT_SOURCE")
                shutil.copyfile(local, tmp)
            elif source == NPU_SOURCE:
                url = f"https://raw.githubusercontent.com/fxfall/ZWRT/{ZWRT_REV}/{source}"
                subprocess.run(["curl", "-fsSL", "--retry", "3", url, "-o", tmp], check=True)
            else:
                sys.exit(f"Set ZWRT_SOURCE with the G7715V5 files overlay or populate {path}")
            verify(tmp, digest)
            os.replace(tmp, path)
    verify(path, digest)
    target = out / name
    target.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(path, target)
    target.chmod(0o644)
    verify(target, digest)
    print(f"{name} SHA-256 {digest} OK")


cache, output = map(Path, sys.argv[1:])
if output.exists():
    shutil.rmtree(output)
stage(cache, output, "zte/zx279133-npu.bin", NPU_SHA256, NPU_SOURCE)
for filename, sha256 in RADIO_FILES.items():
    stage(cache, output, filename, sha256, f"files/lib/firmware/{filename}")
