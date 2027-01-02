#!/usr/bin/env python3
"""Exercise the WebUI's kernel interfaces on an isolated synthetic filesystem."""
import json
from pathlib import Path
import subprocess
import tempfile

SRC = Path(__file__).resolve().parents[1] / "target/linux/airoha/webui/src"
HARNESS = r"""
#define main daemon_main
#include "npu-webui-d.c"
#undef main

int main(int argc, char **argv) {
    if (argc != 2)
        return 2;
    init_ports();
    if (!strcmp(argv[1], "telemetry"))
        telemetry(stdout);
    else if (!strcmp(argv[1], "status"))
        status(stdout, "");
    else if (!strcmp(argv[1], "flows"))
        flows(stdout, "");
    else if (!strcmp(argv[1], "storage"))
        fw_status(stdout);
    else if (!strcmp(argv[1], "upgrade"))
        firmware_post(stdout, "upgrade", NULL, "", 0, 1, true);
    else
        printf("%d", control(argv[1]));
    return 0;
}
"""


def run(root):
    def put(path, value):
        dest = root / path
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_text(value + "\n")
        return dest

    def get(arg):
        return json.loads(subprocess.check_output([exe, arg], cwd=root, text=True))

    exe = root / "probe"
    sources = [SRC / name for name in ("telemetry.c", "flows.c", "rest.c", "pon.c", "cJSON.c", "firmware.c")]
    subprocess.run(["cc", "-std=gnu99", "-Wall", "-Wextra", "-Werror", "-pthread", "-I", SRC,
                    '-DWEBUI_ROOT="."', "-x", "c", "-", *sources, "-lm", "-o", exe],
                   input=HARNESS, text=True, check=True)
    ppe = "sys/kernel/debug/ppe/"
    radio = "sys/kernel/debug/ieee80211/phy7/"
    put(ppe + "config", "ifc_enabled 1\nwed0 1\nwed1 0\nfilter_generation 9")
    put(ppe + "stats", "bound_flows 4\nl2_flows 3\nwifi_peer_flows 2\nifc_used 1\ntdma_uncounted 1")
    put(ppe + "bind", "0001a BND IPv6 5T orig=2001:db8:0:0:0:0:0:1:24->2001:db8:0:0:0:0:0:2:80 "
        "eth=02:00:00:00:00:01->02:00:00:00:00:02 etype=0a83 data=00000000 vlan=0,0 "
        "ib1=2a000000 ib2=00000062 packets=0 bytes=0 wifi=1 rx_wlan=1 l2=1 wifi_peer=1 accounted=0 bind_id=5")
    row = get("flows")["entries"][0]
    assert row["dst"] == "[2001:db8::2]:80" and row["wifi_peer"] and row["packets"] is None
    put(ppe + "entries", "")
    assert get("flows")["bound"] == 0
    for legacy, modern, action in [("l2_offload_enable", "l2_offload", "set_l2_offload"),
                                   ("wifi_peer_enable", "wifi_peer_offload", "set_wifi_peer_offload")]:
        old = put(ppe + legacy, "1")
        cmd = json.dumps({"action": action, "enabled": False})
        assert get(cmd) == 200 and old.read_text() == "0\n"
        old.write_text("1\n")
        new = put(ppe + modern, "1")
        assert get(cmd) == 200 and new.read_text() == "0\n" and old.read_text() == "1\n"
        assert get("status")[legacy] == 0
    assert get('{"action":"set_offload","enabled":2}') == 400
    for node, action, arg in [("offload_enable", "set_offload", {"enabled": True}),
                              ("wifi_offload_enable", "set_wifi_offload", {"enabled": True}),
                              ("offload_min_pkts", "set_min_pkts", {"value": 32}), ("flush", "flush", {})]:
        path = put(ppe + node, "0")
        assert get(json.dumps(dict(action=action, **arg))) == 200
        assert int(path.read_text()) == arg.get("value", 1)
    put(radio + "mt76/rx-queues", "queue | hw-queued | head | tail |\n0 | 32 | 4 | 6 |")
    put(radio + "mt76/npu_rx", "authorized: 2 sleeping: 1\nstarted: 1\nlast_crsn: 0x0f\n"
        "ppe_learn: 4294967298\nband1: channel=2 irq=8 packets=61\nband1: consumer=12\nmalformed")
    (root / radio / "netdev:wifi2/stations/client").mkdir(parents=True)
    put("sys/kernel/debug/wed1/txinfo", "WED_CTRL 00000100\n0 WED_TX 0x00000000 1024 32 16")
    for i, name in enumerate(["soc", "mt7915_phy7", "mt7915_phy8"]):
        put(f"sys/class/hwmon/hwmon{i}/name", name)
        put(f"sys/class/hwmon/hwmon{i}/temp1_input", str(43000 + i))
    put("sys/module/mt7915e/parameters/wed_enable", "Y")
    put("sys/module/mt7915e/parameters/npu_enable", "N")
    put("proc/net/nf_conntrack", "ipv4 tcp packets=12 bytes=600 src=192.0.2.1 packets=8 bytes=400\n"
        "ipv6 udp packets=5 bytes=125 src=2001:db8::1 packets=7 bytes=175")
    status = get("status")
    assert status["temp_mc"] == 43000 and status["temperatures"][2]["temp_mc"] == 43002
    assert status["wed_enable"] and not status["npu_enable"] and status["wed0"] == 1
    assert status["filter_generation"] == 9 and status["wifi_peer_flows"] == 2
    assert status["conntrack"]["orig_bytes"] == 725 and status["conntrack"]["reply_bytes"] == 575
    data = get("telemetry")
    phy = data["radios"][0]
    assert phy["station_count"] == 1 and phy["netdevs"] == ["wifi2"] and "32" in phy["rx_queues"]
    rx = phy["npu_rx"]
    assert status["radios"][0]["npu_rx"] == rx
    assert status["wed_tx"] == data["wed_tx"]
    assert (rx["authorized"], rx["sleeping"], rx["ppe_learn"], rx["last_crsn"]) == (2, 1, 4294967298, 15)
    assert rx["band1_packets"] == 61 and rx["band1_consumer"] == 12
    assert data["wed_tx"][0]["dma_idx"] == 16 and data["ppe"]["tdma_uncounted"] == 1
    assert data["ratio"] is None and "hw_bytes" not in data["ppe"]
    assert "gdm2" not in get("status")["ethernet"]
    put("proc/device-tree/soc/ethernet@1fb50000/ethernet@2/ros-name", "pon1\0")
    assert get("status")["ethernet"]["gdm2"] == "pon1"
    put(ppe + "stats", "hw_bytes 8589934593\nhw_packets 4294967297\nbound_flows 4")
    counters = get("telemetry")["ppe"]
    assert counters["hw_bytes"] == 8589934593 and counters["hw_packets"] == 4294967297
    put("sys/class/ubi/ubi0/mtd_num", "3")
    for persist, ro, flags, expected in [(1, 0, "0xc00", False), (0, 0, "0xc00", True),
                                         (1, 1, "0xc00", True), (1, 0, "0x800", True), (1, 0, "bad", True)]:
        put("proc/cmdline", f"console=ttyS0 onutik.persist={persist} ros_ppe=1")
        put("sys/class/ubi/ubi0/ro_mode", str(ro))
        put("sys/class/mtd/mtd3/flags", flags)
        assert get("storage")["read_only"] == expected
        if expected:
            reply = subprocess.check_output([exe, "upgrade"], cwd=root)
            assert b"403 Forbidden" in reply and b"100 Continue" not in reply


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as folder:
        run(Path(folder))
    print("PASS Linux 7.4 PPE, dual controls, mt76, WED, hwmon, conntrack and flash guards")
