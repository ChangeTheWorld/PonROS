#!/usr/bin/env python3
"""Audit RAMBoot properties after phandle resolution by dtc."""
import re
import subprocess
import sys

tree = subprocess.check_output(
    ['dtc', '-q', '-I', 'dtb', '-O', 'dts', sys.argv[1]], text=True)
names = re.findall(r'^\s*ros-name\s*=\s*"([^"]+)";', tree, re.M)
if not names or len(names) != len(set(names)):
    sys.exit('Missing or duplicate ros-name')
handles = {int(h, 0) for h in re.findall(
    r'^\s*(?:linux,)?phandle = <(\w+)>;', tree, re.M)}
for prop in ('memory-region', 'nvmem-cells'):
    for value in re.findall(rf'^\s*{prop}\s*(=[^;]*);', tree, re.M):
        cells = re.fullmatch(r'=\s*<([^>]+)>', value)
        if not cells or any(int(h, 0) not in handles for h in cells[1].split()):
            sys.exit(f'Invalid {prop} {value}')
print('DTB ros-name:', ', '.join(sorted(names)))

if 'fiberhome,hg5585f-ct' in tree:
    def prop(node, name, kind='s'):
        return subprocess.check_output(
            ['fdtget', '-t', kind, sys.argv[1], node, name], text=True).strip()

    npu = '/soc/npu@1e900000'
    binary = '/reserved-memory/npu-binary@84000000'
    firmware = ' '.join(f'airoha/en7581_MT7916_npu_{part}.bin'
                        for part in ('rv32', 'data'))
    if (prop(npu, 'status') != 'okay' or
            prop(npu, 'firmware-name') != firmware or
            prop(npu, 'memory-region-names') != 'binary' or
            prop(npu, 'memory-region', 'x') != prop(binary, 'phandle', 'x') or
            prop(binary, 'reg', 'x') != '0 84000000 0 a00000' or
            prop(npu, 'airoha,npu-mt7916-rx', 'x')):
        sys.exit('Invalid HG5585F-CT NPU firmware or memory configuration')
    print('DTB MT7916 NPU enabled with 10 MiB binary region')
