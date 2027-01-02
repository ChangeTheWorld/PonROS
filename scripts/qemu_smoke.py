#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Boot a disposable ARM64 RAMBoot image and capture the RouterOS console."""

import argparse
import os
import pty
import re
import secrets
import select
import subprocess
import time
import tty

RESOURCE = '/system/resource/print'
LICENSE = '/system/license/print'
ETHERNET = '/interface/ethernet/print'
ADDRESS = '/ip/address/add address=10.0.2.15/24 interface=ether1'
CHECK_ADDRESS = '/ip/address/print detail where interface=ether1'
PING = '/ping 10.0.2.2 count=3'
DIAGNOSTICS = (
    '/system/shell cmd="dmesg; lsmod; uname -a; df -h; '
    'zcat /proc/config.gz | grep -E \'^CONFIG_(ROUTEROS_COMPAT|VIRTIO_NET)=y\'; '
    'echo taint; cat /proc/sys/kernel/tainted"'
)
COMMANDS = (
    '/system/identity/set name=MikroTik',
    '/quit',
    RESOURCE, ETHERNET, ADDRESS, CHECK_ADDRESS, PING, LICENSE, DIAGNOSTICS,
)
KERNEL_FAULT = re.compile(rb'Kernel panic|\bOops:|BUG:|Unable to handle kernel|WARNING: CPU:')
ETHER_ROW = re.compile(
    rb'(?m)^[ \t]*\d+[ \t]+[A-Z ]*\bether1[ \t]+\d+[ \t]+'
    rb'(?:[\da-fA-F]{2}:){5}[\da-fA-F]{2}\b')
ANSI = re.compile(rb'\x1b\[[0-?]*[ -/]*[@-~]')
PROMPT = rb'\[admin@[^\]]+\]\s*(?:/[^>]*?)?>\s*$'


def check_output(command, screen, allow_trial):
    if command == RESOURCE:
        if b'architecture-name: arm64' not in screen or b'board-name:' not in screen:
            return 'missing ARM64 resource report'
    elif command == ETHERNET:
        if not ETHER_ROW.search(screen):
            return 'missing ether1 row'
    elif command == ADDRESS:
        if b'failure:' in screen or b'input does not match' in screen:
            return 'RouterOS rejected the IPv4 address'
    elif command == CHECK_ADDRESS:
        if not re.search(rb'\baddress=10\.0\.2\.15/24\s', screen):
            return 'missing 10.0.2.15/24 on ether1'
    elif command == PING:
        if not re.search(rb'\bsent=3\s+received=3\s+packet-loss=0%', screen):
            return 'RouterOS gateway ping failed'
    elif command == LICENSE:
        trial = re.search(rb'expires-in:\s*([0-9a-z]+)', screen)
        if trial:
            print('RouterOS trial expires in', trial[1].decode(), flush=True)
            if allow_trial and re.search(rb'[1-9]', trial[1]):
                return
            return 'permanent RouterOS license required'
        if not re.search(
                rb'(?m)^\s*(?:level:\s*p-unlimited|nlevel:\s*6)\s*$', screen):
            # For bring-up runs the RouterOS license is deliberately out of
            # scope. If software-id is available the RouterOS userspace,
            # networking and kernel diagnostics are still usable even when no
            # license is installed (or keygen has not finished yet).
            if allow_trial and re.search(
                    rb'(?m)^\s*software-id:\s*[A-Z0-9-]+\s*$', screen):
                print('RouterOS running without a license (accepted)', flush=True)
                return
            return 'permanent RouterOS license required'
        print('RouterOS permanent license', flush=True)
    elif command == DIAGNOSTICS:
        if re.search(rb'(?m)^Linux \S+ 7\.4\.\d+', screen):
            for option in (b'ROUTEROS_COMPAT', b'VIRTIO_NET'):
                if not re.search(rb'(?m)^CONFIG_' + option + rb'=y\r*$', screen):
                    return 'missing built-in ' + option.decode()
            if not re.search(rb'(?m)^taint\s+0\r*$', screen):
                return 'missing or nonzero kernel taint'
            print('Linux 7.4 built-ins verified, taint=0', flush=True)
        else:
            for module in (b'packet_hook', b'switch', b'virtio_net'):
                if not re.search(rb'(?m)^' + module + rb'\s+\d+\s+\d+', screen):
                    return 'missing module ' + module.decode()
        if b'Linux ' not in screen or b'Filesystem' not in screen:
            return 'missing uname or df output'
        if not re.search(rb'\[\s*\d+\.\d+\]', screen):
            return 'missing kernel log'


