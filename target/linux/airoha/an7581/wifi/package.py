"""Stage the AN7581 Wi-Fi payload from verified RouterOS 7.25.3 packages."""
import hashlib
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile

from check_ko_abi import audit_squashfs, extract_squashfs_from_npk, load_symvers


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


build, main, packages, npu_firmware = map(Path, sys.argv[1:5])
out = build / "wifi"
modules = out / "modules"
required = {"airoha_npu.ko", "packet_hook.ko", "c2.ko", "c2glue.ko", "compat.ko",
            "cfg80211.ko", "mac80211.ko", "mt76.ko", "mt76-connac-lib.ko", "mt7915e.ko"}
with tempfile.TemporaryDirectory(dir=build) as tmp:
    work = Path(tmp)
    base = work / "base"
    unpack(main, base, ["lib/modules/5.6.3/misc/c2glue.ko",
                        "lib/modules/5.6.3/drivers/net/packet_hook.ko",
                        "bndl/wifi/lib/modules/5.6.3/misc/c2.ko"])
    shutil.copytree(modules, base / "backports")
    symvers = build / "obj/Module.symvers"
    builtins, modular = load_symvers(symvers)
    if audit_squashfs(base, builtins, modular, True, required):
        sys.exit(1)
    # c2 imports must also be visible to a module without MODULE_LICENSE.
    restricted = {line.split()[1] for line in symvers.read_text().splitlines()
                  if line.split()[3] == "EXPORT_SYMBOL_GPL"}
    imports = subprocess.check_output(["nm", "-u", next(base.rglob("c2.ko"))], text=True)
    unavailable = restricted.intersection(imports.split())
    if unavailable:
        sys.exit(f"Unavailable c2 imports: {sorted(unavailable)}")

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

for part in ("rv32", "data"):
    shutil.copy2(npu_firmware / f"en7581_MT7916_npu_{part}.bin", airoha)
shutil.copy2(Path(__file__).with_name("start.sh"), out)
