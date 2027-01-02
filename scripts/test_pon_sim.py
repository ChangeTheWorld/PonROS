#!/usr/bin/env python3
"""Run inside ponwrt after building the airoha profile."""
import base64
import json
import os
import platform
import socket
import subprocess
import time
from http.client import HTTPConnection
from pathlib import Path

BUILD = Path(os.getenv("PON_BUILD_DIR", "/workdir/onutik-build/airoha/an7581/fiberhome_hg5585f-ct"))
CONF = Path("/tmp/test-pon.conf")
VLANS = Path("/tmp/test-pon-vlans.json")
ENV = dict(os.environ, PON_SIM="1", PON_SIM_AUTH="admin:test",
           PON_CONF_PATH=str(CONF), PON_SIM_VLANS_PATH=str(VLANS))
PORT = 18088


def start():
    proc = subprocess.Popen([BUILD / "webui/npu-webui-d", "-p", str(PORT)], env=ENV)
    for _ in range(100):
        assert proc.poll() is None
        try:
            with socket.create_connection(("127.0.0.1", PORT)):
                return proc
        except ConnectionRefusedError:
            time.sleep(0.03)
    proc.terminate()
    raise TimeoutError("daemon startup")


def api(path, data=None, code=200, auth="admin:test", origin="http://127.0.0.1", method=None):
    conn = HTTPConnection("127.0.0.1", PORT, timeout=5)
    headers = {"Origin": origin, "Content-Type": "application/json"}
    if auth:
        headers["Authorization"] = "Basic " + base64.b64encode(auth.encode()).decode()
    conn.request(method or ("POST" if data is not None else "GET"), "/api/pon/" + path,
                 json.dumps(data) if data is not None else None, headers)
    reply = conn.getresponse()
    body = reply.read()
    conn.close()
    assert reply.status == code, (path, data, reply.status, body)
    return json.loads(body) if body else None


def check_agent(protocol):
    agent = BUILD / "pon/bin/airoha-pond"
    args = ["--config", str(CONF), "--line", "line0", "--socket", "/tmp/test-pond.sock"]
    parsed = subprocess.check_output([agent, "check", *args], text=True)
    assert protocol in parsed
    if protocol == "OMCI":
        assert "OMCC version: 0xb4" in parsed
    with socket.socket(socket.AF_UNIX) as server:
        path = Path(args[-1])
        server.bind(str(path))
        try:
            server.listen()
            server.settimeout(3)
            for cmd in ["status", "datapath", "events"]:
                with subprocess.Popen([agent, cmd, *args], stdout=subprocess.PIPE) as proc:
                    client, _ = server.accept()
                    with client, client.makefile("rb") as requests:
                        client.settimeout(3)
                        expected = cmd.upper() + (" 1 0" if cmd == "events" else " 1")
                        assert requests.readline(64).decode() == expected + "\n"
                        client.sendall(b'{"test":true}\n')
                    assert json.loads(proc.communicate(timeout=3)[0]) == {"test": True}
        finally:
            path.unlink()


def main():
    assert platform.machine() == "aarch64"
    for binary in ["ponctl", "airoha-pond"]:
        assert b"Usage" in subprocess.check_output([BUILD / "pon/bin" / binary, "--help"])
    assert not CONF.exists() and not VLANS.exists(), "test paths in use"
    proc = start()
    try:
        for path in ["config", "action", "vlans"]:
            api(path, {}, 401, auth=None)
            api(path, {}, 401, auth="admin:wrong")
            api(path, {}, 403, origin="https://127.0.0.1.example.com")
        api("vlans", method="OPTIONS", code=204)
        status = api("status")
        assert status["sim_mode"] and status["line"]["state"] == "Disabled"
        assert status["optical"]["tx_power_dbm"] is None
        print("PASS Basic auth, same-host CORS, preflight and disabled startup")
        cfg = api("config")
        for section, key, bad in [
            ("xpon", "mode", "gpon"), ("xpon", "serial_number", "vend12345678"),
            ("xpon", "registration_id", "text:" + "x"*37), ("xpon", "registration_id", "hex:g"),
            ("omci", "omcc_version", "0xb5"), ("omci", "loid", "x'y"),
            ("omci", "loid_password", "x\nconfig"), ("oam", "ctc_oui", "fff"),
            ("oam", "chipset_id", "zz"), ("oam", "ge_ports", 17)
        ]:
            api("config", {section: {key: bad}}, 400)
        assert api("config") == cfg
        cfg["xpon"].update(mode="xgpon", serial_number="VEND12345678", registration_id="text:sample")
        cfg["omci"].update(loid="line-test", loid_password="sample", omcc_version="0xb4")
        assert api("config", cfg) == cfg
        check_agent("OMCI")
        print("PASS config validation, UCI round trip, CLI help, OMCI and control socket")
        for vid in [0, 4095, 1.5, "100"]:
            api("vlans", {"vlan_id": vid}, 400)
        api("vlans", {"vlan_id": 100})
        api("vlans", {"vlan_id": 100}, 409)
        rows = api("vlans")
        assert rows["parent"] == "pon1"
        row, = rows["vlans"]
        assert row["name"] == "pon1.100" and row["vlan_id"] == 100
        proc.terminate()
        proc.wait()
        proc = start()
        assert api("config") == cfg and api("vlans") == rows
        status = api("status")
        assert status["line"]["onu_id"] == 17 and status["agent"]["synced"]
        assert status["datapath"]["gems"][0]["vlan"] == 100
        api("vlans?id=*FFFF", method="DELETE", code=404)
        api("vlans?id=" + row["id"], method="DELETE")
        assert not api("vlans")["vlans"]
        print("PASS VLAN 100 create/list/GEM/delete, duplicate rejection and restart persistence")
        for mode in ["epon-10g-1g", "epon-10g-10g", "xgspon", "xgpon"]:
            api("config", {"xpon": {"mode": mode}})
            status = api("status")
            assert status["line"]["mode"] == mode
            if mode.startswith("epon"):
                assert status["line"]["llid"] == 258 and status["agent"]["protocol"] == "oam"
                check_agent("OAM")
        for name, state in [("o5_online", "O5"), ("los_alarm", "O1"), ("o2_ranging", "O3"),
                            ("epon_registered", "MPCP Registered"), ("disabled", "Disabled")]:
            api("action", {"action": "sim_scenario", "scenario": name})
            status = api("status")
            assert status["line"]["state"] == state
            if name == "los_alarm":
                assert not status["line"]["optical_signal"] and status["optical"]["rx_power_dbm"] == -40
        for cmd in ["retrain", "restart_agent"]:
            api("action", {"action": cmd})
        diag = api("diagnostics")
        assert diag["events"] and diag["hardware"]["bosa_calibration_ok"] and "gems" in diag["datapath"]
        api("action", {"action": "clear_events"})
        assert api("diagnostics")["events"] == []
        print("PASS four modes, OAM parser, five scenarios, diagnostics and all actions")
    finally:
        proc.terminate()
        proc.wait()
        CONF.unlink(missing_ok=True)
        VLANS.unlink(missing_ok=True)


if __name__ == "__main__":
    main()
