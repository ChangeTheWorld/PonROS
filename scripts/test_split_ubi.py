#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Boot the G7715V5 initrds on QEMU virt with disposable block2mtd flash.

Build a test Image from qemu_ros_defconfig with MTD, MTD_BLOCK2MTD, MTD_BLOCK_RO,
MTD_CMDLINE_PARTS, MTD_UBI, MTD_UBI_BLOCK, UBIFS_FS and VIRTIO_BLK built in
and BLK_DEV_RAM_SIZE=98304.
The host needs mtd-utils, U-Boot tools, squashfs-tools and qemu-system-aarch64.
"""
import argparse
import os
from pathlib import Path
import select
import shutil
import subprocess
import tarfile
import tempfile
import time

from qemu_smoke import KERNEL_FAULT

PEB = 128 * 1024
LEB = PEB - 128  # block2mtd writesize 1, 64-byte EC and VID headers
DATA_BLOCKS = 64


def mtdparts(dtb):
    # Reproduce the FIT map on virt. A single writable mtd0 selects RouterOS NAND boot.
    table = '/soc/spi@10d0f000/flash@0/partitions'
    parts = []
    for child in subprocess.check_output(['fdtget', '-l', dtb, table], text=True).split():
        node = f'{table}/{child}'
        name = subprocess.check_output(['fdtget', dtb, node, 'label'], text=True).strip()
        reg = subprocess.check_output(['fdtget', '-t', 'u', dtb, node, 'reg'], text=True)
        offset, size = reg.split()
        props = subprocess.check_output(['fdtget', '-p', dtb, node], text=True).split()
        ro = 'ro' if 'read-only' in props else ''
        parts.append(f'{size}@{offset}({name}){ro}')
    return 'mtdparts=nand:' + ','.join(parts)


def make_flash(work, rootfs, seeded):
    # Give rootfs a nonzero ID and put rootfs_data first to exercise lookup by name.
    data = ''
    if seeded:
        store = work / 'overlay/onutik/rw/store'
        store.mkdir(parents=True)
        (store / 'fixture').write_text('saved state\n')
        subprocess.run(['mkfs.ubifs', '-m', '1', '-e', str(LEB), '-c', str(DATA_BLOCKS),
                        '-r', 'overlay', '-o', 'data.ubifs'], cwd=work, check=True)
        data = 'image=data.ubifs'
    root_blocks = 4 * ((rootfs.stat().st_size + 4 * LEB - 1) // (4 * LEB))
    (work / 'ubi.ini').write_text(f'''[rootfs_data]
mode=ubi
vol_id=0
vol_type=dynamic
vol_name=rootfs_data
vol_size={DATA_BLOCKS * LEB}
{data}
[rootfs]
mode=ubi
vol_id=3
vol_type=dynamic
vol_name=rootfs
vol_size={root_blocks * LEB}
image={rootfs.name}
''')
    subprocess.run(['ubinize', '-m', '1', '-p', str(PEB), '-o', 'flash.ubi', 'ubi.ini'],
                   cwd=work, check=True)
    with (work / 'nand.bin').open('wb') as flash:
        flash.seek(23 << 20)
        flash.write((work / 'kernel').read_bytes())
        flash.seek(39 << 20)
        flash.write((work / 'flash.ubi').read_bytes())
        while flash.tell() < (256 << 20):
            flash.write(b'\xff' * PEB)


def boot(work, kernel, case):
    mode = 'ramboot' if case == 'ramboot' else 'split'
    cmd = ['qemu-system-aarch64', '-M', 'virt', '-cpu', 'cortex-a53', '-m', '512M',
           '-smp', '2', '-nographic', '-monitor', 'none', '-nic', 'none', '-no-reboot',
           '-kernel', kernel, '-initrd', mode + '.xz',
           '-drive', 'if=none,id=nand,format=raw,file=nand.bin',
           '-device', 'virtio-blk-device,drive=nand']
    dtb = work / (mode + '.dtb')
    fit_args = subprocess.check_output(['fdtget', dtb, '/chosen', 'zxic,bootargs'], text=True)
    args = ' '.join(arg for arg in fit_args.split() if not arg.startswith('earlycon='))
    args += f' ignore_loglevel block2mtd.block2mtd=/dev/vda,{PEB},nand {mtdparts(dtb)} ubi.mtd=ubi'
    if case == 'saved':
        args += ' ubi.block=0,rootfs'

    output = bytearray()
    proc = subprocess.Popen([*cmd, '-append', args], cwd=work, stdin=subprocess.DEVNULL,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    try:
        deadline = time.monotonic() + 90
        while time.monotonic() < deadline:
            if not select.select([proc.stdout], [], [], 1)[0]:
                continue
            chunk = os.read(proc.stdout.fileno(), 8192)
            if not chunk:
                break
            output.extend(chunk)
            if case == 'missing' and b'ubiblock0_3: released' in output:
                break
            if b'Login:' in output or b'Kernel panic' in output:
                break
    finally:
        proc.terminate()
        proc.wait()

    log = output.decode(errors='replace')
    for line in log.splitlines():
        if any(tag in line for tag in ('ros-preinit:', 'ubiblock0_', 'attached mtd7', 'Login:')):
            print(line)
    required = ['of 98304 KiB), chaining /init.ros', 'Login:']
    forbidden = ['using RAMBoot', 'unmount failed', 'removal failed']
    loaded = 'loaded disk from ubi0:rootfs, SquashFS unmounted'
    released = 'ubiblock0_3: released'
    if case == 'missing':
        required = ['ubi0:rootfs missing /ros_disk.img', released]
        forbidden += [loaded, 'chaining /init.ros']
    elif case == 'ramboot':
        required.append('MTD device 7 is write-protected')
        forbidden += ['ubi0:rootfs', 'persistent boot']
    elif case == 'saved':
        required += [loaded, 'hydrated 1 files from ubi0:rootfs_data', 'created from ubi0:3(rootfs)']
        forbidden.append(released)
    else:
        required += [loaded, released, 'first persistent boot (defconf active)']
    required.append('attached mtd7 (name "ubi", size 217 MiB)')
    if (any(s not in log for s in required) or any(s in log for s in forbidden) or
            KERNEL_FAULT.search(output.split(b'ubi0:rootfs missing /ros_disk.img')[0])):
        raise RuntimeError(f'{case} failed:\n{log[-4000:]}')
    print(f'PASS {case}', flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--kernel', type=Path, required=True, help='QEMU virt test Image')
    parser.add_argument('--sysupgrade', type=Path, required=True)
    parser.add_argument('--ramboot', type=Path, required=True)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        with tarfile.open(args.sysupgrade, 'r:') as archive:
            for name in ('kernel', 'root'):
                with archive.extractfile(f'sysupgrade-zte_g7715v5/{name}') as src, \
                        (work / name).open('wb') as dest:
                    shutil.copyfileobj(src, dest)
        for fit, mode in ((work / 'kernel', 'split'), (args.ramboot, 'ramboot')):
            for index, ext in (('1', 'xz'), ('2', 'dtb')):
                subprocess.run(['dumpimage', '-T', 'flat_dt', '-p', index, '-o',
                                work / f'{mode}.{ext}', fit], stdout=subprocess.DEVNULL, check=True)
        for case in ('first', 'saved', 'missing'):
            rootfs = work / 'root'
            if case == 'missing':
                rootfs = work / 'empty.sqfs'
                (work / 'empty').mkdir()
                subprocess.run(['mksquashfs', work / 'empty', rootfs, '-comp', 'xz', '-noappend'],
                               stdout=subprocess.DEVNULL, check=True)
            make_flash(work, rootfs, case == 'saved')
            boot(work, args.kernel.resolve(), case)
        # Boot RAMBoot over the last (empty) rootfs to check that the embedded copy wins.
        boot(work, args.kernel.resolve(), 'ramboot')


if __name__ == '__main__':
    main()