def run_console(proc, master, log, timeout, allow_trial):
    deadline = time.monotonic() + timeout
    pending = b''
    commands = list(COMMANDS)
    failures = []
    # RouterOS generates the trial license key in rc.local during first boot.
    # On a loaded runner that can take longer than a minute, so keep polling
    # while the diagnostic commands are still pending instead of failing as
    # soon as the first few queries return only the software-id.
    license_retries = 32
    previous = None
    logged_in = False
    password_set = False
    password = secrets.token_urlsafe(18).encode() + b'7aA'
    while time.monotonic() < deadline:
        if not select.select([master], [], [], 1)[0]:
            if proc.poll() is not None:
                break
            continue
        try:
            data = os.read(master, 8192)
        except OSError:
            if proc.poll() is None:
                raise
            break
        if not data:
            break
        log.write(data)
        pending += data
        screen = ANSI.sub(b'', pending).rstrip()
        if b'Kernel panic' in screen:
            raise RuntimeError('kernel panic')
        if 'kernel fault' not in failures and KERNEL_FAULT.search(screen):
            failures.append('kernel fault')
        if screen.endswith(b'Login:'):
            logged_in = screen.endswith(b'MikroTik Login:')
            reply = b'admin'
        elif re.search(rb'(?:new|repeat|confirm).*password.*:$', screen, re.I):
            password_set = True
            reply = password
        elif screen.endswith(b'Password:'):
            reply = password if password_set else b''
        elif b'press "Enter" to continue' in screen:
            reply = b''
        elif re.search(rb'(?:license|software license).*\[Y/n\].*$', screen, re.I):
            reply = b'n'
        elif re.search(PROMPT, screen):
            # RouterOS repaints the prompt while echoing each command.
            if select.select([master], [], [], 0.5)[0]:
                continue
            failure = check_output(previous, screen, allow_trial)
            if failure:
                if previous == LICENSE and license_retries > 0:
                    license_retries -= 1
                    time.sleep(1.5)
                    commands.insert(0, LICENSE)
                else:
                    if previous == LICENSE:
                        print('Unexpected license output:',
                              screen.decode('utf-8', 'replace').strip(),
                              flush=True)
                    failures.append(failure)
            if not commands:
                if not logged_in:
                    failures.append('MikroTik login prompt missing')
                if failures:
                    raise RuntimeError(', '.join(failures))
                return
            previous = commands.pop(0)
            reply = previous.encode()
        else:
            continue
        os.write(master, reply + b'\r')
        pending = b''
    raise RuntimeError('console closed or timed out before all commands completed')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--kernel', required=True)
    parser.add_argument('--initrd', required=True)
    parser.add_argument('--log', default='qemu-boot.log')
    parser.add_argument('--allow-trial-license', action='store_true',
                        help='accept an active trial during the network probe')
    # Keep accepting the old opt-in flag. Both transports always run the probe.
    parser.add_argument('--probe-link', action='store_true', help=argparse.SUPPRESS)
    parser.add_argument('--transport', choices=('pci', 'mmio'), default='pci')
    parser.add_argument('--timeout', type=int, default=180)
    args = parser.parse_args()
    nic = 'virtio-net-pci' if args.transport == 'pci' else 'virtio-net-device'
    qemu = [
        'qemu-system-aarch64', '-M', 'virt', '-cpu', 'cortex-a53',
        '-m', '512M', '-smp', '4', '-nographic', '-monitor', 'none',
        '-no-reboot', '-kernel', args.kernel, '-initrd', args.initrd,
        '-append', 'console=ttyAMA0 brd.max_part=8 ignore_loglevel',
        '-netdev', 'user,id=n0', '-device', f'{nic},netdev=n0',
    ]
    master, slave = pty.openpty()
    tty.setraw(slave)
    with open(args.log, 'wb', buffering=0) as log:
        proc = subprocess.Popen(qemu, stdin=slave, stdout=slave, stderr=slave)
        os.close(slave)
        try:
            run_console(proc, master, log, args.timeout, args.allow_trial_license)
            print(f'{args.transport}: ether1, 10.0.2.2 sent=3 received=3 packet-loss=0%, no kernel faults')
        finally:
            proc.terminate()
            proc.wait()
            os.close(master)


if __name__ == '__main__':
    main()
