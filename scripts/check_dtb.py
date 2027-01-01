#!/usr/bin/env python3
"""Audit the resolved board tree, flash protections and RouterOS port assignments."""
import argparse
import re
import subprocess
import sys
from functools import lru_cache

# External PHY (address, ID, reset GPIO), calibration and serial offsets.
GPY = (7, '67c9.de10', 34)
AIR = (15, '03a2.a411', 31)
G7715V5 = 'zte,g7715v5'
AN7581 = {
    'fiberhome,hg5585f-ct': (GPY, 0, 0x2010),
    'fiberhome,hg5585f-cu': (None, 0, 0x2010),
    'znxt,zn515xg-d': (AIR, 0x1c0400, 0x141063),
    'h3c,hm2004-du': (AIR, 0x2000, 0x60),
}
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('dtb')
parser.add_argument('--mode', choices=('raw', 'ramboot', 'sysupgrade'))
parser.add_argument('--board', choices=(*AN7581, G7715V5))
args = parser.parse_args()


def require(condition, message):
    if not condition:
        sys.exit(message)


def fdt(*options):
    return subprocess.check_output(['fdtget', *options], text=True).strip()


@lru_cache(None)
def prop(node, name, kind='s'):
    return fdt('-t', kind, args.dtb, node, name)


def expect(node, name, value, kind='s'):
    actual = prop(node, name, kind)
    require(actual == value, f'{node}/{name}: expected {value!r}, got {actual!r}')


def has(node, name):
    return name in fdt('-p', args.dtb, node).split()


def active(node, enabled=True):
    status = fdt('-d', 'okay', args.dtb, node, 'status')
    require(status == ('okay' if enabled else 'disabled'), f'{node}: status {status}')


def handles_for(*nodes):
    return ' '.join(prop(node, 'phandle', 'x') for node in nodes)


def check_g7715v5(mode, boot):
    expect('/', 'compatible', 'zte,g7715v5 zte,zxhn-g7715v5 zte,zx279133-g7715v5 zte,zx279133')
    for arg in ('brd.max_part=8', 'rdinit=/init'):
        require(arg in boot, f'Missing {arg}')
    if mode != 'raw' or has('/chosen', 'zxic,bootargs'):
        expect('/chosen', 'zxic,bootargs', prop('/chosen', 'bootargs'))

    # linux,ubi triggers the kernel's MTD notifier. The split initrd selects rootfs by name.
    require(not any(arg.startswith('ubi.mtd=') for arg in boot), 'Duplicate UBI attachment')
    controller = '/soc/spi@10d0f000'
    flash = controller + '/flash@0'
    table = flash + '/partitions'
    active(controller)
    active(flash)
    expect(flash, 'compatible', 'spi-nand')
    expect(flash, 'partitions-only', '', 'x')
    expect(table, 'compatible', 'fixed-partitions')
    layout = [('u-boot', 3), ('others', 2), ('parameter_tags', 2), ('wlan', 2),
              ('usercfg', 8), ('middle', 6), ('kernel', 16), ('ubi', 217)]
    children = fdt('-l', args.dtb, table).split()
    require(len(children) == len(layout), f'Unexpected partition list {children}')
    offset = 0
    for index, (label, mib) in enumerate(layout):
        size = mib << 20
        require(children[index] == f'partition@{offset:x}', f'Wrong mtd{index} offset')
        node = f'{table}/{children[index]}'
        active(node)
        expect(node, 'label', label)
        expect(node, 'reg', f'{offset:x} {size:x}', 'x')
        readonly = index < 6 or mode == 'ramboot'
        require(has(node, 'read-only') == readonly, f'Invalid {mode} mtd{index} ({label}) protection')
        if label == 'ubi':
            expect(node, 'compatible', 'linux,ubi')
        offset += size
    print(mode, 'mtd0..5 read-only, kernel 16 MiB + UBI 217 MiB',
          'read-only' if mode == 'ramboot' else 'writable')

    eth = '/soc/ethernet@19000000'
    mdio = '/soc/mdio@14f01000'
    companion = '/soc/spi@14f05000/ethernet-switch@0'
    for node in (eth, mdio, companion, eth + '/pon', '/soc/usb@15008000', '/soc/usb@15010000'):
        active(node)
    expect(eth, 'label', 'lan1')
    expect(eth, 'ros-name', 'ether1')
    expect(eth, 'phy-mode', '10gbase-r')
    expect(companion, 'phy-mode', '2500base-x')
    expect(companion, 'phy-handle', handles_for(mdio + '/ethernet-phy@1'), 'x')
    active(companion + '/ports/port@2', False)
    for port, lan in enumerate((4, 3, 2), 1):
        node = f'{eth}/ge-ports/port@{port}'
        active(node)
        expect(node, 'label', f'lan{lan}')
        expect(node, 'ros-name', f'ether{lan}')
        expect(node, 'phy-mode', 'gmii')
        expect(node, 'phy-handle', handles_for(f'{mdio}/ethernet-phy@{10 + port:x}'), 'x')
    expect(eth + '/pon', 'ros-name', 'pon1')
    print(G7715V5, 'ether1 (2500BASE-X), ether2..4 (GE), pon1 and USB OK, FTTR disabled')


