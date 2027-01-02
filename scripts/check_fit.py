#!/usr/bin/env python3
"""Verify the three FIT payloads and their stored CRC32 and SHA1 values."""
import argparse
import gzip
import hashlib
import lzma
from pathlib import Path
import subprocess
import sys
import zlib

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('directory', type=Path)
parser.add_argument('image', type=Path)
parser.add_argument('fit', nargs='?', default='ramboot.itb')
parser.add_argument('--platform', choices=('an7581', 'zx279133'), default='an7581')
parser.add_argument('--compression', choices=('lzma', 'gzip', 'none'), default='lzma')
args = parser.parse_args()
directory = args.directory
image = args.image
fit = directory / args.fit
if args.platform == 'an7581' and image.stat().st_size >= 0x1000000:
    sys.exit('AN7581 Image must be smaller than the 16 MiB bootm limit')
if args.platform == 'zx279133' and fit.name != 'ramboot.itb':
    size = fit.stat().st_size
    if size > 0x1000000:
        sys.exit(f'Kernel FIT ({size} bytes) exceeds the 16 MiB kernel partition')
    print(f'Kernel FIT: {size} / 16777216 bytes')


def expect(node, prop, value, kind='s'):
    actual = subprocess.check_output(['fdtget', '-t', kind, fit, node, prop], text=True).strip()
    if actual != value:
        sys.exit(f'{node}/{prop}: expected {value}, got {actual}')


expect('/configurations', 'default', 'config-1')
for key, node in [('kernel', 'kernel-1'), ('ramdisk', 'initrd-1'), ('fdt', 'fdt-1')]:
    expect('/configurations/config-1', key, node)
for key in ('load', 'entry'):
    expect('/images/kernel-1', key, '80200000' if args.platform == 'zx279133' else '8a080000', 'x')
kernel_payload = {'lzma': 'Image.lzma', 'gzip': 'Image.gz',
                  'none': 'Image'}[args.compression]
components = [('kernel-1', kernel_payload), ('initrd-1', 'initrd.cpio.xz'),
              ('fdt-1', 'board.dtb')]
for index, (node, filename) in enumerate(components):
    extracted = directory / (filename + '.extracted')
    subprocess.run(['dumpimage', '-T', 'flat_dt', '-p', str(index),
                    '-o', extracted, fit], check=True)
    data = extracted.read_bytes()
    if data != (directory / filename).read_bytes():
        sys.exit(f'{node}: payload mismatch')
    if index == 0:
        if args.compression == 'lzma':
            plain = lzma.decompress(data)
        elif args.compression == 'gzip':
            plain = gzip.decompress(data)
        else:
            plain = data
        if plain != image.read_bytes():
            sys.exit('Decompressed kernel mismatch')
    digests = {'crc32': zlib.crc32(data).to_bytes(4, 'big'),
               'sha1': hashlib.sha1(data).digest()}
    for number, (algo, digest) in enumerate(digests.items(), 1):
        path = f'/images/{node}/hash-{number}'
        expect(path, 'algo', algo)
        raw = subprocess.check_output(['fdtget', '-t', 'bu', fit, path, 'value'])
        if bytes(map(int, raw.split())) != digest:
            sys.exit(f'{path}: invalid {algo}')
        print(f'{node} {algo} {digest.hex()} OK')
