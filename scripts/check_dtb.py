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
if re.search(r'^\s*nvmem-cells\s*[=;]', tree, re.M):
    sys.exit('RAMBoot requires a DTB without nvmem-cells')
handles = {int(h, 0) for h in re.findall(
    r'^\s*(?:linux,)?phandle = <(\w+)>;', tree, re.M)}
for value in re.findall(r'^\s*memory-region\s*([^;]*);', tree, re.M):
    cells = re.fullmatch(r'=\s*<([^>]+)>', value)
    if not cells or any(int(h, 0) not in handles for h in cells[1].split()):
        sys.exit(f'Invalid memory-region {value}')
print('DTB ros-name:', ', '.join(sorted(names)))
