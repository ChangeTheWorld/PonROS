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
    candidates = (
        b"/sys/devices/platform/soc/11280000.pcie/pci0000:00/0000:00:00.0/0000:01:00.0",
        b"/sys/devices/platform/soc/1fc20000.pcie/pci0001:00/0001:00:00.0/0001:01:00.0",
    )
    target = b"/sys/devices/platform/soc/15200000.pcie/pci0000:00/0000:00:00.0/0000:01:00.0"
    for old in candidates:
        offset = data.find(old + b"\0")
        if offset >= 0:
            break
    else:
        sys.exit("localphy-qcom-be has no supported PCI instance")
    entry = 0x43334
    values = struct.unpack_from("<4I", data, entry)
    if values[0] != offset + 0x10000 or values[1:3] != (1, 1):
        sys.exit("Unexpected localphy PCI instance table")
    data[offset:offset + len(old)] = target
    # Keep QCN9224 single-wiphy multi-radio instance mode (0) matching stock 11280000.pcie.
    struct.pack_into("<I", data, entry + 12, 0)
    helper.write_bytes(data)

build, cache, packages, _ = map(Path, sys.argv[1:5])
out = build / "wifi"
if out.exists():
    shutil.rmtree(out)
npk = packages / "wifi-qcom-be-7.25.3-arm64.npk"
cache_qcom = cache / "wifi-qcom-be"
if npk.is_file():
    with tempfile.TemporaryDirectory(dir=build) as tmp:
        work = Path(tmp)
        qcom = work / "qcom"
        unpack(npk, qcom)
        map_radios(qcom / HELPER)
        shutil.copytree(qcom, out / "wifi-qcom-be")
elif (cache_qcom / HELPER).is_file() and (cache_qcom / "lib/bdwlan/regdb.bin").is_file():
    helper = cache_qcom / HELPER
    regdb = cache_qcom / "lib/bdwlan/regdb.bin"
    if hashlib.sha256(helper.read_bytes()).hexdigest() != "80532e0fb26aea5e413ec98381f06493eccaff5251f8871458c260ddd6b826bf":
        sys.exit("Invalid cached localphy-qcom-be")
    if hashlib.sha256(regdb.read_bytes()).hexdigest() != "78122bcdab06d9446de6cfd78a2b791c5610021f1998ccc7d33ca6e7f5889288":
        sys.exit("Invalid cached Qualcomm regdb")
    qcom = out / "wifi-qcom-be"
    qcom.mkdir(parents=True)
    (qcom / HELPER).parent.mkdir(parents=True, exist_ok=True)
    (qcom / "lib/bdwlan").mkdir(parents=True, exist_ok=True)
    shutil.copy2(helper, qcom / HELPER)
    shutil.copy2(regdb, qcom / "lib/bdwlan/regdb.bin")
    map_radios(qcom / HELPER)
else:
    sys.exit(f"Missing {npk} and verified wifi-qcom-be cache")
shutil.copy2(Path(__file__).with_name("start.sh"), out / "start.sh")

mod_out = out / "modules"
mod_out.mkdir(parents=True, exist_ok=True)
obj = build / "obj"
for rel in (
    "drivers/soc/qcom/qmi_helpers.ko",
    "drivers/net/wireless/ath/ath12k/ath12k.ko",
    "drivers/net/wireless/ath/ath12k/wifi7/ath12k_wifi7.ko",
):
    src = obj / rel
    if not src.is_file():
        sys.exit(f"Missing built kernel module {src}")
    shutil.copy2(src, mod_out / src.name)
