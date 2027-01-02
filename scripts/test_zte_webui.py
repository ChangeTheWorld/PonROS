#!/usr/bin/env python3
"""Offline ZX279133 WebUI and split-UBI smoke test."""
import json
import base64
import io
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import tarfile

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "target/linux/airoha/webui/src"
HARNESS = r'''
#define main daemon_main
#include "npu-webui-d.c"
#undef main
int main(int argc, char **argv) {
    init_hardware();
    if (!strcmp(argv[1], "status")) status(stdout, "");
    else if (!strcmp(argv[1], "telemetry")) telemetry(stdout);
    else if (!strcmp(argv[1], "flows")) flows(stdout, "");
    else if (!strcmp(argv[1], "pon")) { char *r = NULL; pon_request("GET /api/pon/status", "", NULL, &r); if (r) { puts(r); free(r); } }
    else if (!strcmp(argv[1], "pon-route")) { char *r = NULL; int c = pon_request(argv[2], argv[3], argc > 4 ? argv[4] : "", &r); printf("%d\n", c); if (r) { puts(r); free(r); } }
    else if (!strcmp(argv[1], "fwstatus")) fw_status(stdout);
    return 0;
}
'''

def main():
    with tempfile.TemporaryDirectory() as d:
        root = Path(d)
        for path, text in {
            "sys/kernel/debug/zx279133-flows-19000000.ethernet": "bound_flows 7\nhw_packets 123\nhw_bytes 4567\n",
            "sys/kernel/debug/zx279133_wifi": "mode wed\naps 2\nstas 9\ntx_reclaimed 11\n",
            "sys/kernel/debug/zx279133-l2br": "status active\nslots 2\n",
            "proc/device-tree/model": "ZTE ZXHN G7715V5\n",
            "proc/device-tree/compatible": "zte,g7715v5\0zte,zxhn-g7715v5\0",
        }.items():
            p = root / path
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_text(text)
        exe = root / "probe"
        subprocess.run(["cc", "-std=gnu99", "-DWEBUI_ROOT=\".\"", "-DCLOCK_BOOTTIME=CLOCK_MONOTONIC",
                        "-I", SRC, "-x", "c", "-", SRC / "telemetry.c", SRC / "flows.c",
                        SRC / "rest.c", SRC / "pon.c", SRC / "cJSON.c", SRC / "firmware.c", "-lm", "-pthread", "-o", exe],
                       input=HARNESS, text=True, cwd=root, check=True)
        env = dict(os.environ, PON_BACKEND="zte")
        status = json.loads(subprocess.check_output([exe, "status"], cwd=root, env=env, text=True))
        telemetry = json.loads(subprocess.check_output([exe, "telemetry"], cwd=root, env=env, text=True))
        flows = json.loads(subprocess.check_output([exe, "flows"], cwd=root, env=env, text=True))
        assert status["soc"] == "ZX279133" and status["model"] == "ZTE ZXHN G7715V5"
        assert telemetry["platform"] == "zte" and telemetry["nnp"]["bound_flows"] == 7
        assert flows["available"] and flows["platform"] == "zte"
        env.update(PON_SIM="1", PON_SIM_AUTH="admin:",
                   PON_CONF_PATH=str(root / "flash/rw/pon.conf"), PON_ZTE_BASE=str(root / "flash/onutik/pon/"))
        (root / "flash/rw").mkdir(parents=True)
        (root / "flash/onutik/pon").mkdir(parents=True)
        (root / "flash/onutik/pon/apply.sh").write_text("#!/bin/sh\nexit 0\n")
        (root / "flash/onutik/pon/apply.sh").chmod(0o755)
        auth = "Basic " + base64.b64encode(b"admin:").decode()
        def pon_call(route, payload=""):
            out = subprocess.check_output([exe, "pon-route", route, auth, payload], cwd=root, env=env, text=True)
            lines = out.splitlines()
            return int(lines[0]), json.loads("\n".join(lines[1:])) if len(lines) > 1 else None
        code, cfg = pon_call("GET /api/pon/config")
        assert code == 200 and cfg["xpon"]["netdev"] == "pon1"
        body = json.dumps({
            "xpon": {"mode": "xgpon", "serial_number": "ZTEG12345678",
                     "registration_id": "text:customer-123", "pon_mac": "02:27:91:33:00:01"},
            "omci": {"vendor_id": "HWTC", "loid": "alice", "loid_password": "secret",
                     "equipment_id": "HG8145X6", "hardware_version": "V1.0",
                     "software_version": "V5R020C00S100", "operator_id": "CTC",
                     "omcc_version": "0xb4", "disable_enhanced_security": "1"},
        })
        code, saved = pon_call("POST /api/pon/config", body)
        assert code == 200 and saved["xpon"]["mode"] == "xgpon"
        assert saved["omci"]["equipment_id"] == "HG8145X6"
        text = (root / "flash/rw/pon.conf").read_text()
        assert "config pon 'main'" in text and "option enabled '1'" in text
        assert "option equipment_id 'HG8145X6'" in text and "option omcc_version '0xb4'" in text
        assert "option vendor_id 'HWTC'" in text and "option loid 'alice'" in text
        code, reloaded = pon_call("GET /api/pon/config")
        assert code == 200 and reloaded["xpon"]["registration_id"] == "text:customer-123"
        assert reloaded["omci"]["equipment_id"] == "HG8145X6"
        assert reloaded["omci"]["hardware_version"] == "V1.0"
        assert reloaded["omci"]["software_version"] == "V5R020C00S100"
        assert reloaded["omci"]["operator_id"] == "CTC"
        assert reloaded["omci"]["omcc_version"] == "0xb4"
        assert reloaded["omci"]["disable_enhanced_security"] == "1"
        assert reloaded["omci"]["loid"] == "alice" and reloaded["omci"]["vendor_id"] == "HWTC"
        bad = json.dumps({"xpon": {"mode": "invalid"}})
        code, _ = pon_call("POST /api/pon/config", bad)
        assert code == 400
        for route in ("GET /api/pon/diagnostics", "GET /api/pon/status"):
            code, result = pon_call(route)
            assert code == 200 and result["available"]
        (root / "proc/cmdline").write_text("onutik.persist=1\n")
        for path, value in {
            "sys/class/mtd/mtd6/name": "kernel\n", "sys/class/mtd/mtd7/name": "ubi\n",
            "sys/class/ubi/ubi0/eraseblock_size": "126976\n",
            "sys/class/ubi/ubi0/avail_eraseblocks": "1000\n",
            "sys/class/ubi/ubi0/ro_mode": "0\n", "sys/class/ubi/ubi0/mtd_num": "7\n",
            "sys/class/ubi/ubi0_0/name": "rootfs\n", "sys/class/ubi/ubi0_0/reserved_ebs": "300\n",
            "sys/class/ubi/ubi0_0/data_bytes": "10\n", "sys/class/ubi/ubi0_0/dev": "250:0\n",
            "sys/class/ubi/ubi0_1/name": "rootfs_data\n", "sys/class/ubi/ubi0_1/reserved_ebs": "400\n",
            "sys/class/ubi/ubi0_1/data_bytes": "10\n", "sys/class/ubi/ubi0_1/dev": "250:1\n",
        }.items():
            p = root / path
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_text(value)
        for flags in ("0x0\n", "0x400\n"):
            (root / "sys/class/mtd/mtd6/flags").write_text(flags)
            (root / "sys/class/mtd/mtd7/flags").write_text(flags)
            status = json.loads(subprocess.check_output([exe, "fwstatus"], cwd=root, env=env, text=True))
            assert status["read_only"] == (flags == "0x0\n")
        image = Path(os.getenv("ZTE_SYSUPGRADE", ROOT / "bin/targets/zte/zx279133/onutik-7.25.3-zte-zx279133-zte_g7715v5-sysupgrade.bin"))
        cli = Path(os.getenv("ZTE_SYSUPGRADE_CLI", ROOT / "build_dir/zte/zx279133/zte_g7715v5/webui/onutik-sysupgrade"))
        if image.exists() and cli.exists():
            def check(path, compat="zte,g7715v5"):
                return subprocess.run([cli, "--check", "--compat", compat, path],
                                      capture_output=True, text=True)
            result = check(image)
            assert result.returncode == 0 and json.loads(result.stdout)["valid"]
            with tarfile.open(image, "r:") as archive:
                members = {m.name: m for m in archive.getmembers()}
                synthetic = root / "zwrt-sysupgrade.bin"
                with tarfile.open(synthetic, "w:") as output:
                    for member in archive.getmembers():
                        if member.isfile():
                            member_data = archive.extractfile(member).read()
                            output.addfile(member, io.BytesIO(member_data))
            subprocess.run(["python3", str(ROOT / "scripts/append_fwtool_meta.py"), synthetic,
                            "--board", "zte_g7715v5", "--supported-devices",
                            "zte,g7715v5 zte,zxhn-g7715v5", "--compat-version", "1.0",
                            "--dist", "OpenWrt", "--version", "23.05.5", "--target", "zte/zx279133"],
                           check=True, stdout=subprocess.DEVNULL)
            result = check(synthetic)
            assert result.returncode == 0 and json.loads(result.stdout)["dist"] == "OpenWrt"
            for name, expected in (("kernel", "Split-UBI kernel is not a FIT image"),
                                   ("root", "Split-UBI root is not SquashFS")):
                bad = root / (name + ".bad")
                shutil.copyfile(image, bad)
                member = next(m for m in members.values() if m.name.endswith("/" + name))
                with bad.open("r+b") as f:
                    f.seek(member.offset_data)
                    f.write(b"BAD!")
                result = check(bad)
                assert result.returncode == 1 and json.loads(result.stdout)["error"] == expected
            result = check(image, "vendor,other-board")
            assert result.returncode == 1 and not json.loads(result.stdout)["compatible_match"]
    print("PASS ZTE NNP status, telemetry, flows, platform detection, PON UCI roundtrip and diagnostics")

if __name__ == "__main__":
    main()
