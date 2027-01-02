"""Stage the RouterOS Qualcomm Wi-Fi 7 helper for G7715V5."""
import hashlib
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile

from check_ko_abi import extract_squashfs_from_npk

HELPER = "nova/bin/localphy-qcom-be"
NPK_SHA256 = "c45bd9a37b77b8cb37f03bd049d691f10a0a98b4226160e4ee6382bcde1c0732"

def unpack(npk, dest):
    if hashlib.sha256(npk.read_bytes()).hexdigest() != NPK_SHA256:
        sys.exit("Unexpected wifi-qcom-be package checksum")
    image = dest.with_suffix(".sqfs")
    extract_squashfs_from_npk(str(npk), str(image))
    subprocess.run(["unsquashfs", "-no-progress", "-d", dest, image,
                    HELPER, "lib/bdwlan/regdb.bin"], check=True)

def map_radios(helper):
    data = bytearray(helper.read_bytes())
    old = b"/sys/devices/platform/soc/11280000.pcie/pci0000:00/0000:00:00.0/0000:01:00.0"
    new = b"/sys/devices/platform/soc/15200000.pcie/pci0000:00/0000:00:00.0/0000:01:00.0"
    offset = data.index(old + b"\\0")
    entry = 0x43334
    if struct.unpack_from("<4I", data, entry) != (offset + 0x10000, 1, 1, 0):
        sys.exit("Unexpected localphy PCI instance table")
    data[offset:offset + len(old)] = new
    helper.write_bytes(data)

build, cache, packages, _ = map(Path, sys.argv[1:5])
out = build / "wifi"
if out.exists():
    shutil.rmtree(out)
npk = packages / "wifi-qcom-be-7.25.3-arm64.npk"
if not npk.is_file():
    sys.exit(f"Missing {npk}")
with tempfile.TemporaryDirectory(dir=build) as tmp:
    work = Path(tmp)
    qcom = work / "qcom"
    unpack(npk, qcom)
    map_radios(qcom / HELPER)
    shutil.copytree(qcom, out / "wifi-qcom-be")
shutil.copy2(Path(__file__).with_name("start.sh"), out / "start.sh")