board = prop('/', 'compatible').split()[0]
require(board in (*AN7581, G7715V5) and args.board in (None, board), f'Unexpected board {board}')
boot = prop('/chosen', 'bootargs').split()
flags = [arg for arg in boot if arg.startswith('ponros.persist=')]
modes = {'raw': [], 'ramboot': ['ponros.persist=0'], 'sysupgrade': ['ponros.persist=1']}
mode = args.mode or next((k for k, v in modes.items() if flags == v), None)
require(mode and flags == modes[mode], 'Invalid ponros.persist bootarg')
if board == G7715V5:
    check_g7715v5(mode, boot)
    sys.exit(0)

phy, cal_offset, serial_offset = AN7581[board]
spi = phy == AIR
zn = board == 'znxt,zn515xg-d'
tree = subprocess.check_output(['dtc', '-q', '-I', 'dtb', '-O', 'dts', args.dtb], text=True)
names = re.findall(r'^\s*ros-name\s*=\s*"([^"]+)";', tree, re.M)
port_names = ['ether1', 'ether2', 'ether3', 'ether4', 'pon1']
require(not any(has('/aliases', a) for a in ('ethernet0', 'ethernet1')), 'Ethernet aliases')
require('fmcs' not in tree and 'fttr0' not in tree, 'Unexpected FTTR wiring')

# dtc prints one node per block. Associate each handle with its own argument count.
handles = {}
stack = []
for line in tree.splitlines():
    line = line.strip()
    if line.endswith('{'):
        stack.append({})
    elif line == '};':
        node = stack.pop()
        if 'phandle' in node:
            handles[node['phandle']] = node.get('#nvmem-cell-cells', 0)
    elif match := re.fullmatch(r'(?:linux,)?(phandle|#nvmem-cell-cells) = <(\w+)>;', line):
        stack[-1][match[1]] = int(match[2], 0)
for key, value in re.findall(r'^\s*(memory-region|nvmem-cells) = ([^;]+);', tree, re.M):
    require(re.fullmatch(r'<[\w ]+>', value), f'Malformed {key}: {value}')
    words = [int(x, 0) for x in value[1:-1].split()]
    index = 0
    while index < len(words):
        handle = words[index]
        require(handle in handles, f'Bad {key} handle {handle}')
        count = handles[handle] if key == 'nvmem-cells' else 0
        index += 1 + count
        require(count <= 1 and index <= len(words), f'Invalid arguments in {key}: {value}')

npu = '/soc/npu@1e900000'
binary = '/reserved-memory/npu-binary@84000000'
pkt = '/reserved-memory/npu-pkt@94000000'
ba = '/reserved-memory/npu-ba@95000000'
wifi = '/soc/pcie@1fc20000/pcie@0,0/wifi@0,0'
eth = '/soc/ethernet@1fb50000'

