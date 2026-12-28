#!/usr/bin/env python3
"""Run read-only firmware checks on Linux, preferring the packaged executable."""
import argparse
from functools import partial
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import tempfile
import zlib

ROOT = Path(__file__).resolve().parents[1]
PROFILES = {
    "fiberhome_hg5585f-ct": ["fiberhome,hg5585f-ct", "fiberhome,hg5585f-ct-usb-sfp"],
    "fiberhome_hg5585f-cu": ["fiberhome,hg5585f-cu", "fiberhome,hg5585f-cu-usb-sfp"],
    "znxt_zn515xg-d": ["znxt,zn515xg-d"],
    "h3c_hm2004-du": ["h3c,hm2004-du"],
}
WRT = ROOT.parent / "build/ct-15d7521-ef60e99/ponwrt-airoha-an7581-fiberhome_hg5585f-ct-squashfs-sysupgrade.itb"


def check(binary, path, label, compat, dist=None, error=None):
    result = subprocess.run([binary, "--check", "--compat", compat, path],
                            capture_output=True, text=True)
    info = json.loads(result.stdout)
    if error:
        assert result.returncode == 1 and info["error"] == error, info
        assert info["valid"] == (error == "Image incompatible with this board") and not info["compatible_match"], info
    else:
        assert result.returncode == 0 and info["valid"] and info["compatible_match"], info
        assert info["dist"] == dist and info["sha256"] == hashlib.sha256(path.read_bytes()).hexdigest(), info
        assert info["crc32"] and info["sha1"], info
    print(f"PASS  {label}  ({error or dist + ', valid=true, compatible_match=true'})")


def update_crc(data):
    struct.pack_into(">I", data, len(data) - 12, zlib.crc32(data[:-16]) ^ 0xffffffff)


def test(binary, work, profile, image):
    print(profile)
    devices = PROFILES[profile]
    ros = image.read_bytes()
    tsize = int.from_bytes(ros[-4:], "big")
    assert ros[-16:-12] == b"FWx0" and 24 < tsize <= 30 * 1024 + 24
    metadata = json.loads(ros[-tsize + 8:-16])
    assert metadata["version"]["board"] == profile
    # fwtool 1.1 puts the upgrade list in new_supported_devices.
    key = "new_supported_devices" if metadata["compat_version"] == "1.1" else "supported_devices"
    assert metadata[key] == devices, metadata

    run = partial(check, binary, compat=devices[0])

    for other, aliases in PROFILES.items():
        for compat in aliases:
            mismatch = None if profile == other else "Image incompatible with this board"
            check(binary, image, compat, compat, dist="PonROS", error=mismatch)

    tmp = work / "test.itb"
    cases = [(image, "initrd", b"\xfd7zXZ\x00")]
    if profile == "fiberhome_hg5585f-ct" and WRT.exists():
        run(WRT, "PonWrt external FIT", dist="PonWrt")
        cases.append((WRT, "rootfs", b"hsqs"))
    for path, label, marker in cases:
        data = bytearray(path.read_bytes())
        start = data.index(marker)
        data[start + 512] ^= 1
        tmp.write_bytes(data)
        run(tmp, f"corrupt {label}", error="FIT hash mismatch")

    # Exercise external relative offsets and a multi-string loadables property.
    its = work / "test.its"
    (work / "payload").write_bytes(bytes(4 * 1024 * 1024 + 57))
    its.write_text('''/dts-v1/;
    / {
        description = "relative data";
        images {
            kernel { data = /incbin/("payload"); type = "kernel"; arch = "arm64";
                     os = "linux"; compression = "none"; hash-1 { algo = "sha256"; }; };
            dt { data = "dt"; type = "flat_dt"; hash-1 { algo = "crc32"; }; };
            a { data = "loadable"; hash-1 { algo = "sha1"; }; };
            b { data = "second"; hash-1 { algo = "sha256"; }; };
        };
        configurations { config-1 { kernel = "kernel"; fdt = "dt"; loadables = "a", "b"; }; };
    };''')
    subprocess.run(["mkimage", "-E", "-f", its, tmp], cwd=work, check=True, stdout=subprocess.DEVNULL)
    data = bytearray(tmp.read_bytes() + ros[-tsize:])
    update_crc(data)
    tmp.write_bytes(data)
    run(tmp, "relative offsets + SHA-256 + default fallback", dist="PonROS")
    data[data.rindex(b"second")] ^= 1
    update_crc(data)
    tmp.write_bytes(data)
    run(tmp, "corrupt second loadable", error="FIT hash mismatch")

    # Leave CRC32 intact and corrupt only the second FIT hash.
    sha1 = subprocess.check_output(["fdtget", "-t", "bu", image, "/images/kernel-1/hash-2", "value"])
    data = bytearray(ros)
    data[data.index(bytes(map(int, sha1.split())))] ^= 1
    update_crc(data)
    tmp.write_bytes(data)
    run(tmp, "corrupt kernel SHA-1 only", error="FIT hash mismatch")

    data = bytearray(ros)
    struct.pack_into(">I", data, 12, 0xffffffff)
    update_crc(data)
    tmp.write_bytes(data)
    run(tmp, "invalid FDT strings offset", error="Invalid FIT structure")

    data = bytearray(ros)
    data[-12] ^= 1
    tmp.write_bytes(data)
    run(tmp, "corrupt fwtool CRC", error="fwtool CRC mismatch")
    check(binary, image, "wrong board", "vendor,other-board", error="Image incompatible with this board")
    for label, size in [("undersized", 4 * 1024**2 - 1), ("oversized", 60 * 1024**2 + 1)]:
        with tmp.open("wb") as file:
            file.truncate(size)
        run(tmp, label, error="Image size outside 4–60 MiB")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path)
    parser.add_argument("--profile", choices=PROFILES)
    parser.add_argument("--build-root", type=Path, default=os.getenv("BUILD_ROOT", ROOT / "build_dir"))
    parser.add_argument("--bin-root", type=Path, default=os.getenv("BIN_ROOT", ROOT / "bin"))
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as folder:
        work = Path(folder)
        for profile in ([args.profile] if args.profile else PROFILES):
            binary = args.binary or args.build_root / "airoha/an7581" / profile / "webui/ponros-sysupgrade"
            if not args.binary and not binary.exists():
                binary = work / "ponros-sysupgrade"
                subprocess.run(["make", "-sC", ROOT / "target/linux/airoha/webui/src",
                                f"OUT={work}", binary], check=True)
            image = args.bin_root / "targets/airoha/an7581" / f"ponros-7.25.3-airoha-an7581-{profile}-sysupgrade.itb"
            test(binary.resolve(), work, profile, image)


if __name__ == "__main__":
    main()
