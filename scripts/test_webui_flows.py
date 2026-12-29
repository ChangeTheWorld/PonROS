#!/usr/bin/env python3
"""Compile the real PPE parser and JSON emitter against synthetic debugfs rows."""
import json
from pathlib import Path
import subprocess
import tempfile

SRC = Path(__file__).resolve().parents[1] / "target/linux/airoha/webui/src"
HARNESS = r"""
#include "rest.c"
#include "flows.c"

int main(void) {
    leases[nleases++] = (struct record){.ip="192.0.2.1", .mac="02:00:00:00:00:AA", .name="Desk"};
    arp[narp++] = (struct record){.ip="192.0.2.2", .mac="02:00:00:00:00:aa"};
    neighbors[nneighbors++] = (struct record){.ip="2001:db8::2", .mac="02:00:00:00:00:bb"};
    char line[768];
    uint32_t ms = 0;
    while (fgets(line, sizeof(line), stdin)) {
        struct flow f = {0};
        ms += 1000;
        if (parse_flow(line, &f, ms))
            emit(stdout, &f);
        else
            fputs("null", stdout);
        putchar('\n');
    }
}
"""
a, b = "02:00:00:00:00:aa", "02:00:00:00:00:bb"
wired = (f"000af BND     L2B eth={a}->{b} etype=8004 data=00000000 vlan=0,0 "
         "ib1=24000000 ib2=00000022 packets=0 bytes=0 wifi=0")
wed = (f"000b0 BND     L2B eth={a}->{b} etype=0a83 data=00000000 vlan=123,0 "
       "ib1=24000000 ib2=00000063 packets=13 bytes=4294967297 wifi=1")
v4 = wired.replace("L2B", "IPv4 5T orig=192.0.2.1:80->192.0.2.2:90 new=192.0.2.3:80->192.0.2.2:90")
v6 = wired.replace("L2B", "IPv6 5T orig=20010db8000000000000000000000001:80->20010db8000000000000000000000002:90")
peer = (v6.replace("2400", "2a00").replace("00000022", "00000062").replace("8004", "0a83")
        + " rx_wlan=1 l2=1 wifi_peer=1 accounted=0 bind_id=41")
bridge = (v4.replace("2400", "2000").replace("192.0.2.3", "192.0.2.1")
          + " rx_wlan=0 l2=1 wifi_peer=0 accounted=1 bind_id=42")
rows = [
    wired, wed, wed.replace("4294967297", "4294967397"),
    wed.replace("123,0", "124,0").replace("4294967297", "4294967497"),
    wired.replace(b, "02:00:00:00:00:cc").replace("BND", "UNB").replace("2400", "1400"),
    v4.replace("2400", "2000"), v6.replace("2400", "2a00"),
    peer, bridge, bridge.replace("bytes=0", "bytes=100"),
    bridge.replace("bytes=0", "bytes=200").replace("bind_id=42", "bind_id=43"),
    wired.replace(a, "aa"), wired.replace("0,0", "0"), wired.replace("2400", "2000"),
    wired.replace("BND", "UNB"), wired.split(" bytes=")[0],
]
with tempfile.TemporaryDirectory() as folder:
    exe = Path(folder) / "flows"
    subprocess.run(["cc", "-std=gnu99", "-Wall", "-Wextra", "-Werror", "-pthread",
                    "-I", SRC, "-x", "c", "-", "-o", exe], input=HARNESS, text=True, check=True)
    output = subprocess.check_output([exe], input="\n".join(rows), text=True)
lan, wifi, updated, moved, unknown, ipv4, ipv6, radio, lan4, rate, recycled, *bad = map(json.loads, output.splitlines())
assert lan["family"] == lan["proto"] == "L2B" and lan["slot"] == 175
assert (lan["src_mac"], lan["dst_mac"], lan["src_hostname"]) == (a, b, "Desk")
assert (lan["src"], lan["dst"], lan["egress"]) == ("192.0.2.2", "2001:db8::2", "ether2")
assert unknown["dst"] == unknown["dst_mac"] and "0.0.0.0" not in output
assert wifi["wifi"] and wifi["wcid"] == 42 and wifi["egress"] == "Wi-Fi 5G (WCID 42)"
assert (wifi["vlan"], wifi["packets"], wifi["bytes"]) == ([123, 0], 13, 4294967297)
assert updated["rate_bps"] == 800 and moved["rate_bps"] == 0
assert ipv4["family"] == "IPv4" and ipv4["nat"].startswith("192.0.2.3:80")
assert ipv6["family"] == "IPv6" and ipv6["dst"] == "[2001:db8::2]:90"
assert radio["wifi_peer"] and radio["rx_wlan"] and radio["wifi"] and radio["l2"]
assert radio["family"] == "IPv6" and radio["egress"] == "Wi-Fi 5G (WCID 42)"
assert not radio["accounted"] and radio["bytes"] is None and radio["rate_bps"] is None
assert lan4["l2"] and not lan4["wifi"] and not lan4["nat"] and lan4["family"] == "IPv4"
assert rate["rate_bps"] == 800 and recycled["rate_bps"] == 0
assert bad == [None] * 5
print("PASS L2B wired/WED, ARP/DHCP/IPv6/MAC fallback, VLAN rates, IPv4 NAT, IPv6, malformed rows")
