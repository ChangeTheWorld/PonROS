#!/usr/bin/env python3
"""Append OpenWrt fwimage_header, JSON and fwimage_trailer to a firmware image."""
import argparse
import json
from pathlib import Path
import struct
import zlib


def devices(value):
    # Device tree compatibles themselves contain a comma.
    fields = value.replace(',', ' ').split()
    if not fields or len(fields) % 2:
        raise argparse.ArgumentTypeError('expected vendor,model pairs')
    return [f'{vendor},{model}' for vendor, model in zip(fields[::2], fields[1::2])]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image', type=Path)
    parser.add_argument('--board', required=True)
    parser.add_argument('--supported-devices', required=True, type=devices)
    parser.add_argument('--compat-version', default='1.1')
    parser.add_argument('--compat-message', default='')
    parser.add_argument('--dist', default='PonROS')
    parser.add_argument('--version', required=True)
    parser.add_argument('--target', required=True)
    args = parser.parse_args()
    info = dict(metadata_version='1.1', compat_version=args.compat_version,
                compat_message=args.compat_message, supported_devices=args.supported_devices,
                version=dict(dist=args.dist, version=args.version, revision=args.version,
                             target=args.target, board=args.board))
    if args.compat_version != '1.0':
        info['new_supported_devices'] = args.supported_devices
        info['supported_devices'] = [
            f'Image version mismatch: image {args.compat_version}, device 1.0. {args.compat_message}']
    payload = bytes(8) + (json.dumps(info) + '\n').encode()
    if len(payload) > 30 * 1024 + 8:
        parser.error('fwtool metadata too large')
    with args.image.open('r+b') as image:
        crc = 0
        while chunk := image.read(1024 * 1024):
            crc = zlib.crc32(chunk, crc)
        # fwtool stores the running CRC before the final XOR.
        crc = zlib.crc32(payload, crc) ^ 0xffffffff
        image.write(payload + struct.pack('>4sIB3xI', b'FWx0', crc, 1, len(payload) + 16))


if __name__ == '__main__':
    main()