# RouterOS opens /sys/class/leds/<DT child name> and reads ros-* from that child.
# The LED service filters power-led and usb-prefixed names. portN is USB N.
leds = {'pwr-led': 17 if spi else 13, 'wlan-led': 15, 'port2-led': 34 if spi else 8}
if zn:
    leds.update({'port1-led': 35, 'phone-led': 24})
elif not spi:
    leds.update({'port1-led': 6, 'phone-led': 0})
    leds.update({f'ether{i}-led': 42 + i for i in range(1, 5)})
pon_leds = {'pon-registration': 18 if spi else 14, 'pon-los': 19 if spi else 16,
            'pon-online': 20 if spi else 5}
require(sorted(names) == sorted(port_names + list(leds)), f'Invalid ros-name set {names}')
expect('/leds', 'compatible', 'gpio-leds')
expect('/leds/pwr-led', 'default-state', 'on')
pins = handles_for('/soc/system-controller@1fbf0200/pinctrl')
for name, gpio in {**leds, **pon_leds}.items():
    node = '/leds/' + name
    active(node)
    expect(node, 'gpios', f'{pins} {gpio:x} 1', 'x')
    if has(node, 'label'):
        expect(node, 'label', name)
    if name in pon_leds:
        expect(node, 'linux,default-trigger', name.replace('pon-', 'pon1-'))
        require(not has(node, 'ros-trigger'), f'{node} conflicts with the PON trigger')
        continue
    expect(node, 'ros-name', name)
    if name.startswith('ether'):
        expect(node, 'ros-trigger', 'iface-act')
        expect(node, 'ros-iface', name.split('-')[0])
    elif name == 'pwr-led':
        expect(node, 'ros-trigger', 'on')
    else:
        require(not has(node, 'ros-trigger'), f'{node} must be available for custom actions')
print(board, 'RouterOS LEDs OK:', ', '.join(sorted(leds)))

# Controller 0 shares its SuperSpeed lane with the HM2004-DU FPGA.
# Controller 1 is USB2-only on all supported boards.
for index, (mac, transceiver, irq) in enumerate((
        (0x1fab0000, 0x1fac0000, 33), (0x1fad0000, 0x1fae0000, 150))):
    host = f'/soc/usb@{mac:x}'
    provider = f'/soc/phy@{transceiver:x}'
    superspeed = index == 0
    enabled = not superspeed or board != 'h3c,hm2004-du'
    active(host, enabled)
    active(provider, enabled)
    expect(host, 'compatible', 'airoha,an7581-xhci mediatek,mtk-xhci')
    expect(host, 'reg-names', 'mac ippc')
    expect(host, 'reg', f'0 {mac:x} 0 3e00 0 {mac + 0x3e00:x} 0 100', 'x')
    expect(host, 'interrupts', f'0 {irq} 4', 'u')
    expect(host, 'vusb33-supply', handles_for('/regulator-usb-3v3'), 'x')
    expect(host, 'vbus-supply', handles_for('/regulator-usb-vbus'), 'x')
    expect(provider, 'compatible', 'airoha,an7581-usb-phy')
    expect(provider, 'reg', f'0 {transceiver:x} 0 10000', 'x')
    expect(provider, '#phy-cells', '1', 'u')
    expect(provider, 'airoha,usb2-monitor-clk-sel', str(index + 1), 'u')
    handle = handles_for(provider)
    if superspeed:
        expect(host, 'phys', f'{handle} 3 {handle} 4', 'x')
        require(not has(host, 'mediatek,u3p-dis-msk'), 'Unexpected USB0 port mask')
        expect(provider, 'airoha,scu', handles_for('/soc/clock-controller@1fb00000'), 'x')
        expect(provider, 'airoha,serdes-port', '2', 'u')
    else:
        expect(host, 'phys', f'{handle} 3', 'x')
        expect(host, 'mediatek,u3p-dis-msk', '1', 'u')
        require(not has(provider, 'airoha,serdes-port'), 'USB1 must leave the SerDes free')
