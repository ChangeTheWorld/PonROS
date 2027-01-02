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
PON_JS = ROOT / "target/linux/airoha/webui/assets/npu-cockpit.js"
ZTE_UCI = ROOT / "target/linux/zte/zx279133/pon/src/uci_cfg.c"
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
    pon_js = PON_JS.read_text()
    mode_section = pon_js[pon_js.index("const ponModes"):pon_js.index("const ponOptions")]
    options_section = pon_js[pon_js.index("const ponModeOptions"):pon_js.index("let ponPlatform")]
    assert mode_section.count('"": "Disabled"') == 1
    assert mode_section.count('disabled: "Disabled"') == 1
    assert "disabled:" not in options_section and '"10gepon":' not in options_section
    assert pon_js.count('"": ponModes[""]') == 2
    assert 'const ponModeOptions = {' in pon_js
    assert 'gpon: ponModes.gpon' in pon_js and 'epon: ponModes.epon' in pon_js
    assert pon_js.count('"epon-10g-1g": ponModes["epon-10g-1g"]') == 2
    assert pon_js.count('"epon-10g-10g": ponModes["epon-10g-10g"]') == 2
    zte_uci = ZTE_UCI.read_text()
    assert 'strcasecmp(s, "epon-10g-1g")' in zte_uci
    assert 'strcasecmp(s, "epon-10g-10g")' in zte_uci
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
        assert [status["ethernet"][f"lan{i}"] for i in range(1, 5)] == ["ether1", "ether2", "ether3", "ether4"]
        assert status["nnp"] is True and status["npu"] is True
        assert status["offload_enable"] == 1 and status["offload_writable"] is False
        (root / "sys/kernel/debug/zx279133_ros_offload").mkdir(parents=True, exist_ok=True)
        (root / "sys/kernel/debug/zx279133_ros_offload/offload_enable").write_text("1\n")
        (root / "sys/kernel/debug/zx279133_ros_offload/flush").write_text("")
        st_rw = json.loads(subprocess.check_output([exe, "status"], cwd=root, env=env, text=True))
        assert st_rw["offload_enable"] == 1 and st_rw["offload_writable"] is True
        assert telemetry["platform"] == "zte" and telemetry["nnp"]["bound_flows"] == 7
        assert telemetry["ppe"]["bound_flows"] == 7 and telemetry["ppe"]["hw_bytes"] == 4567
        assert isinstance(telemetry["cpu"], list)
        assert flows["available"] and flows["platform"] == "zte" and flows["bound"] == 7
        # Exercise real ZX279133 debugfs + conntrack [HW_OFFLOAD] parsing.
        (root / "sys/kernel/debug/zx279133-flows-19000000.ethernet").write_text(
            "up multi wanid 0 pppoe 1 tun4in6 0 snat 1 snat6 0 dnat6 0 age 4 wan_vlan 1 queue 3 zcam 0/0/239 stat 4 packets 179 bytes 29014\n"
            "down full wanid 16 pppoe 1 tun4in6 0 snat 0 snat6 0 dnat6 0 age 5 wan_vlan 1 queue 0 zcam 0/1/12 stat 5 packets 800 bytes 900000\n"
            "host_sync pending 0 error 0 zcam_used 2\n"
        )
        (root / "sys/kernel/debug/zx279133_wifi").write_text(
            "soc=zx279133 mode=qca-woe-stock-direct d17=1 d18=1 aps=2 stas=3\n"
            "  lease=1 tx_prep=1 tx_on=1 tx_reclaimed=42 tx_fault=0 rx_on=1\n"
        )
        (root / "sys/kernel/debug/zx279133-l2br").write_text(
            "ppu_armed=1 d13u_armed=0 vid_key_active=1 active_wan_port=6 active_count=1 fdb_hw=4\n"
        )
        (root / "proc/stat").write_text("cpu  100 0 50 850 0 0 10 0\n")
        (root / "proc/net").mkdir(parents=True, exist_ok=True)
        (root / "proc/net/nf_conntrack").write_text(
            "ipv4     2 tcp      6 src=192.168.9.254 dst=1.1.1.1 sport=50000 dport=443 packets=100 bytes=12000 "
            "src=1.1.1.1 dst=100.64.0.2 sport=443 dport=50000 packets=200 bytes=250000 [HW_OFFLOAD] mark=0 use=3\n"
        )
        st2 = json.loads(subprocess.check_output([exe, "status"], cwd=root, env=env, text=True))
        tel2 = json.loads(subprocess.check_output([exe, "telemetry"], cwd=root, env=env, text=True))
        fl2 = json.loads(subprocess.check_output([exe, "flows"], cwd=root, env=env, text=True))
        assert st2["wifi_woe"]["soc"] == "zx279133" and st2["wifi_woe"]["lease"] == 1
        assert st2["l2br"]["vid_key_active"] == 1 and st2["l2br"]["fdb_hw"] == 4
        assert tel2["ppe"]["bound_flows"] == 2 and tel2["ppe"]["up_flows"] == 1 and tel2["ppe"]["down_flows"] == 1
        assert tel2["ppe"]["pppoe_flows"] == 2 and tel2["ppe"]["zcam_used"] == 2
        assert tel2["ppe"]["wifi_flows"] == 3 and tel2["ppe"]["l2_flows"] == 4
        assert fl2["wifi"] == 3 and fl2["l2"] == 4
        assert len(tel2["cpu"]) == 1 and tel2["nnp"]["zcam_used"] == 2
        assert fl2["bound"] == 2 and len(fl2["entries"]) == 1
        assert fl2["entries"][0]["proto"] == "TCP" and fl2["entries"][0]["src"] == "192.168.9.254:50000"
        assert fl2["entries"][0]["nat"] == "100.64.0.2:50000->1.1.1.1:443"
        assert fl2["entries"][0]["packets"] == 300 and fl2["entries"][0]["bytes"] == 262000
        # Without DIAG_LIST, only conntrack identifies native IPv6. One connection
        # can have two hardware directions and no accounting extension.
        table = root / "sys/kernel/debug/zx279133-flows-19000000.ethernet"
        table.write_text("up refused pppoe tun4in6 0\n" + table.read_text().replace(" snat 1", " snat 0"))
        (root / "proc/net/nf_conntrack").write_text(
            "ipv6 10 tcp 6 src=2001:db8::1 dst=2001:db8::2 sport=50000 dport=443 "
            "src=2001:db8::2 dst=2001:db8::1 sport=443 dport=50000 [HW_OFFLOAD]\n"
        )
        ppe = json.loads(subprocess.check_output([exe, "telemetry"], cwd=root, env=env))["ppe"]
        native = json.loads(subprocess.check_output([exe, "flows"], cwd=root, env=env))
        assert native["bound"] == ppe["bound_flows"] == 2
        assert native["ipv6"] == ppe["ipv6_flows"] == 1 and native["ipv4"] == ppe["ipv4_flows"] == 0
        assert native["entries"][0]["family"] == "IPv6" and native["entries"][0]["rate_bps"] is None
        env.update(PON_SIM="1", PON_SIM_AUTH="admin:",
                   PON_CONF_PATH=str(root / "flash/rw/pon.conf"), PON_ZTE_BASE=str(root / "flash/onutik/pon/"))
        (root / "flash/rw").mkdir(parents=True)
        (root / "flash/onutik/pon").mkdir(parents=True)
        (root / "flash/onutik/pon/apply.sh").write_text("#!/bin/sh\nexit 0\n")
        (root / "flash/onutik/pon/apply.sh").chmod(0o755)
        (root / "flash/rw/pon.conf").write_text(
            "config pon 'main'\n"
            " option enabled '1'\n"
            " option mode '10gepon'\n"
        )
        auth = "Basic " + base64.b64encode(b"admin:").decode()
        def pon_call(route, payload=""):
            out = subprocess.check_output([exe, "pon-route", route, auth, payload], cwd=root, env=env, text=True)
            lines = out.splitlines()
            return int(lines[0]), json.loads("\n".join(lines[1:])) if len(lines) > 1 else None
        code, cfg = pon_call("GET /api/pon/config")
        assert code == 200 and cfg["xpon"]["netdev"] == "pon1"
        assert cfg["xpon"]["mode"] == "epon-10g-1g"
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
        for mode in ("gpon", "epon", "epon-10g-1g", "epon-10g-10g"):
            mode_body = json.loads(body)
            mode_body["xpon"]["mode"] = mode
            code, mode_saved = pon_call("POST /api/pon/config", json.dumps(mode_body))
            assert code == 200 and mode_saved["xpon"]["mode"] == mode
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
        (root / "flash/rw/pon.conf").write_text(
            "config pon 'main'\n option mode '10gepon_sym'\n"
        )
        code, reloaded_alias = pon_call("GET /api/pon/config")
        assert code == 200 and reloaded_alias["xpon"]["mode"] == "epon-10g-10g"
        bad = json.dumps({"xpon": {"mode": "invalid"}})
        code, _ = pon_call("POST /api/pon/config", bad)
        assert code == 400
        for route in ("GET /api/pon/diagnostics", "GET /api/pon/status"):
            code, result = pon_call(route)
            assert code == 200 and result["available"] and result["platform"] == "zte"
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
