"""Stage the AN7581 Wi-Fi payload from verified RouterOS 7.25.3 packages."""
import hashlib
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile

from check_ko_abi import extract_squashfs_from_npk
from tools import pipeline_order, tdma_enqueue_lock, tdma_length_guard, tdma_retry


def unpack(npk, dest, files, digest=None):
    if digest and hashlib.sha256(npk.read_bytes()).hexdigest() != digest:
        sys.exit(f"Unexpected package checksum for {npk}")
    image = dest.with_suffix(".sqfs")
    extract_squashfs_from_npk(str(npk), str(image))
    subprocess.run(["unsquashfs", "-no-progress", "-d", dest, image, *files], check=True)


def map_radios(helper):
    data = bytearray(helper.read_bytes())
    old = b"/sys/devices/platform/soc/11280000.pcie/pci0000:00/0000:00:00.0/0000:01:00.0"
    new = b"/sys/devices/platform/soc/1fc20000.pcie/pci0001:00/0001:00:00.0/0001:01:00.0"
    offset = data.index(old + b"\0")
    entry = 0x43334
    if struct.unpack_from("<4I", data, entry) != (offset + 0x10000, 1, 1, 0):
        sys.exit("Unexpected localphy PCI instance table")
    data[offset:offset + len(old)] = new
    struct.pack_into("<I", data, entry + 12, 1)
    helper.write_bytes(data)


build, cache, packages, npu_firmware = map(Path, sys.argv[1:5])
out = build / "wifi"
if out.exists():
    shutil.rmtree(out)

# Only reuse the mapped helper and firmware from a verified offline payload.
if (packages / "wifi-qcom-be-7.25.3-arm64.npk").is_file():
    with tempfile.TemporaryDirectory(dir=build) as tmp:
        work = Path(tmp)
        helper = "nova/bin/localphy-qcom-be"
        qcom = work / "qcom"
        unpack(packages / "wifi-qcom-be-7.25.3-arm64.npk", qcom,
               [helper, "lib/bdwlan/regdb.bin"],
               "c45bd9a37b77b8cb37f03bd049d691f10a0a98b4226160e4ee6382bcde1c0732")
        map_radios(qcom / helper)
        shutil.copytree(qcom, out / "wifi-qcom-be")

        mtk = work / "mtk"
        firmware = [f"lib/firmware/mediatek/mt7916_{part}.bin"
                    for part in ("rom_patch", "wa", "wm")]
        unpack(packages / "wifi-mediatek-7.25.3-arm.npk", mtk,
               [*firmware, "lib/firmware/regulatory.db"],
               "611369379fd967ea50e4bbda0b72f2217b1705f056eeccb1bc855a17d3373c2b")
        shutil.copytree(mtk / "lib/firmware", out / "firmware")
else:
    cached = {
        "firmware/mediatek/mt7916_rom_patch.bin": "d74eda13fc1dbd49f5bbe46738f5a24fbfb270c97f76623a0b21e8a08a883fd4",
        "firmware/mediatek/mt7916_wa.bin": "abeeb31611d3faed6178357988fc54858ddf7f7a5eb742d41fb55e9bb6da3fdc",
        "firmware/mediatek/mt7916_wm.bin": "64d86cfa4f00f9452b4706389d648d4ce0e563ddd512cc9845ba4e4442e99cb0",
        "firmware/regulatory.db": "d10e3fcfdae8d2a9ddf92dfc459fdcb1733366772c278595d4b8d19e91358493",
        "wifi-qcom-be/nova/bin/localphy-qcom-be": "80532e0fb26aea5e413ec98381f06493eccaff5251f8871458c260ddd6b826bf",
        "wifi-qcom-be/lib/bdwlan/regdb.bin": "78122bcdab06d9446de6cfd78a2b791c5610021f1998ccc7d33ca6e7f5889288",
    }
    for name, digest in cached.items():
        source = cache / name
        if hashlib.sha256(source.read_bytes()).hexdigest() != digest:
            sys.exit(f"Invalid cached Wi-Fi file {name}")
        (out / name).parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(source, out / name)
airoha = out / "firmware/airoha"
airoha.mkdir()

# PonWrt package/firmware/znxt-zn515-mt7916-eeprom, generic iCal template.
extra_firmware = {
    "mediatek/mt7916_eeprom.bin": "119914b9ae7bf9bd11ebc6cb4b8e0ca57d1551a6b3b180579fbb8ff0a06b51ea",
}
for name in sys.argv[5:]:
    if name not in extra_firmware:
        sys.exit(f"Unknown Wi-Fi firmware {name}")
    data = (Path(__file__).parent / "firmware" / name).read_bytes()
    if hashlib.sha256(data).hexdigest() != extra_firmware[name]:
        sys.exit(f"Unexpected firmware checksum for {name}")
    (out / "firmware" / name).write_bytes(data)

rv32 = npu_firmware / "en7581_MT7916_npu_rv32.bin"
guarded = tdma_length_guard.guard(rv32.read_bytes())
ordered = pipeline_order.fix_order(guarded)
locked = tdma_enqueue_lock.serialize_enqueue(ordered)
patched = tdma_retry.candidate(locked, tdma_retry.build())
expected = "e918c5e81b0efed82b884c6948a7c187ef6f01c3965144d8912bec34dd483d86"
if len(patched) > 0x40000 or hashlib.sha256(patched).hexdigest() != expected:
    sys.exit("Unexpected patched MT7916 NPU firmware size or checksum")
(airoha / rv32.name).write_bytes(patched)
shutil.copy2(npu_firmware / "en7581_MT7916_npu_data.bin", airoha)
shutil.copy2(Path(__file__).with_name("start.sh"), out)
