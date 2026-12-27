#!/usr/bin/env python3
"""Run read-only firmware checks on Linux, preferring the packaged executable."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import tempfile
import zlib

ROOT = Path(__file__).resolve().parents[1]
PROFILE = "fiberhome_hg5585f-ct"
BINARY = Path("/workdir/ponros-build/airoha/an7581") / PROFILE / "webui/ponros-sysupgrade"
ROS = ROOT / f"bin/targets/airoha/an7581/ponros-7.25.3-airoha-an7581-{PROFILE}-sysupgrade.itb"
WRT = ROOT.parent / f"build/ct-15d7521-ef60e99/ponwrt-airoha-an7581-{PROFILE}-squashfs-sysupgrade.itb"
COMPAT = "fiberhome,hg5585f-ct"


def run(binary, path, label, dist=None, error=None, compat=COMPAT):
    result = subprocess.run([binary, "--check", "--compat", compat, path],
                            capture_output=True, text=True)
    info = json.loads(result.stdout)
    if error:
        assert result.returncode == 1 and info["error"] == error, info
        assert info["valid"] == (compat != COMPAT) and not info["compatible_match"], info
    else:
        assert result.returncode == 0 and info["valid"] and info["compatible_match"], info
        assert info["dist"] == dist and info["sha256"] == hashlib.sha256(path.read_bytes()).hexdigest(), info
        assert info["crc32"] and info["sha1"], info
    print(f"PASS  {label}  ({error or dist + ', valid=true, compatible_match=true'})")


def update_crc(data):
    struct.pack_into(">I", data, len(data) - 12, zlib.crc32(data[:-16]) ^ 0xffffffff)


def test(binary, work):
    run(binary, ROS, "PonROS inline FIT", dist="PonROS")
    run(binary, WRT, "PonWrt external FIT", dist="PonWrt")
    tmp = work / "test.itb"
    for path, label, marker in [(ROS, "initrd", b"\xfd7zXZ\x00"), (WRT, "rootfs", b"hsqs")]:
        data = bytearray(path.read_bytes())
        start = data.index(marker)
        data[start + 512] ^= 1
        tmp.write_bytes(data)
        run(binary, tmp, f"corrupt {label}", error="FIT hash mismatch")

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
    ros = ROS.read_bytes()
    tsize = int.from_bytes(ros[-4:], "big")
    data = bytearray(tmp.read_bytes() + ros[-tsize:])
    update_crc(data)
    tmp.write_bytes(data)
    run(binary, tmp, "relative offsets + SHA-256 + default fallback", dist="PonROS")
    data[data.rindex(b"second")] ^= 1
    update_crc(data)
    tmp.write_bytes(data)
    run(binary, tmp, "corrupt second loadable", error="FIT hash mismatch")

    # Leave CRC32 intact and corrupt only the second FIT hash.
    sha1 = subprocess.check_output(["fdtget", "-t", "bu", ROS, "/images/kernel-1/hash-2", "value"])
    data = bytearray(ros)
    data[data.index(bytes(map(int, sha1.split())))] ^= 1
    update_crc(data)
    tmp.write_bytes(data)
    run(binary, tmp, "corrupt kernel SHA-1 only", error="FIT hash mismatch")

    data = bytearray(ros)
    struct.pack_into(">I", data, 12, 0xffffffff)
    update_crc(data)
    tmp.write_bytes(data)
    run(binary, tmp, "invalid FDT strings offset", error="Invalid FIT structure")

    data = bytearray(ros)
    data[-12] ^= 1
    tmp.write_bytes(data)
    run(binary, tmp, "corrupt fwtool CRC", error="fwtool CRC mismatch")
    run(binary, ROS, "wrong board", compat="vendor,other-board", error="Image incompatible with this board")
    for label, size in [("undersized", 4 * 1024**2 - 1), ("oversized", 60 * 1024**2 + 1)]:
        with tmp.open("wb") as file:
            file.truncate(size)
        run(binary, tmp, label, error="Image size outside 4–60 MiB")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as folder:
        work = Path(folder)
        binary = args.binary or BINARY
        if not args.binary and not binary.exists():
            binary = work / "ponros-sysupgrade"
            subprocess.run(["make", "-sC", ROOT / "target/linux/airoha/webui/src",
                            f"OUT={work}", binary], check=True)
        test(binary.resolve(), work)


if __name__ == "__main__":
    main()
