# SPDX-License-Identifier: GPL-2.0-only
"""Stage public G7715V5 firmware with strict checksums.

Per-unit QCN9224 calibration is deliberately absent here.  It is read from the
router's read-only ``wlan`` JFFS2 partition by wifi/start.sh at runtime.
"""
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

# These are public board and regulatory files.  The calibration file is not a
# build input and must never be copied from a local ZWRT overlay.
FILES = {
    "ath12k/QCN9274/hw2.0/regdb.bin": (
        "3b064e269c22861ca80b2c2052df28b0d414344ba810b47b302eecbfb0310eb9",
        f"https://raw.githubusercontent.com/fxfall/ZWRT/{ZWRT_REV}/files/lib/firmware/ath12k/QCN9274/hw2.0/zte-g7715v5/regdb.bin",
        "files/lib/firmware/ath12k/QCN9274/hw2.0/zte-g7715v5/regdb.bin",
    ),
    "ath12k/QCN9274/hw2.0/board-2.bin": (
        "7a2808109f07294bea19fa3eb3212886291dd39ac78f1aebd211dc5814daeb5a",
        f"https://raw.githubusercontent.com/fxfall/ZWRT/{ZWRT_REV}/files/lib/firmware/ath12k/QCN9274/hw2.0/board-2.bin",
        "files/lib/firmware/ath12k/QCN9274/hw2.0/board-2.bin",
    ),
    "regulatory.db": (
        "7e236caecd939c8ec98be4870bf30422f28ffef2565a38aaaa2d9ddabd0c2641",
        f"https://raw.githubusercontent.com/fxfall/ZWRT/{ZWRT_REV}/files/lib/firmware/regulatory.db",
        "files/lib/firmware/regulatory.db",
    ),
    "regulatory.db.p7s": (
        "50332f0db09b8bcc719235ec4985c27377f2cc2f42abb7b5dcf951866c5a888a",
        f"https://raw.githubusercontent.com/fxfall/ZWRT/{ZWRT_REV}/files/lib/firmware/regulatory.db.p7s",
        "files/lib/firmware/regulatory.db.p7s",
    ),
}

# RouterOS supplies this Qualcomm firmware in the public wifi-qcom-be package.
# Keep the URL pinned so CI never silently picks a different payload.
FILES["ath12k/QCN9274/hw2.0/firmware-2.bin"] = (
    "5115c1c1e91278f0c50dcf2bbdacf9ba666cd5e99d225005c4d462d234deebfc",
    "https://raw.githubusercontent.com/Enceka/routeros-firmware/7.25.3/ath12k/QCN9274/hw2.0/firmware-2.bin",
    "files/lib/firmware/ath12k/QCN9274/hw2.0/firmware-2.bin",
)


def verify(path, digest):
    actual = hashlib.sha256(path.read_bytes()).hexdigest()
    if actual != digest:
        sys.exit(f"Firmware checksum mismatch for {path.name}: {actual}")


CACHE_ALIASES = {
    "ath12k/QCN9274/hw2.0/firmware-2.bin":
        "ath12k/QCN9274/hw2.0/zte-g7715v5/firmware-2.bin",
    "ath12k/QCN9274/hw2.0/regdb.bin":
        "ath12k/QCN9274/hw2.0/zte-g7715v5/regdb.bin",
}

def fetch(cache, name, digest, url, local_source, zwrt):
    path = cache / name
    alias = cache / CACHE_ALIASES[name] if name in CACHE_ALIASES else None
    if not path.is_file() and alias is not None and alias.is_file():
        shutil.copyfile(alias, path)
    if path.is_file():
        verify(path, digest)
        return path
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=path.parent) as work:
        tmp = Path(work) / path.name
        local_root = os.environ.get("ZWRT_SOURCE")
        if local_root:
            local = Path(local_root) / local_source
            if local.is_file():
                shutil.copyfile(local, tmp)
            elif zwrt:
                sys.exit(f"Missing public firmware {local_source} in ZWRT_SOURCE")
        if not tmp.exists():
            subprocess.run(["curl", "-fsSL", "--retry", "3", url, "-o", tmp], check=True)
        verify(tmp, digest)
        os.replace(tmp, path)
    return path


cache, output = map(Path, sys.argv[1:3])
if output.exists():
    shutil.rmtree(output)

# The ZTE NPU image is public in the pinned ZWRT tree.  It is separate from
# the per-unit RF calibration and remains useful for the device's datapath.
npu = fetch(cache, "zte/zx279133-npu.bin", NPU_SHA256,
            f"https://raw.githubusercontent.com/fxfall/ZWRT/{ZWRT_REV}/{NPU_SOURCE}",
            NPU_SOURCE, True)
npu_target = output / "zte/zx279133-npu.bin"
npu_target.parent.mkdir(parents=True, exist_ok=True)
shutil.copyfile(npu, npu_target)
npu_target.chmod(0o644)
verify(npu_target, NPU_SHA256)
for name, (digest, url, local_source) in FILES.items():
    source = fetch(cache, name, digest, url, local_source, True)
    target = output / name
    target.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(source, target)
    target.chmod(0o644)
    verify(target, digest)
