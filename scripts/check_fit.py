#!/usr/bin/env python3
"""Verify the three FIT payloads and their stored CRC32 and SHA1 values."""
import hashlib
import lzma
from pathlib import Path
import subprocess
import sys
import zlib

image = Path(sys.argv[2])
max_image = int(sys.argv[4], 0) if len(sys.argv) > 4 else 0x1000000
if image.stat().st_size >= max_image:
    sys.exit(f'Kernel Image must be smaller than {max_image} bytes')
directory = Path(sys.argv[1])
fit = directory / (sys.argv[3] if len(sys.argv) > 3 else 'ramboot.itb')
components = [('kernel-1', 'Image.lzma'), ('initrd-1', 'initrd.cpio.xz'),
              ('fdt-1', 'board.dtb')]
for index, (node, filename) in enumerate(components):
    extracted = directory / (filename + '.extracted')
    subprocess.run(['dumpimage', '-T', 'flat_dt', '-p', str(index),
                    '-o', extracted, fit], check=True)
    data = extracted.read_bytes()
    if data != (directory / filename).read_bytes():
        sys.exit(f'{node}: payload mismatch')
    if index == 0 and lzma.decompress(data) != image.read_bytes():
        sys.exit('Decompressed kernel mismatch')
    digests = {'crc32': zlib.crc32(data).to_bytes(4, 'big'),
               'sha1': hashlib.sha1(data).digest()}
    for number, (algo, digest) in enumerate(digests.items(), 1):
        path = f'/images/{node}/hash-{number}'
        name = subprocess.check_output(['fdtget', fit, path, 'algo'], text=True).strip()
        raw = subprocess.check_output(['fdtget', '-t', 'bu', fit, path, 'value'])
        if name != algo or bytes(map(int, raw.split())) != digest:
            sys.exit(f'{path}: invalid {algo}')
        print(f'{node} {algo} {digest.hex()} OK')
