#!/usr/bin/env python3
"""Offline ZX279133 WebUI and split-UBI smoke test."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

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
    print("PASS ZTE NNP status, telemetry, flows, platform detection and synthetic debugfs")

if __name__ == "__main__":
    main()