print(board, 'USB hosts and PHYs OK')

firmware = ' '.join(f'airoha/en7581_MT7916_npu_{part}.bin'
                    for part in ('rv32', 'data'))
if (prop(npu, 'status') != 'okay' or
        prop(npu, 'firmware-name') != firmware or
        prop(npu, 'memory-region-names') != 'firmware pkt ba' or
        prop(npu, 'memory-region', 'x') != handles_for(binary, pkt, ba) or
        prop(pkt, 'reg', 'x') != '0 94000000 0 1000000' or
        prop(ba, 'reg', 'x') != '0 95000000 0 200000' or
        any(prop(node, 'no-map', 'x') for node in (pkt, ba)) or
        prop(wifi, 'airoha,npu', 'x') != handles_for(npu) or
        prop(wifi, 'airoha,eth', 'x') != handles_for(eth) or
        prop(eth, 'airoha,wed', 'x') != handles_for(
            '/soc/wed@1fa02000', '/soc/wed@1fa03000') or
        prop(binary, 'reg', 'x') != '0 84000000 0 a00000' or
        prop(npu, 'airoha,npu-mt7916-rx', 'x')):
    sys.exit('Invalid NPU firmware or memory configuration')
print('DTB MT7916 NPU enabled with binary, pkt, ba and PCIe1 WED links')


switch = '/soc/switch@1fb58000'
mdio = switch + '/mdio'
gdm1, gdm2, gdm4 = [eth + '/ethernet@' + i for i in '124']
for path in (eth, switch, gdm1, '/soc/pcie@1fc00000', '/soc/pcie@1fc20000', wifi):
    active(path)
active(gdm4, bool(phy))
if phy:
    address, phy_id, reset = phy
    external = f'{mdio}/ethernet-phy@{address:x}'
    active(external)
    expect(external, 'compatible', 'ethernet-phy-id' + phy_id)
    expect(external, 'reg', str(address), 'u')
    require(prop(external, 'reset-gpios', 'u').split()[1:] == [str(reset), '1'], 'PHY reset')
    expect(gdm4, 'phy-handle', handles_for(external), 'x')
    expect(gdm4, 'phy-mode', '2500base-x')
    expect(gdm4, 'ros-name', 'ether1')
ports = [f'{switch}/ports/port@{i}' for i in range(1, 5)]
for i, port in enumerate(ports, 1):
    enabled = i > 1 or not phy
    internal = f'{mdio}/ethernet-phy@{8+i:x}'
    active(port, enabled)
    active(internal, enabled)
    expect(port, 'phy-handle', handles_for(internal), 'x')
    expect(internal, 'reg', str(8+i), 'u')
    if enabled:
        expect(port, 'ros-name', f'ether{i}')
print(board, 'ports OK:', ', '.join(port_names))

pnand = '/soc/nand-controller@1fa11000'
snfi = '/soc/spi@1fa10000'
active(snfi, spi)
active(pnand, not spi)
nand = (snfi if spi else pnand) + '/nand@0'
if spi:
    expect(nand, 'compatible', 'esmt,f50l2g41xa spi-nand' if zn else 'spi-nand')
    expect(nand, 'nand-ecc-engine', handles_for(nand), 'x')
bl2 = nand + '/partitions/partition@0'
ubi = nand + '/partitions/partition@20000'
factory = ubi + '/volumes/ubi-volume-factory'
expect(bl2, 'label', 'bl2')
expect(bl2, 'reg', '0 20000', 'x')
expect(bl2, 'read-only', '', 'x')
expect(ubi, 'label', 'ubi')
expect(ubi, 'reg', '20000 0', 'x')
expect(factory, 'volname', 'factory')
require('ubi.mtd=ubi' in boot, 'Invalid UBI bootargs')
if mode != 'raw':
    for arg in ('ros_ppe=1', 'nf_conntrack.acct=1', 'mt7915e.wed_enable=1',
                'mt7915e.npu_enable=1', 'ros_ppe_l2=1'):
        key = arg.split('=')[0] + '='
        require([item for item in boot if item.startswith(key)] == [arg], f'Invalid {key}')
require(has(ubi, 'read-only') == (mode == 'ramboot'), f'Invalid {mode} UBI protection')
print(mode, 'BL2 read-only, UBI', 'read-only' if mode == 'ramboot' else 'writable')


def cell(name, offset, size, indexed=False):
    path = f'{factory}/nvmem-layout/{name}@{offset:x}'
    expect(path, 'reg', f'{offset:x} {size:x}', 'x')
    if indexed:
        expect(path, 'compatible', 'mac-base')
        expect(path, '#nvmem-cell-cells', '1', 'u')
    else:
        require(not has(path, '#nvmem-cell-cells'), f'Unexpected argument on {path}')
    return handles_for(path)


def bind(node, ref, name='mac-address'):
    expect(node, 'nvmem-cell-names', name)
    expect(node, 'nvmem-cells', ref, 'x')


i2c = '/soc/i2c@1fbf8000'
clock = '/clock-20000000'
addr = '50' if spi else '51'
bosa = i2c + '/optical-front-end@' + addr
pcs = '/soc/pcs@1fa08000'
xpon = '/soc/ethernet@1fb64000'
for path in (clock, i2c, bosa, pcs, xpon, gdm2):
    active(path)
expect(i2c, 'clocks', handles_for(clock), 'x')

wdt = '/soc/watchdog@1fbf0100'
active(wdt)
expect(wdt, 'compatible', 'airoha,en7581-wdt')
expect(wdt, 'reg', '0 1fbf0100 0 3c', 'x')
expect(wdt, 'clock-names', 'bus')
expect(wdt, 'clocks', handles_for('/soc/clock-controller@1fb00000') + ' 2', 'x')
expect(bosa, 'reg', addr, 'x')
frontend = 'airoha,en7572' if spi else 'airoha,paged-bosa'
require(frontend in prop(bosa, 'compatible').split(), 'Wrong BOSA')
require(prop(bosa, 'tx-disable-gpios', 'x').split()[1:] == ['26', '0'], 'TX disable GPIO')
expect(xpon, 'optical-front-end', handles_for(bosa), 'x')
expect(xpon, 'data-path', handles_for(gdm2), 'x')
for path in (xpon, gdm2):
    expect(path, 'pcs-handle', handles_for(pcs), 'x')
expect(gdm2, 'airoha,pon-data-path', '', 'x')
expect(gdm2, 'ros-name', 'pon1')
bind(bosa, cell('calibration', cal_offset, 512 if spi else 2048), 'calibration')
bind(xpon, cell('pon-serial', serial_offset, 12 if spi else 8), 'pon-serial')
require(has(wifi, 'mediatek,eeprom-merge-otp') == spi, 'Invalid iCal selection')
if zn:
    require(not has(wifi, 'nvmem-cells'), 'ZN515 requires firmware template')
else:
    bind(wifi, cell('eeprom', 0x1000, 4096), 'eeprom')
if spi:
    if zn:
        base = cell('mac-address', 0x141024, 12, True)
        bind(gdm1, base + ' 0')
        bind(gdm2, base + ' 0')
        bind(gdm4, base + ' 1')
        bands = [base + ' 4', base + ' 5']
    else:
        base = cell('base-mac', 0x10, 6, True)
        bind(gdm1, cell('mac-eth0', 0x20, 6))
        bind(gdm2, cell('mac-pon0', 0x30, 6))
        bind(gdm4, base + ' 0')
        bands = [cell('mac-24g', 0x50, 6), cell('mac-5g', 0x40, 6)]
    for offset, port in enumerate(ports[1:], 6):
        bind(port, f'{base} {offset}')
    for index, ref in enumerate(bands):
        band = f'{wifi}/band@{index}'
        expect(band, 'reg', str(index), 'u')
        bind(band, ref)
else:
    bind(gdm2, cell('mac-address', 0x2000, 6, True) + ' 0')
print(frontend, 'I2C, PCS, PON, factory and radio consumers OK')
